// Plays SoundEvents with XAudio2.
#pragma once
#include <memory>
#include <vector>
#include "../core/assets.h"

namespace dc {

class Audio {
public:
    Audio();
    ~Audio();
    // Loads the clips. The device is opened on the first sound and closed after 5 s of
    // silence. With no audio device, or no files, everything else keeps working silently.
    void init();
    void setVolume(float v);   // 0..1
    void setMuted(bool m);     // stops what is playing
    // At most 8 voices. Adds +-5% random pitch, picks a random variant, applies cooldowns.
    void play(const std::vector<SoundEvent>& events);
    void stopAll();
    void update(float dt);     // fades, voice clean-up, closing the device
    bool deviceOpen() const;

private:
    friend struct AudioTest;  // tests/demo_audio.cpp
    struct Stats {
        int clips = 0;       // files loaded
        int voices = 0;      // playing, loops included
        int loops = 0;       // looping voices, fading ones included
        int started = 0;     // voices started since construction
        float loopGain = 0;  // fade position of the first looping voice, 0..1
    };
    struct Impl;
    Stats stats() const;
    void resetCooldowns();
    void simulateDeviceLoss();
    std::unique_ptr<Impl> impl_;
};

}  // namespace dc
