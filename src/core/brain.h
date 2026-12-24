// Decides what the cat does and which animation shows it. Also runs the pot
// transformation, because that is a sequence the cat goes through.
#pragma once
#include <vector>
#include "assets.h"
#include "world.h"

namespace dc {

enum class CatState {
    // Autonomy
    Sit, Walk, Groom, Yawn, Sleep, Stretch, WatchCursor, Zoomies, ComeWhenCalled,
    // Play
    Notice, Chase, Stalk, Pounce, Swat, HoldBall, PawsUp, TrapLaser, LaserRest, Searching,
    // Physical and reactions
    Held, Falling, Landing, Startled, Poked, Petted, InPot, Confused,
    Count
};
const char* stateName(CatState s);

struct BrainInput {
    Vec2 cursor;             // desktop position, logical px
    bool laserVisible = false;  // on, over the floor, and not covered by a window
    float userIdle = 0;      // seconds since the last mouse or keyboard input
    int hour = 12;           // local hour 0..23
};

struct Effect {              // smoke or sparkles
    AnimId anim;
    Vec2 pos;
    float z;
    float age = 0;
    float scale = 1;
};

class Brain {
public:
    Brain(World& world, Rng& rng);

    void step(float dt, const BrainInput& in);  // call after World::step
    void onWorldEvent(const WorldEvent& e);

    // From the mouse, already recognised as gestures by Sim.
    void onPickedUp();
    void onReleased();            // World::release has been called; may enter the pot
    void onPoked();
    void setPetting(bool stroking);
    void call(Vec2 where);
    void onBallHidden();

    // --- what to show ---
    CatState state() const { return state_; }
    AnimId anim() const { return anim_; }
    int frame() const;
    bool facingLeft() const { return left_; }  // sprites face right
    float size() const { return size_; }       // 1, 1.5 or 2, times the base sprite scale
    bool catHidden() const { return state_ == CatState::InPot; }
    AnimId emote() const { return emote_; }    // None most of the time
    int emoteFrame() const;
    AnimId potAnim() const { return potAnim_; }
    int potFrame() const;
    const std::vector<Effect>& effects() const { return effects_; }
    bool ballHugged() const { return state_ == CatState::HoldBall; }  // ball is drawn by the cat
    bool big() const { return bigLeft_ > 0; }

    float energy() const { return energy_; }
    float playfulness() const { return play_; }
    void setDrives(float energy, float playfulness) { energy_ = energy; play_ = playfulness; }
    void setBigSeconds(float s) { bigSeconds_ = s; }

    std::vector<SoundEvent> takeSounds();

    struct Impl;  // free for the implementation

private:
    // The implementer may add, change or remove private members. The public part is fixed.
    void enter(CatState s);

    // What is going on, lowest first. A higher one interrupts (design 3.4).
    enum class Rank { Autonomy, Petted, Ball, Laser, Startled, Airborne, Held, Pot };
    enum class Toy { None, Ball, Laser };

    // interruptions
    Rank rankOf() const;
    Rank wanted() const;
    void interrupt();
    bool ballAttracts() const;
    void startle(CatState then);
    void land();
    void startPot();

    // state groups
    void runAutonomy(float dt);
    void runBall(float dt);
    void runLaser(float dt);
    void runReaction();
    void runPot();

    // autonomy
    void next();
    void chooseIdle();
    void rest(CatState s);
    void walkTo(Vec2 target, CatState then = CatState::Count);
    bool relocate(float dt, CatState then);

    // play
    void play(Toy toy);
    void endPlay();
    void search();
    void chaseBall(float dt);
    void chaseLaser(float dt);
    void pounce(Vec2 target);
    void swatHit();

    // helpers
    bool move(Vec2 target, float speed, float dt);
    bool grounded() const;
    float scaled(float v) const;  // a length for the cat's present size
    Vec2 catSpot(Vec2 p) const;   // nearest place to p where the cat fits
    Vec2 sideSpot(Vec2 target, float reach) const;
    void face(float x);
    void look(Vec2 screenPoint);
    void setAnim(AnimId a, int pose = -1);
    void emit(SoundId id, Vec2 at, bool stop = false);
    void syncPurr();

    // timers and cues
    void stepDrives(float dt);
    void stepBig(float dt);
    void stepPotAnim(float dt);
    void stepCues(float dt);

    World& world_;
    Rng& rng_;
    BrainInput in_;
    CatState state_ = CatState::Falling;
    AnimId anim_ = AnimId::CatFall;
    float animTime_ = 0;
    int pose_ = -1;  // fixed frame, or -1 to play the animation
    bool left_ = false;
    float size_ = 1;
    float bigLeft_ = 0, bigSeconds_ = tune::kBigSeconds;
    bool bigCounting_ = false;  // the big timer runs from the first landing
    float energy_ = 100, play_ = 60;
    AnimId emote_ = AnimId::None;
    float emoteTime_ = 0, alertLeft_ = 0;
    AnimId potAnim_ = AnimId::PotIdle;
    float potTime_ = 0, bonkShake_ = 0;
    bool burst_ = false;
    Vec2 smokePos_;
    std::vector<Effect> effects_;
    std::vector<SoundEvent> sounds_;

    double clock_ = 0;
    float stateTime_ = 0, stateDur_ = 0;

    // autonomy
    Vec2 target_, callAt_;
    CatState pending_ = CatState::Count;  // what to do after walking there
    CatState lastChoice_ = CatState::Count;
    CatState afterStartle_ = CatState::Count;
    float coveredTime_ = 0, stayLeft_ = 0, startleCool_ = 0, sinceMeow_ = 0;
    bool called_ = false, petting_ = false, purring_ = false;
    double poke_[2] = {-100, -100};
    int lastStep_ = -1;

    // play
    Toy toy_ = Toy::None;
    int plan_ = 0;  // next attack on the ball: swat, pounce or hug
    bool hit_ = false;
    float ballCool_ = 0, kickGrace_ = 0, unreachable_ = 0, stuck_ = 0, best_ = 0, hopAt_ = 0;
    Vec2 dot_, stalkAt_, pouncedAt_;
    float laserGone_ = 100, laserNear_ = 0, hunted_ = 0;
};

}  // namespace dc
