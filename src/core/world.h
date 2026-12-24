// The 2.5D floor, the three objects on it, and their physics.
//
// Coordinates: pos is a point on the floor in screen px (pos.y is depth, larger
// is nearer), z is the height above it. An object is drawn at (pos.x, pos.y - z)
// and its shadow at pos. Velocities `vel` are in SCREEN px/s, so depth speed is
// already foreshortened. Use floorDistance() for "how near" questions.
#pragma once
#include <optional>
#include <vector>
#include "assets.h"
#include "tuning.h"
#include "types.h"

namespace dc {

struct FloorInfo {
    std::vector<Rect> areas;    // work areas, their union is the floor
    std::vector<Rect> covered;  // parts of the desktop hidden by application windows
    std::vector<Rect> icons;    // desktop icons
};

struct Body {
    Vec2 pos;
    float z = 0;
    Vec2 vel;
    float vz = 0;
    bool visible = true;  // shown at all
    bool held = false;    // attached to the mouse
    bool airborne() const { return z > 0 || vz > 0; }
    Vec2 screen() const { return {pos.x, pos.y - z}; }
};

struct WorldEvent {
    enum Type { BallBounced, BallHitCat, CatLanded, CatFellInPot, BallFellInPot, BigCatBonked, PotLanded };
    Type type;
    float speed = 0;  // impact speed
};

// Distance on the floor: undoes the foreshortening of depth.
inline float floorDistance(Vec2 a, Vec2 b) {
    return length({a.x - b.x, (a.y - b.y) / tune::kDepth});
}

class World {
public:
    explicit World(Rng& rng);

    // --- floor ---
    void setFloor(FloorInfo info);  // also brings stranded objects back inside
    const FloorInfo& floor() const { return floor_; }
    bool hasFloor() const { return !floor_.areas.empty(); }
    bool onFloor(Vec2 p) const;
    // Nearest floor point that keeps `halfWidth` away from the sides and
    // `height` below the top of the area, so that a body there is fully on screen.
    Vec2 clampToFloor(Vec2 p, float halfWidth = 0, float height = 0) const;
    bool pointCovered(Vec2 screenPoint) const;
    // True if more than a third of a cat standing at `feet` is hidden by windows.
    bool catCovered(Vec2 feet) const;
    // A polite place to sit or sleep: uncovered, not hidden behind the pot, away from icons
    // when possible. Prefers places near `from`. Empty when windows cover the whole desktop.
    std::optional<Vec2> pickRestSpot(Vec2 from);
    // Uncovered point to stroll to. Empty when everything is covered.
    std::optional<Vec2> pickWalkTarget(Vec2 from);
    // Nearest uncovered point to p that a cat can stand on.
    std::optional<Vec2> nearestVisible(Vec2 p) const;

    // --- objects ---
    Body& cat() { return cat_; }
    Body& ball() { return ball_; }
    Body& pot() { return pot_; }
    const Body& cat() const { return cat_; }
    const Body& ball() const { return ball_; }
    const Body& pot() const { return pot_; }
    Body& body(ObjectId id);

    void setBodyScale(float s) { bodyScale_ = s; }  // user size setting: 0.5, 1, 1.5
    float bodyScale() const { return bodyScale_; }
    // Set by the brain: 1 normal .. 2 big. Affects footprint, reach and the pot check.
    void setCatSize(float f) { catSize_ = f; }
    float catSize() const { return catSize_; }
    // The brain hides the cat's body while it is inside the pot: no physics, no collisions.
    void setCatInPot(bool in) { catInPot_ = in; }
    bool catInPot() const { return catInPot_; }

    // --- physics ---
    void step(float dt);  // ball, pot, and the cat while it is airborne
    // Walks a grounded cat toward target, around the pot, staying on the floor. Speed is in
    // floor px/s. Sets cat().vel for facing. Returns true on arrival (vel is then zero).
    bool moveCat(Vec2 target, float speed, float dt);
    void stopCat() { cat_.vel = {}; }
    void launchCat(Vec2 vel, float vz);   // toss, pounce, hop, startle
    void kickBall(Vec2 vel, float vz);
    // How far the ball can roll that way before it meets an edge or the pot, up to `reach`.
    float ballRoom(Vec2 direction, float reach) const;
    void hop(ObjectId id, float vz);      // small vertical jump of ball or pot

    // --- holding with the mouse ---
    // Places a held object so that its feet are at `feetOnScreen`, floating kHoldHeight above
    // the floor, or lower near the bottom edge of the floor.
    void hold(ObjectId id, Vec2 feetOnScreen);
    void release(ObjectId id, Vec2 vel);  // caps speed and adds lift
    // Is a held or released cat positioned over the pot's mouth?
    bool catOverPot() const;
    Vec2 potMouth() const;  // on screen

    std::vector<WorldEvent> takeEvents();

private:
    void stepBall(float dt);
    void stepPot(float dt);
    void stepCat(float dt);

    bool fits(Vec2 p, float halfWidth, float height) const;
    void settle(Body& b, float halfWidth, float height) const;  // back onto the floor
    float halfWidth(ObjectId id) const;
    float height(ObjectId id) const;
    bool potSolid() const { return pot_.visible && !pot_.held; }
    bool potHides(Vec2 feet, float halfW, float h) const;
    // Nearest point outside the padded footprint where a body of the given size fits.
    Vec2 aroundPot(Vec2 p, float padX, float padY, float halfW, float h) const;
    float coveredShare(Vec2 feet) const;
    bool onIcons(Vec2 feet) const;
    std::vector<Vec2> candidates(int columns, int rows) const;
    float roomToSide(Vec2 p) const;  // -1 or 1: where there is more floor
    void spitBall();
    void nudgeBall();
    void hitCat();

    Rng& rng_;
    FloorInfo floor_;
    Body cat_, ball_, pot_;
    float bodyScale_ = 1, catSize_ = 1;
    bool catInPot_ = false;
    std::vector<WorldEvent> events_;

    bool touching_ = false;  // ball against the cat
    // State of the walk in progress, see moveCat.
    Vec2 goal_;
    float best_ = 0, stillTime_ = 0, lostTime_ = 0;
    int side_ = 0;  // way round the pot: -1, 0 or 1
};

}  // namespace dc
