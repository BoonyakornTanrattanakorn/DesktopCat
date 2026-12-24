// Typed access to anims.def and sounds.def.
#pragma once
#include <vector>
#include "types.h"

namespace dc {

enum class AnimId {
#define ANIM(id, ...) id,
#include "anims.def"
#undef ANIM
    Count,
    None = Count
};

struct AnimDef {
    const char* file;
    int frames;
    float fps;
    bool loops;
    int cell;
    int anchorX, anchorY;
    float seconds() const { return fps > 0 ? frames / fps : 0; }
    // Frame shown `t` seconds after the start. Non-looping animations stop on the last frame.
    int frameAt(float t) const {
        if (fps <= 0 || t <= 0) return 0;
        int f = static_cast<int>(t * fps);
        return loops ? f % frames : std::min(f, frames - 1);
    }
};
inline constexpr AnimDef kAnims[] = {
#define ANIM(id, file, frames, fps, loops, cell, ax, ay) {file, frames, fps, loops, cell, ax, ay},
#include "anims.def"
#undef ANIM
};
inline const AnimDef& animDef(AnimId a) { return kAnims[static_cast<int>(a)]; }

enum class SoundId {
#define SOUND(id, ...) id,
#include "sounds.def"
#undef SOUND
    Count
};
struct SoundDef {
    const char* file;
    int variants;
    float volume;
    float cooldown;
    bool loops;
};
inline constexpr SoundDef kSounds[] = {
#define SOUND(id, file, variants, volume, cooldown, loops) {file, variants, volume, cooldown, loops},
#include "sounds.def"
#undef SOUND
};
inline const SoundDef& soundDef(SoundId s) { return kSounds[static_cast<int>(s)]; }

struct SoundEvent {
    SoundId id = SoundId::Meow;
    float volume = 1;   // multiplied with the definition and master volume
    float pitch = 1;    // 0.7 for a big cat
    bool stop = false;  // only for looping sounds: fade out
    Vec2 at;            // floor position of the source
};

}  // namespace dc
