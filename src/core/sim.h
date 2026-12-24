// The whole game without Windows. The platform feeds input in and draws what comes out.
#pragma once
#include <vector>
#include "brain.h"
#include "world.h"

namespace dc {

// One window per slot. Shadows are always at the back.
enum class Slot { ShadowPot, ShadowBall, ShadowCat, Pot, Ball, Cat, Smoke, Sparkle, Emote, Laser, Count };

struct DrawItem {
    Slot slot;
    AnimId anim = AnimId::None;  // None for shadows
    int frame = 0;
    bool flip = false;           // mirror horizontally
    Vec2 at;                     // where the anchor goes, or the shadow centre, logical px
    float scale = 1;             // on top of the base sprite scale
    float shadowWidth = 0;       // logical px, height is 0.35 of it
    float alpha = 1;
    ObjectId clickTarget = ObjectId::None;
};

struct FrameInput {
    Vec2 cursor;
    float userIdle = 0;
    int hour = 12;
};

class Sim {
public:
    explicit Sim(uint64_t seed);

    void setFloor(FloorInfo info);     // the first call also places the objects
    void setBodyScale(float s);        // 0.5, 1, 1.5
    void setBigSeconds(float s);
    void setVisible(ObjectId id, bool visible);  // ball and pot
    bool visible(ObjectId id) const;
    void setLaser(bool on);
    bool laser() const { return laser_; }        // turns itself off after kLaserAutoOff
    void callCat(Vec2 where);
    void placeObject(ObjectId id, Vec2 pos);     // restore a saved position

    // Mouse on a clickable object. `now` is any steadily increasing clock in seconds.
    void pointerDown(ObjectId id, Vec2 p, double now);
    void pointerMove(Vec2 p, double now);
    void pointerUp(Vec2 p, double now);
    void pointerCancel();
    // Mouse moving over the cat with no button pressed. Three turns make a stroke.
    void pointerHover(ObjectId id, Vec2 p, double now);
    bool dragging() const { return dragging_ != ObjectId::None; }

    void update(double realSeconds, const FrameInput& in);  // runs fixed steps

    // Back to front, only what is visible.
    std::vector<DrawItem> draw() const;
    // Without the ones whose source is hidden behind a window.
    std::vector<SoundEvent> takeSounds();
    // How often update() needs to run: 60, 30, 10 or 2 per second.
    float wantedRate() const;

    World& world() { return world_; }
    Brain& brain() { return brain_; }
    const World& world() const { return world_; }
    const Brain& brain() const { return brain_; }

private:
    // The implementer may change private members. The public part is fixed.
    struct Sample { Vec2 p; double t; };
    Rng rng_;
    World world_;
    Brain brain_;
    double accumulator_ = 0;
    FrameInput input_;
    bool laser_ = false;
    float laserStill_ = 0;
    ObjectId pressed_ = ObjectId::None, dragging_ = ObjectId::None;
    Vec2 pressPoint_, grabOffset_;
    std::vector<Sample> samples_;  // recent mouse positions while pressed
    std::vector<SoundEvent> sounds_;
    float ballRoll_ = 0;
    bool placed_ = false;

    // Stroking: the furthest x in the current direction, and the times of the turns.
    std::vector<double> turns_;
    float strokeX_ = 0, strokeIdle_ = 1e9f;
    int strokeDir_ = 0;
    bool petting_ = false;

    Vec2 lastCursor_;
    float time_ = 0;
    bool loopOn_[static_cast<int>(SoundId::Count)] = {};

    void step();
    void placeAll();
    void follow(Vec2 cursor);
    void endPress(Vec2 throwVel);
    void endStroking();
    Vec2 throwVelocity(Vec2 p, double now) const;
    Vec2 restingPlace(ObjectId id, Vec2 pos) const;
    bool laserVisible() const;
    void collectSounds();
};

}  // namespace dc
