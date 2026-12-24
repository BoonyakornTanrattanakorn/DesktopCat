#include "audio.h"

#include "win.h"

#include <mmreg.h>
#include <xaudio2.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace dc {
namespace {

constexpr int kMaxVoices = 8;
constexpr int kSoundCount = static_cast<int>(SoundId::Count);
constexpr double kIdleClose = 5.0;
constexpr double kRetry = 5.0;
constexpr float kFadeIn = 0.25f;
constexpr float kFadeOut = 0.4f;
constexpr float kPass = 0.01f;  // XAudio2 processes 10 ms at a time

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Clip {
    WAVEFORMATEX format{};
    std::vector<int16_t> samples;  // interleaved
    UINT32 frames() const { return static_cast<UINT32>(samples.size() / format.nChannels); }
};

uint16_t read16(const unsigned char* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t read32(const unsigned char* p) { return read16(p) | static_cast<uint32_t>(read16(p + 2)) << 16; }

// Returns null on success, otherwise why the file cannot be used.
const char* parseWav(const std::vector<unsigned char>& file, Clip& clip) {
    if (file.size() < 12 || memcmp(file.data(), "RIFF", 4) != 0 || memcmp(file.data() + 8, "WAVE", 4) != 0)
        return "not a WAVE file";
    bool haveFormat = false;
    const unsigned char* samples = nullptr;
    size_t sampleBytes = 0;
    for (size_t pos = 12; file.size() - pos >= 8;) {
        const unsigned char* chunk = file.data() + pos;
        const size_t left = file.size() - pos - 8;
        const size_t size = std::min<size_t>(read32(chunk + 4), left);  // tolerate a cut-off file
        const unsigned char* body = chunk + 8;
        if (memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            uint16_t tag = read16(body);
            if (tag == WAVE_FORMAT_EXTENSIBLE && size >= 40) tag = read16(body + 24);
            const uint16_t channels = read16(body + 2);
            const uint32_t rate = read32(body + 4);
            if (tag != WAVE_FORMAT_PCM || read16(body + 14) != 16) return "not 16-bit PCM";
            if (channels < 1 || channels > 2) return "not mono or stereo";
            if (rate < XAUDIO2_MIN_SAMPLE_RATE || rate > XAUDIO2_MAX_SAMPLE_RATE) return "bad sample rate";
            clip.format = {WAVE_FORMAT_PCM, channels, rate, rate * channels * 2,
                           static_cast<WORD>(channels * 2), 16, 0};
            haveFormat = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            samples = body;
            sampleBytes = size;
        }
        const size_t step = size + (size & 1);  // chunks are padded to even sizes
        if (step > left) break;
        pos += 8 + step;
    }
    if (!haveFormat || !samples) return "missing fmt or data chunk";
    const size_t frames = sampleBytes / clip.format.nBlockAlign;
    if (frames == 0 || frames * clip.format.nBlockAlign > XAUDIO2_MAX_BUFFER_BYTES) return "empty or too long";
    clip.samples.resize(frames * clip.format.nChannels);
    memcpy(clip.samples.data(), samples, clip.samples.size() * 2);
    return nullptr;
}

// One playing sound. For loops the audio thread ramps the volume, so that fades do not
// depend on how often update() is called.
struct Voice : IXAudio2VoiceCallback {
    IXAudio2SourceVoice* source = nullptr;
    SoundId id{};
    bool loop = false;
    std::atomic<float> volume{0};
    std::atomic<float> target{1};  // fade goal: 1 playing, 0 stopping
    std::atomic<float> gain{0};    // fade position
    std::atomic<bool> faded{false};

    Voice() = default;
    Voice(const Voice&) = delete;
    Voice& operator=(const Voice&) = delete;
    ~Voice() {
        if (source) source->DestroyVoice();  // waits until no callback is running
    }

    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {
        if (!loop) return;
        const float goal = target.load();
        float g = gain.load();
        g = goal > g ? std::min(goal, g + kPass / kFadeIn) : std::max(goal, g - kPass / kFadeOut);
        gain.store(g);
        source->SetVolume(volume.load() * g);
        faded.store(goal <= 0 && g <= 0);
    }
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnBufferStart(void*) override {}
    void STDMETHODCALLTYPE OnBufferEnd(void*) override {}
    void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
    void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override {}

    bool finished() const {
        if (loop) return faded.load() && target.load() <= 0;  // may have been revived
        XAUDIO2_VOICE_STATE state{};
        source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        return state.BuffersQueued == 0;
    }
};

struct EngineEvents : IXAudio2EngineCallback {
    std::atomic<bool> lost{false};
    void STDMETHODCALLTYPE OnProcessingPassStart() override {}
    void STDMETHODCALLTYPE OnProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnCriticalError(HRESULT) override { lost.store(true); }
};

}  // namespace

struct Audio::Impl {
    std::array<std::vector<Clip>, kSoundCount> clips;
    std::array<double, kSoundCount> readyAt{};  // end of the cooldown
    std::array<int, kSoundCount> lastVariant{};

    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    EngineEvents events;
    std::vector<std::unique_ptr<Voice>> voices;

    float masterVolume = 1;
    bool muted = false;
    double idleSince = 0;  // when the last voice ends or ended
    double retryAt = 0;
    int started = 0;
    std::minstd_rand random{static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count())};

    ~Impl() { close(); }

    void close() {
        voices.clear();
        if (master) master->DestroyVoice();
        master = nullptr;
        if (engine) {
            engine->StopEngine();
            engine->Release();  // the callbacks are gone with it
        }
        engine = nullptr;
        events.lost = false;
    }

    void fail(const wchar_t* what, HRESULT result) {
        logLine(L"audio: %s failed (0x%08X)", what, static_cast<unsigned>(result));
        close();
        retryAt = now() + kRetry;
    }

    void checkDevice() {
        if (events.lost) fail(L"device", XAUDIO2_E_DEVICE_INVALIDATED);
    }

    bool open() {
        checkDevice();
        if (engine) return true;
        if (now() < retryAt) return false;
        HRESULT hr = XAudio2Create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (FAILED(hr)) {
            engine = nullptr;
            fail(L"XAudio2Create", hr);
            return false;
        }
        hr = engine->RegisterForCallbacks(&events);
        if (SUCCEEDED(hr))
            hr = engine->CreateMasteringVoice(&master, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0,
                                              nullptr, nullptr, AudioCategory_GameEffects);
        if (FAILED(hr)) {
            master = nullptr;
            fail(L"opening the device", hr);
            return false;
        }
        master->SetVolume(masterVolume);
        idleSince = now();
        return true;
    }

    void reclaim() {
        std::erase_if(voices, [](const std::unique_ptr<Voice>& v) { return v->finished(); });
    }

    Voice* findLoop(SoundId id) {
        for (auto& v : voices)
            if (v->loop && v->id == id) return v.get();
        return nullptr;
    }

    void stopLoop(SoundId id) {
        if (Voice* v = findLoop(id)) {
            v->target = 0;
            idleSince = std::max(idleSince, now() + kFadeOut);
        }
    }

    // Frees a place when all voices are busy, if something quieter can go.
    bool makeRoom(float volume) {
        if (voices.size() < kMaxVoices) return true;
        auto quietest = voices.end();
        for (auto it = voices.begin(); it != voices.end(); ++it)
            if (!(*it)->loop && (quietest == voices.end() || (*it)->volume < (*quietest)->volume)) quietest = it;
        if (quietest == voices.end() || volume <= (*quietest)->volume) return false;
        voices.erase(quietest);
        return true;
    }

    void play(const SoundEvent& event) {
        const int index = static_cast<int>(event.id);
        if (index < 0 || index >= kSoundCount) return;
        const SoundDef& def = soundDef(event.id);
        if (event.stop) {
            stopLoop(event.id);
            return;
        }
        if (muted || masterVolume <= 0 || !(event.volume > 0.01f)) return;
        const float volume = std::min(def.volume * event.volume, 4.0f);

        checkDevice();
        if (def.loops) {
            if (Voice* v = findLoop(event.id)) {  // also revives one that is fading out
                v->volume = volume;
                v->target = 1;
                v->faded = false;
                return;
            }
        }
        const std::vector<Clip>& set = clips[index];
        const double time = now();
        if (set.empty() || time < readyAt[index] || !open()) return;
        reclaim();
        if (!makeRoom(volume)) return;

        const int count = static_cast<int>(set.size());
        int variant = std::uniform_int_distribution<int>(0, count - 1)(random);
        if (count > 1 && variant == lastVariant[index])
            variant = (variant + std::uniform_int_distribution<int>(1, count - 1)(random)) % count;
        const Clip& clip = set[variant];
        const float jitter = std::uniform_real_distribution<float>(0.95f, 1.05f)(random);
        const float ratio = std::clamp(event.pitch * jitter, 0.25f, XAUDIO2_DEFAULT_FREQ_RATIO);

        auto v = std::make_unique<Voice>();
        v->id = event.id;
        v->loop = def.loops;
        v->volume = volume;
        HRESULT hr = engine->CreateSourceVoice(&v->source, &clip.format, 0, XAUDIO2_DEFAULT_FREQ_RATIO, v.get());
        if (FAILED(hr)) {
            v->source = nullptr;
            fail(L"CreateSourceVoice", hr);
            return;
        }
        XAUDIO2_BUFFER buffer{};
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes = static_cast<UINT32>(clip.samples.size() * 2);
        buffer.pAudioData = reinterpret_cast<const BYTE*>(clip.samples.data());
        buffer.LoopCount = def.loops ? XAUDIO2_LOOP_INFINITE : 0;
        hr = v->source->SetFrequencyRatio(ratio);
        if (SUCCEEDED(hr)) hr = v->source->SetVolume(def.loops ? 0 : volume);  // loops fade in
        if (SUCCEEDED(hr)) hr = v->source->SubmitSourceBuffer(&buffer);
        if (SUCCEEDED(hr)) hr = v->source->Start();
        if (FAILED(hr)) {
            v.reset();
            fail(L"starting a voice", hr);
            return;
        }
        voices.push_back(std::move(v));
        ++started;
        lastVariant[index] = variant;
        readyAt[index] = time + def.cooldown;
        if (!def.loops)
            idleSince = std::max(idleSince, time + clip.frames() / (clip.format.nSamplesPerSec * double(ratio)));
    }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() = default;

void Audio::init() {
    impl_->close();
    for (int s = 0; s < kSoundCount; ++s) {
        const SoundDef& def = kSounds[s];
        impl_->clips[s].clear();
        impl_->lastVariant[s] = -1;
        for (int i = 1; i <= def.variants; ++i) {
            const std::string name = std::string(def.file) + "_" + std::to_string(i);
            const std::vector<unsigned char> file = loadAsset(AssetKind::Sound, name);
            if (file.empty()) continue;
            Clip clip;
            if (const char* why = parseWav(file, clip))
                logLine(L"audio: %hs.wav ignored, %hs", name.c_str(), why);
            else
                impl_->clips[s].push_back(std::move(clip));
        }
    }
}

void Audio::setVolume(float v) {
    impl_->masterVolume = std::clamp(v, 0.0f, 1.0f);
    if (impl_->master) impl_->master->SetVolume(impl_->masterVolume);
}

void Audio::setMuted(bool m) {
    impl_->muted = m;
    if (m) stopAll();
}

void Audio::play(const std::vector<SoundEvent>& events) {
    for (const SoundEvent& e : events) impl_->play(e);
}

void Audio::stopAll() {
    impl_->voices.clear();
    impl_->idleSince = std::min(impl_->idleSince, now());
}

void Audio::update(float) {
    // Everything here goes by the clock, so the time step does not matter.
    impl_->checkDevice();
    if (!impl_->engine) return;
    impl_->reclaim();
    if (impl_->voices.empty() && now() - impl_->idleSince >= kIdleClose) impl_->close();
}

bool Audio::deviceOpen() const { return impl_->engine != nullptr; }

Audio::Stats Audio::stats() const {
    Stats s;
    for (const auto& set : impl_->clips) s.clips += static_cast<int>(set.size());
    impl_->reclaim();
    s.voices = static_cast<int>(impl_->voices.size());
    for (const auto& v : impl_->voices) {
        if (!v->loop) continue;
        if (s.loops++ == 0) s.loopGain = v->gain;
    }
    s.started = impl_->started;
    return s;
}

void Audio::resetCooldowns() { impl_->readyAt.fill(0); }

void Audio::simulateDeviceLoss() { impl_->events.lost = true; }

}  // namespace dc
