// Basic types shared by every module. No Windows headers in src/core.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dc {

struct Vec2 {
    float x = 0, y = 0;
};
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }
inline float length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

struct Rect {
    float l = 0, t = 0, r = 0, b = 0;
    float width() const { return r - l; }
    float height() const { return b - t; }
    bool contains(Vec2 p) const { return p.x >= l && p.x < r && p.y >= t && p.y < b; }
    bool intersects(const Rect& o) const { return l < o.r && o.l < r && t < o.b && o.t < b; }
};

// Small deterministic generator, so simulations can be replayed in tests.
class Rng {
public:
    explicit Rng(uint64_t seed = 1) : s_(seed) {}
    uint64_t next() {
        uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    float unit() { return static_cast<float>(next() >> 40) / 16777216.0f; }  // [0,1)
    float range(float a, float b) { return a + (b - a) * unit(); }
    int index(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<uint64_t>(n)); }
    bool chance(float p) { return unit() < p; }

private:
    uint64_t s_;
};

enum class ObjectId { None, Cat, Ball, Pot };

}  // namespace dc
