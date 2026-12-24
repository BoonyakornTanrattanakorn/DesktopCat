// Exercises Audio on the real device, at a very low volume. Exits by itself.
#include "../src/platform/audio.h"
#include "../src/platform/win.h"

#include <objbase.h>
#include <psapi.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

namespace dc {
struct AudioTest {
    static auto stats(const Audio& a) { return a.stats(); }
    static void resetCooldowns(Audio& a) { a.resetCooldowns(); }
    static void loseDevice(Audio& a) { a.simulateDeviceLoss(); }
};
}  // namespace dc

using namespace dc;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) ++failures;
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
}

double seconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Calls update() about as often as the app does, for the given time.
void run(Audio& a, double duration, int stepMs = 30) {
    const double end = seconds() + duration;
    while (seconds() < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds(stepMs));
        a.update(stepMs / 1000.0f);
    }
}

SoundEvent event(SoundId id, float volume = 1, bool stop = false) {
    SoundEvent e;
    e.id = id;
    e.volume = volume;
    e.stop = stop;
    return e;
}

size_t privateBytes() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
    return m.PrivateUsage;
}

std::wstring soundFolder() {
    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path = exe;
    path.resize(path.find_last_of(L'\\') + 1);
    CreateDirectoryW((path + L"assets").c_str(), nullptr);
    CreateDirectoryW((path + L"assets\\sounds").c_str(), nullptr);
    return path + L"assets\\sounds\\";
}

std::vector<unsigned char> wav(int tag, int channels, int rate, int bits, size_t dataBytes, bool extraChunk) {
    std::vector<unsigned char> f;
    auto text = [&](const char* s) { f.insert(f.end(), s, s + 4); };
    auto put = [&](uint32_t v, int n) {
        for (int i = 0; i < n; ++i) f.push_back(static_cast<unsigned char>(v >> (8 * i)));
    };
    text("RIFF");
    put(0, 4);
    text("WAVE");
    if (extraChunk) {
        text("LIST");
        put(3, 4);
        put(0, 4);  // three bytes and the pad byte
    }
    text("fmt ");
    put(16, 4);
    put(tag, 2);
    put(channels, 2);
    put(rate, 4);
    put(rate * channels * bits / 8, 4);
    put(channels * bits / 8, 2);
    put(bits, 2);
    text("data");
    put(static_cast<uint32_t>(dataBytes), 4);
    f.resize(f.size() + dataBytes);
    return f;
}

// Puts a file next to the exe, where it overrides the embedded clip, and checks the count.
void testFile(const char* what, const std::vector<unsigned char>& bytes, bool accepted, int total) {
    const std::wstring path = soundFolder() + L"meow_1.wav";
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wbx") != 0 || !f) {
        std::printf("SKIPPED  %s: meow_1.wav already exists next to the exe\n", what);
        return;
    }
    fwrite(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    {
        Audio a;
        a.init();
        check(AudioTest::stats(a).clips == total - (accepted ? 0 : 1), what);
    }
    DeleteFileW(path.c_str());
}

}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 1 && std::strcmp(argv[1], "--log") == 0) enableLog(L"demo_audio.log");
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);  // as in the app
    int total = 0;
    for (const SoundDef& d : kSounds) total += d.variants;

    const double start = seconds();
    Audio audio;
    audio.init();
    const double loaded = seconds();
    audio.setVolume(0.05f);
    check(AudioTest::stats(audio).clips == total, "all clips in sounds.def load");
    check(!audio.deviceOpen(), "init does not open the device");

    audio.play({event(SoundId::Meow, 0.005f)});
    audio.setVolume(0);
    audio.play({event(SoundId::Meow)});
    audio.setVolume(0.05f);
    audio.setMuted(true);
    audio.play({event(SoundId::Meow), event(SoundId::Purr)});
    check(!audio.deviceOpen(), "inaudible and muted events do not open the device");
    audio.setMuted(false);

    const double before = seconds();
    audio.play({event(SoundId::Meow)});
    const double first = seconds();
    std::printf("      init %.1f ms, first sound (opens the device) %.1f ms, init to first sound %.1f ms\n",
                (loaded - start) * 1000, (first - before) * 1000, (first - before + loaded - start) * 1000);

    testFile("truncated header is rejected", {'R', 'I', 'F', 'F', 1, 2}, false, total);
    testFile("text file is rejected", std::vector<unsigned char>(64, 'x'), false, total);
    testFile("float format is rejected", wav(3, 1, 44100, 32, 400, false), false, total);
    testFile("8-bit is rejected", wav(1, 1, 44100, 8, 400, false), false, total);
    testFile("empty data is rejected", wav(1, 1, 44100, 16, 0, false), false, total);
    auto huge = wav(1, 1, 44100, 16, 400, false);
    memset(huge.data() + 16, 0xFF, 4);  // fmt chunk claims 4 GB
    testFile("impossible chunk size is rejected", huge, false, total);
    testFile("stereo 22050 Hz with an unknown chunk loads", wav(1, 2, 22050, 16, 4000, true), true, total);

    if (!audio.deviceOpen()) {
        std::printf("SKIPPED  playback tests: no audio device\n");
        audio.play({event(SoundId::Purr)});
        audio.update(3.0f);
        audio.stopAll();
        std::printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
        return failures ? 1 : 0;
    }
    auto stats = [&] { return AudioTest::stats(audio); };

    // Cooldown.
    audio.stopAll();
    AudioTest::resetCooldowns(audio);
    int started = stats().started;
    audio.play({event(SoundId::Meow), event(SoundId::Meow), event(SoundId::Meow)});
    check(stats().started == started + 1, "cooldown blocks an immediate repeat");
    run(audio, 0.45);
    audio.play({event(SoundId::Meow)});
    check(stats().started == started + 2, "plays again after the cooldown");

    // Voice limit: land_heavy is the loudest, paw_step the quietest.
    audio.stopAll();
    for (int i = 0; i < 8; ++i) {
        AudioTest::resetCooldowns(audio);
        audio.play({event(SoundId::PotPop, 0.5f)});
    }
    check(stats().voices == 8, "eight voices play at once");
    started = stats().started;
    audio.play({event(SoundId::PawStep)});
    check(stats().voices == 8 && stats().started == started, "a quieter ninth sound is dropped");
    audio.play({event(SoundId::LandHeavy)});
    check(stats().voices == 8 && stats().started == started + 1, "a louder sound replaces the quietest");

    // Loop.
    audio.stopAll();
    check(stats().voices == 0, "stopAll stops everything");
    audio.play({event(SoundId::Purr), event(SoundId::Purr, 0.8f)});
    check(stats().loops == 1 && stats().voices == 1, "one voice per loop");
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const float early = stats().loopGain;
    std::this_thread::sleep_for(std::chrono::milliseconds(350));  // no update() on purpose
    check(early > 0 && early < 0.9f && stats().loopGain == 1, "loop fades in without update()");
    run(audio, 2.7);
    check(stats().loops == 1, "loop keeps running past its length");
    audio.play({event(SoundId::Purr, 1, true)});
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const float fading = stats().loopGain;
    check(stats().loops == 1 && fading > 0 && fading < 1, "stop fades out");
    audio.play({event(SoundId::Purr)});
    run(audio, 0.6);
    check(stats().loops == 1 && stats().loopGain == 1, "restarting during the fade revives the loop");
    audio.play({event(SoundId::Purr, 1, true)});
    run(audio, 0.6);
    check(stats().loops == 0, "stopped loop is released");

    // Mute.
    audio.play({event(SoundId::Purr), event(SoundId::Meow)});
    audio.setMuted(true);
    check(stats().voices == 0, "mute stops what is playing");
    AudioTest::resetCooldowns(audio);
    audio.play({event(SoundId::Meow), event(SoundId::Purr)});
    check(stats().voices == 0, "nothing starts while muted");
    audio.setMuted(false);
    check(stats().voices == 0, "unmuting does not bring the loop back");

    // Device loss.
    AudioTest::resetCooldowns(audio);
    audio.play({event(SoundId::Purr)});
    AudioTest::loseDevice(audio);
    audio.update(0.03f);
    check(!audio.deviceOpen() && stats().voices == 0, "lost device is closed");
    AudioTest::resetCooldowns(audio);
    audio.play({event(SoundId::Meow)});
    check(!audio.deviceOpen(), "no retry right after a failure");

    // Closing after silence, with update() as rare as once in two seconds. Covers the retry delay.
    run(audio, 5.1, 100);
    AudioTest::resetCooldowns(audio);
    audio.play({event(SoundId::Meow)});
    check(audio.deviceOpen() && stats().voices == 1, "device reopens after the retry delay");
    const double played = seconds();
    run(audio, 4.0, 2000);
    check(audio.deviceOpen(), "device stays open for a while");
    while (audio.deviceOpen() && seconds() - played < 9) run(audio, 0.25, 250);
    std::printf("      device closed %.1f s after the meow started\n", seconds() - played);
    check(!audio.deviceOpen(), "device closes after about 5 s of silence");
    audio.play({event(SoundId::Bonk)});
    check(audio.deviceOpen() && stats().voices == 1, "device reopens on the next sound");

    // Many calls: voices are churned, memory must not grow.
    auto hammer = [&](int rounds) {
        for (int i = 0; i < rounds; ++i) {
            AudioTest::resetCooldowns(audio);
            const auto id = static_cast<SoundId>(i % static_cast<int>(SoundId::Count));
            audio.play({event(id, 0.2f + (i % 7) * 0.1f)});
            if (i % 50 == 49) audio.stopAll();
            if (i % 10 == 9) audio.update(0.016f);
        }
    };
    hammer(300);  // warm up XAudio2's own pools
    audio.stopAll();
    const size_t base = privateBytes();
    started = stats().started;
    const double t0 = seconds();
    hammer(1000);
    const double took = seconds() - t0;
    audio.stopAll();
    const long long grown = static_cast<long long>(privateBytes()) - static_cast<long long>(base);
    std::printf("      1000 calls, %d voices started, %.0f ms, private bytes %+lld KiB (at %zu KiB)\n",
                stats().started - started, took * 1000, grown / 1024, privateBytes() / 1024);
    check(grown < 2 * 1024 * 1024, "no memory growth over 1000 play calls");

    std::printf("      total %.1f s\n", seconds() - start);
    std::printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
