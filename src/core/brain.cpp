#include "brain.h"

namespace dc {
namespace {

using namespace tune;

enum Plan { kSwat, kPounce, kHug };

constexpr float kNoticeTime = 0.3f, kAlertTime = 0.6f, kStartledTime = 0.5f, kSearchTime = 2;
constexpr float kPokedTime = 1.2f, kConfusedTime = 1.5f;
constexpr float kTrapHold = 0.5f, kTrapLook = 0.7f;
constexpr float kPounceLift = 360;
constexpr float kRollingFast = 150;  // too fast to line up a sideways attack

float floorSpeed(Vec2 v) { return length({v.x, v.y / kDepth}); }
float seconds(AnimId a) { return animDef(a).seconds(); }

bool isWalk(AnimId a) { return a == AnimId::CatWalkSide || a == AnimId::CatWalkToward || a == AnimId::CatWalkAway; }
bool isRun(AnimId a) { return a == AnimId::CatRunSide || a == AnimId::CatRunToward || a == AnimId::CatRunAway; }

AnimId startAnim(CatState s) {
    switch (s) {
    case CatState::Walk: return AnimId::CatWalkSide;
    case CatState::Zoomies:
    case CatState::ComeWhenCalled:
    case CatState::Chase: return AnimId::CatRunSide;
    case CatState::Groom: return AnimId::CatGroom;
    case CatState::Yawn: return AnimId::CatYawn;
    case CatState::Sleep: return AnimId::CatSleep;
    case CatState::Stretch: return AnimId::CatStretch;
    case CatState::WatchCursor:
    case CatState::LaserRest:
    case CatState::Searching:
    case CatState::Poked: return AnimId::CatLook;
    case CatState::Notice: return AnimId::CatNotice;
    case CatState::Stalk: return AnimId::CatStalk;
    case CatState::Pounce:
    case CatState::TrapLaser: return AnimId::CatPounce;
    case CatState::Swat: return AnimId::CatSwat;
    case CatState::HoldBall: return AnimId::CatHoldBall;
    case CatState::PawsUp: return AnimId::CatPawsUp;
    case CatState::Held: return AnimId::CatHeld;
    case CatState::Falling: return AnimId::CatFall;
    case CatState::Landing: return AnimId::CatLand;
    case CatState::Startled: return AnimId::CatStartled;
    case CatState::Petted: return AnimId::CatPetted;
    case CatState::Confused: return AnimId::CatConfused;
    default: return AnimId::CatSit;
    }
}

}  // namespace

const char* stateName(CatState s) {
    static const char* const names[] = {
        "Sit", "Walk", "Groom", "Yawn", "Sleep", "Stretch", "Watch cursor", "Zoomies", "Come when called",
        "Notice", "Chase", "Stalk", "Pounce", "Swat", "Hold ball", "Paws up", "Trap laser", "Laser rest",
        "Searching", "Held", "Falling", "Landing", "Startled", "Poked", "Petted", "In pot", "Confused"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(CatState::Count));
    return s < CatState::Count ? names[static_cast<int>(s)] : "?";
}

Brain::Brain(World& world, Rng& rng) : world_(world), rng_(rng) {}

int Brain::frame() const { return pose_ >= 0 ? pose_ : animDef(anim_).frameAt(animTime_); }
int Brain::emoteFrame() const { return emote_ == AnimId::None ? 0 : animDef(emote_).frameAt(emoteTime_); }
int Brain::potFrame() const { return animDef(potAnim_).frameAt(potTime_); }

std::vector<SoundEvent> Brain::takeSounds() {
    std::vector<SoundEvent> out;
    out.swap(sounds_);
    return out;
}

void Brain::enter(CatState s) {
    const Body& cat = world_.cat();
    // A hugged ball is put down beside the cat.
    if (state_ == CatState::HoldBall && s != CatState::HoldBall && world_.ball().visible && !world_.ball().held) {
        const float x = scaled(46) * (left_ ? -1.0f : 1.0f);
        Vec2 p = world_.clampToFloor({cat.pos.x + x, cat.pos.y + 2}, scaled(kBallRadius));
        if (std::abs(p.x - cat.pos.x) < std::abs(x) * 0.5f) p.x = cat.pos.x - x;
        world_.ball().pos = p;
    }
    if (grounded()) world_.stopCat();
    state_ = s;
    stateTime_ = animTime_ = 0;
    anim_ = startAnim(s);
    pose_ = anim_ == AnimId::CatLook ? 1 : s == CatState::TrapLaser ? animDef(AnimId::CatPounce).frames - 1 : -1;
    pending_ = CatState::Count;
    coveredTime_ = 0;
    hit_ = false;
    switch (s) {
    case CatState::Sit: stateDur_ = rng_.range(4, 12); break;
    case CatState::Groom: stateDur_ = rng_.range(4, 8); break;
    case CatState::WatchCursor: stateDur_ = rng_.range(3, 8); break;
    case CatState::Zoomies: stateDur_ = rng_.range(3, 5); break;
    case CatState::Stalk: stateDur_ = rng_.range(0.4f, 0.9f); break;
    case CatState::HoldBall: stateDur_ = rng_.range(2, 4); break;
    case CatState::PawsUp: hopAt_ = rng_.range(0.8f, 2); break;
    case CatState::Notice: alertLeft_ = kAlertTime; break;
    case CatState::Chase: best_ = 1e9f; stuck_ = 0; break;
    default: stateDur_ = 0; break;
    }
    syncPurr();
}

// --- interruptions: the priority table of design 3.4 ---

Brain::Rank Brain::rankOf() const {
    switch (state_) {
    case CatState::InPot: return Rank::Pot;
    case CatState::Held: return Rank::Held;
    case CatState::Falling:
    case CatState::Landing: return Rank::Airborne;
    case CatState::Startled:
    case CatState::Confused: return Rank::Startled;
    case CatState::Petted: return Rank::Petted;
    default: break;
    }
    return toy_ == Toy::Laser ? Rank::Laser : toy_ == Toy::Ball ? Rank::Ball : Rank::Autonomy;
}

Brain::Rank Brain::wanted() const {
    const Rank now = rankOf();
    if (now >= Rank::Held) return now;
    // Own leaps and hops are not falls, and are not interrupted in mid air.
    const bool leaping = state_ == CatState::Pounce || state_ == CatState::PawsUp || state_ == CatState::Startled;
    if (world_.cat().airborne()) return leaping ? now : Rank::Airborne;
    if (now >= Rank::Startled) return now;

    const bool asleep = state_ == CatState::Sleep || state_ == CatState::Yawn;
    if (laserGone_ <= 0.3f && (!asleep || (laserNear_ >= 1.5f && energy_ >= kEnergyExhausted))) return Rank::Laser;
    if (asleep) return now;
    if (ballAttracts()) return Rank::Ball;
    return petting_ ? Rank::Petted : Rank::Autonomy;
}

void Brain::interrupt() {
    const Rank want = wanted();
    if (want <= rankOf()) return;
    switch (want) {
    case Rank::Airborne: toy_ = Toy::None; enter(CatState::Falling); break;
    case Rank::Laser: play(Toy::Laser); break;
    case Rank::Ball: play(Toy::Ball); break;
    case Rank::Petted: toy_ = Toy::None; enter(CatState::Petted); break;
    default: break;
    }
}

bool Brain::ballAttracts() const {
    const Body& b = world_.ball();
    if (!b.visible || energy_ < kEnergyExhausted || play_ < kPlayBored) return false;
    if (world_.pointCovered({b.pos.x, b.pos.y - b.z - kBallRadius * world_.bodyScale()})) return false;
    const float notice = kBallNoticeNear + (kBallNoticeFar - kBallNoticeNear) * play_ / 100;
    if (floorDistance(world_.cat().pos, b.pos) >= notice) return false;
    const bool moving = b.held || b.airborne() || floorSpeed(b.vel) > 30;
    return moving || (play_ > kBallStillPlayfulness && ballCool_ <= 0);
}

void Brain::startle(CatState then) {
    toy_ = Toy::None;
    afterStartle_ = then;
    startleCool_ = 5;
    enter(CatState::Startled);
    world_.launchCat({}, 250);
    emit(SoundId::Yelp, world_.cat().pos);
}

void Brain::land() {
    const Vec2 at = world_.cat().pos;
    emit(big() ? SoundId::LandHeavy : SoundId::LandSoft, at);
    if (big()) {
        bigCounting_ = true;
        for (ObjectId id : {ObjectId::Ball, ObjectId::Pot})
            if (floorDistance(at, world_.body(id).pos) <= kThudRadius * world_.bodyScale()) world_.hop(id, 220);
    }
    enter(CatState::Landing);
}

void Brain::startPot() {
    if (state_ == CatState::InPot) return;
    toy_ = Toy::None;
    called_ = false;
    world_.stopCat();
    enter(CatState::InPot);
    world_.setCatInPot(true);
    potAnim_ = AnimId::PotShake;
    potTime_ = 0;
    burst_ = false;
    emit(SoundId::PotEnter, world_.pot().pos);
}

// --- outside events ---

void Brain::onWorldEvent(const WorldEvent& e) {
    switch (e.type) {
    case WorldEvent::CatLanded:
        if (state_ == CatState::Falling) land();
        break;
    case WorldEvent::CatFellInPot:
        // A cat that is still big only looks small during the warning wobble.
        if (!big()) {
            startPot();
            break;
        }
        [[fallthrough]];
    case WorldEvent::BigCatBonked:
        emit(SoundId::Bonk, world_.pot().pos);
        bonkShake_ = 0.5f;
        toy_ = Toy::None;
        enter(CatState::Falling);
        break;
    case WorldEvent::BallHitCat: {
        if (state_ == CatState::Sleep || state_ == CatState::Yawn) {
            startle(energy_ >= kEnergyExhausted ? CatState::Chase : CatState::Sleep);
            break;
        }
        const Rank now = rankOf();
        const bool busy = state_ == CatState::Swat || state_ == CatState::HoldBall || state_ == CatState::Pounce ||
                          state_ == CatState::PawsUp;
        if (now >= Rank::Startled || busy || kickGrace_ > 0 || !grounded()) break;
        if (e.speed > 600 && startleCool_ <= 0) {
            startle(CatState::Chase);
        } else if (now < Rank::Ball) {
            if (energy_ >= kEnergyExhausted && play_ >= kPlayBored) {
                play(Toy::Ball);
            } else {
                toy_ = Toy::None;
                enter(CatState::Notice);
                face(world_.ball().pos.x);
            }
        }
        break;
    }
    default: break;
    }
}

void Brain::onPickedUp() {
    if (state_ == CatState::InPot) return;
    const bool asleep = state_ == CatState::Sleep || state_ == CatState::Yawn;
    toy_ = Toy::None;
    called_ = false;
    enter(CatState::Held);
    world_.stopCat();
    emit(asleep ? SoundId::Yelp : SoundId::Mrrp, world_.cat().pos);
}

void Brain::onReleased() {
    if (state_ == CatState::InPot) return;
    stayLeft_ = kStayAfterDrop;
    if (!big() && world_.pot().visible && world_.catOverPot()) {
        startPot();
    } else {
        toy_ = Toy::None;
        enter(CatState::Falling);
    }
}

void Brain::onPoked() {
    if (rankOf() >= Rank::Airborne && state_ != CatState::Confused) return;
    emit(SoundId::Meow, world_.cat().pos);
    if (toy_ != Toy::None || !grounded()) return;

    static_assert(kPokeAnnoyCount == 3);  // this one and the two remembered
    const bool annoyed = clock_ - poke_[1] <= kPokeAnnoyWindow;
    poke_[1] = poke_[0];
    poke_[0] = clock_;
    if (!annoyed) {
        enter(CatState::Poked);
        look(in_.cursor);
        return;
    }
    poke_[0] = poke_[1] = -100;
    const Vec2 here = world_.cat().pos;
    const float away = in_.cursor.x > here.x ? -200.0f : 200.0f;
    Vec2 to = catSpot({here.x + away, here.y});
    if (std::abs(to.x - here.x) < 100) to = catSpot({here.x - away, here.y});
    walkTo(to);
    lastChoice_ = CatState::Walk;
}

void Brain::setPetting(bool stroking) { petting_ = stroking; }

void Brain::call(Vec2 where) {
    if (state_ == CatState::InPot || state_ == CatState::Held) return;
    emit(SoundId::Meow, world_.cat().pos);
    if (toy_ == Toy::Laser) return;
    callAt_ = world_.nearestVisible(where).value_or(catSpot(where));
    stayLeft_ = 0;
    ballCool_ = 20;
    if (state_ == CatState::Falling || state_ == CatState::Landing || !grounded()) {
        called_ = true;
        return;
    }
    toy_ = Toy::None;
    target_ = callAt_;
    enter(CatState::ComeWhenCalled);
}

void Brain::onBallHidden() {
    // In mid air the ball states notice it themselves once the cat is down.
    if (toy_ == Toy::Ball && grounded()) search();
}

// --- the step ---

void Brain::step(float dt, const BrainInput& in) {
    in_ = in;
    clock_ += dt;
    stateTime_ += dt;
    animTime_ += dt;
    // Looping animations are wound back so that float time never gets too coarse to advance.
    if (animDef(anim_).loops && animTime_ > 60) animTime_ -= 60;
    for (float* t : {&alertLeft_, &stayLeft_, &startleCool_, &ballCool_, &kickGrace_, &bonkShake_}) *t -= dt;

    if (in.laserVisible) {
        if (laserGone_ > 10) hunted_ = 0;
        laserGone_ = 0;
        dot_ = catSpot(in.cursor);
    } else {
        laserGone_ += dt;
    }
    laserNear_ = in.laserVisible && floorDistance(world_.cat().pos, in.cursor) < 80 ? laserNear_ + dt : 0;

    stepDrives(dt);
    stepBig(dt);
    interrupt();

    if (state_ == CatState::InPot) runPot();
    else if (toy_ == Toy::Ball && rankOf() == Rank::Ball) runBall(dt);
    else if (toy_ == Toy::Laser && rankOf() == Rank::Laser) runLaser(dt);
    else if (rankOf() == Rank::Autonomy && state_ != CatState::Searching && state_ != CatState::Poked &&
             state_ != CatState::Notice)
        runAutonomy(dt);
    else runReaction();

    stepPotAnim(dt);
    for (Effect& e : effects_) e.age += dt;
    std::erase_if(effects_, [](const Effect& e) { return e.age >= seconds(e.anim); });
    stepCues(dt);
}

void Brain::runAutonomy(float dt) {
    const float slow = big() ? kBigSpeedFactor : 1;
    switch (state_) {
    case CatState::Sit:
    case CatState::Groom:
        if (relocate(dt, state_)) return;
        if (stateTime_ >= stateDur_) next();
        break;
    case CatState::Yawn:
        if (stateTime_ >= seconds(AnimId::CatYawn)) enter(CatState::Sleep);
        break;
    case CatState::Sleep:
        if (relocate(dt, CatState::Yawn)) return;
        if (stateTime_ >= kSleepMin && energy_ >= kWakeEnergy && in_.userIdle < kUserIdleSleep) enter(CatState::Stretch);
        break;
    case CatState::Stretch:
        if (stateTime_ >= seconds(AnimId::CatStretch)) enter(CatState::Sit);
        break;
    case CatState::WatchCursor:
        look(in_.cursor);
        if (relocate(dt, CatState::Sit)) return;
        if (stateTime_ >= stateDur_) next();
        break;
    case CatState::Walk:
        if (move(target_, kWalkSpeed * slow, dt) || stateTime_ > 90) {
            if (pending_ != CatState::Count) enter(pending_);
            else next();
        }
        break;
    case CatState::Zoomies:
        if (stateTime_ >= stateDur_) {
            next();
        } else if (move(target_, kRunSpeed * slow, dt)) {
            if (const auto to = world_.pickWalkTarget(world_.cat().pos)) target_ = *to;
            else next();
        }
        break;
    case CatState::ComeWhenCalled:
        if (move(target_, kRunSpeed * slow, dt) || stateTime_ > 30) {
            stayLeft_ = kStayAfterDrop;
            enter(CatState::Sit);
        }
        break;
    default: next(); break;  // a play state left without its toy
    }
}

// Everything that is short and then hands back to autonomy.
void Brain::runReaction() {
    switch (state_) {
    case CatState::Falling:
        if (!world_.cat().airborne() && !world_.cat().held) land();
        break;
    case CatState::Landing:
        if (stateTime_ >= seconds(AnimId::CatLand)) next();
        break;
    case CatState::Startled:
        if (stateTime_ < kStartledTime || !grounded()) break;
        if (afterStartle_ == CatState::Sleep) enter(CatState::Sleep);
        else if (world_.ball().visible && energy_ >= kEnergyExhausted && play_ >= kPlayBored) play(Toy::Ball);
        else next();
        break;
    case CatState::Confused:
        if (stateTime_ >= kConfusedTime) next();
        break;
    case CatState::Poked:
        look(in_.cursor);
        if (stateTime_ >= kPokedTime) next();
        break;
    case CatState::Petted:
        if (!petting_) enter(CatState::Sit);
        break;
    case CatState::Searching:
        if (stateTime_ >= kSearchTime) next();
        else left_ = static_cast<int>(stateTime_ / 0.6f) % 2 != 0;
        break;
    case CatState::Notice:  // at something it will not play with
        if (stateTime_ >= kNoticeTime) next();
        break;
    default: break;  // Held
    }
}

// --- autonomy ---

void Brain::next() {
    toy_ = Toy::None;
    if (called_) {
        called_ = false;
        target_ = callAt_;
        enter(CatState::ComeWhenCalled);
        return;
    }
    chooseIdle();
}

void Brain::chooseIdle() {
    if (in_.userIdle > kUserIdleSleep) {
        lastChoice_ = CatState::Yawn;
        rest(CatState::Yawn);
        return;
    }
    const Vec2 here = world_.cat().pos;
    if (world_.catCovered(here) && !world_.pickRestSpot(here)) {  // nobody can see it: nothing expensive
        const bool nap = energy_ < 60 && rng_.chance(0.5f);
        lastChoice_ = nap ? CatState::Yawn : CatState::Sit;
        enter(lastChoice_);
        return;
    }

    const bool stay = stayLeft_ > 0;
    const bool night = in_.hour >= 22 || in_.hour < 6;
    const bool watch = length(in_.cursor - world_.cat().screen()) < 300;
    const bool ball = world_.ball().visible && play_ > kBallStillPlayfulness && energy_ >= kEnergyExhausted &&
                      !world_.pointCovered(world_.ball().pos);
    struct Option { CatState s; float weight; };
    Option options[] = {
        {CatState::Sit, 30},
        {CatState::Walk, stay ? 0.0f : 25.0f},
        {CatState::Groom, 15},
        {CatState::WatchCursor, watch ? 10.0f : 0.0f},
        {CatState::Yawn, std::max(0.0f, 60 - energy_) * 2 * (night ? 2 : 1)},
        {CatState::Chase, !stay && ball ? 20.0f : 0.0f},
        {CatState::Zoomies, !stay && play_ > 80 && energy_ > 50 ? 2.0f : 0.0f},
    };
    float total = 0;
    for (Option& o : options) {
        if (o.s == lastChoice_ && o.s != CatState::Sit) o.weight = 0;
        total += o.weight;
    }
    float roll = rng_.range(0, total);
    CatState pick = CatState::Sit;
    for (const Option& o : options) {
        if (o.weight > 0 && roll < o.weight) {
            pick = o.s;
            break;
        }
        roll -= o.weight;
    }
    lastChoice_ = pick;

    switch (pick) {
    case CatState::Walk:
    case CatState::Zoomies:
        if (const auto to = world_.pickWalkTarget(here)) {
            target_ = *to;
            enter(pick);
        } else {
            enter(CatState::Sit);
        }
        break;
    case CatState::Chase: play(Toy::Ball); break;
    case CatState::WatchCursor: enter(pick); look(in_.cursor); break;
    default: rest(pick); break;
    }
}

// Sitting, grooming and sleeping happen in a visible place when there is one.
void Brain::rest(CatState s) {
    if (stayLeft_ <= 0 && world_.catCovered(world_.cat().pos)) {
        if (const auto spot = world_.pickRestSpot(world_.cat().pos)) {
            walkTo(*spot, s);
            return;
        }
    }
    enter(s);
}

void Brain::walkTo(Vec2 target, CatState then) {
    target_ = target;
    enter(CatState::Walk);
    pending_ = then;
}

bool Brain::relocate(float dt, CatState then) {
    if (stayLeft_ > 0 || !world_.catCovered(world_.cat().pos)) {
        coveredTime_ = 0;
        return false;
    }
    coveredTime_ += dt;
    if (coveredTime_ <= kCoveredPatience) return false;
    coveredTime_ = 0;
    const auto spot = world_.pickRestSpot(world_.cat().pos);
    if (!spot) return false;
    walkTo(*spot, then);
    return true;
}

// --- play ---

void Brain::play(Toy toy) {
    toy_ = toy;
    unreachable_ = 0;
    plan_ = kSwat;
    if (toy == Toy::Laser && energy_ < kEnergyExhausted) {
        enter(CatState::LaserRest);
        return;
    }
    enter(CatState::Notice);
    face(toy == Toy::Ball ? world_.ball().pos.x : dot_.x);
}

void Brain::endPlay() {
    toy_ = Toy::None;
    ballCool_ = 20;
    next();
}

void Brain::search() {
    toy_ = Toy::None;
    enter(CatState::Searching);
}

void Brain::runBall(float dt) {
    Body& b = world_.ball();
    if (grounded()) {
        if (!b.visible) return search();
        if (play_ < kPlayBored || energy_ < kEnergyExhausted) return endPlay();
        if (world_.pointCovered({b.pos.x, b.pos.y - b.z - kBallRadius * world_.bodyScale()})) unreachable_ += dt;
        else unreachable_ = 0;
        if (unreachable_ > kBallUnreachable) return endPlay();
    }
    const Vec2 at = catSpot(b.pos);
    const float distance = floorDistance(world_.cat().pos, at);

    switch (state_) {
    case CatState::Notice:
        face(b.pos.x);
        if (stateTime_ >= kNoticeTime) enter(CatState::Chase);
        break;
    case CatState::Chase: chaseBall(dt); break;
    case CatState::Stalk:
        face(b.pos.x);
        if (b.held || floorSpeed(b.vel) > kRollingFast) enter(CatState::Chase);
        else if (stateTime_ >= stateDur_) pounce(at);
        break;
    case CatState::Pounce:
        if (!grounded() || stateTime_ < seconds(AnimId::CatPounce)) break;
        plan_ = kSwat;
        if (!b.held && distance < scaled(90)) {
            face(b.pos.x);
            enter(CatState::Swat);
        } else {
            enter(CatState::Chase);
        }
        break;
    case CatState::Swat:
        if (!hit_ && animTime_ >= 2 / animDef(AnimId::CatSwat).fps) swatHit();
        if (stateTime_ >= seconds(AnimId::CatSwat)) {
            const float r = rng_.unit();
            plan_ = r < 0.55f ? kSwat : r < 0.8f ? kPounce : kHug;
            enter(CatState::Chase);
        }
        break;
    case CatState::HoldBall:
        if (b.held) {
            enter(CatState::Chase);
        } else if (stateTime_ >= stateDur_) {
            const bool kick = rng_.chance(0.6f);
            plan_ = kSwat;
            enter(CatState::Chase);  // puts the ball down
            if (kick) enter(CatState::Swat);
        } else {
            b.pos = world_.cat().pos;
            b.vel = {};
            b.z = b.vz = 0;
        }
        break;
    case CatState::PawsUp:
        if (!grounded()) break;
        if (!b.held || distance > scaled(100)) {
            enter(CatState::Chase);
            break;
        }
        setAnim(AnimId::CatPawsUp);
        face(b.pos.x);
        if (stateTime_ >= hopAt_) {
            hopAt_ = stateTime_ + rng_.range(1.2f, 3);
            world_.launchCat({}, 260);
            setAnim(AnimId::CatHop);
        }
        break;
    default: enter(CatState::Chase); break;
    }
}

void Brain::chaseBall(float dt) {
    const Body& b = world_.ball();
    const Vec2 here = world_.cat().pos, at = catSpot(b.pos);
    const float distance = floorDistance(here, at), speed = floorSpeed(b.vel);
    const float run = kRunSpeed * (big() ? kBigSpeedFactor : 1);

    if (distance < best_ - 5) {
        best_ = distance;
        stuck_ = 0;
    } else if (speed < 40) {
        stuck_ += dt;
    }
    if (stuck_ > kBallUnreachable) return endPlay();

    if (b.held) {
        if (distance < scaled(70)) enter(CatState::PawsUp);
        else move(at, run, dt);
        return;
    }
    if (speed > kRollingFast) {
        if (distance < scaled(60)) {
            face(b.pos.x);
            enter(CatState::Swat);
        } else {
            move(catSpot(b.pos + b.vel * 0.25f), run, dt);
        }
        return;
    }
    const float dx = std::abs(at.x - here.x), dy = std::abs(at.y - here.y) / kDepth;
    if (plan_ == kPounce && distance > scaled(70) && distance < scaled(170) && dx >= dy) {
        face(b.pos.x);
        enter(CatState::Stalk);
        return;
    }
    const Vec2 spot = sideSpot(at, scaled(46));
    const bool there = move(spot, run, dt) || floorDistance(world_.cat().pos, spot) < 6;
    // A ball wedged between the pot and an edge is fished out with a long reach.
    const bool fish = stuck_ > kSwatStretch && floorDistance(world_.cat().pos, at) < scaled(140);
    if (!fish && (!there || floorDistance(world_.cat().pos, at) >= scaled(90))) return;
    face(b.pos.x);
    enter(!fish && plan_ == kHug && speed < 60 && !b.airborne() ? CatState::HoldBall : CatState::Swat);
}

void Brain::swatHit() {
    hit_ = true;
    emit(SoundId::Swat, world_.cat().pos);
    const Body& b = world_.ball();
    if (toy_ != Toy::Ball || b.held || b.z > scaled(70) ||
        floorDistance(world_.cat().pos, catSpot(b.pos)) > scaled(stuck_ > kSwatStretch ? 145.0f : 95.0f))
        return;
    const float speed = rng_.range(kSwatSpeedMin, kSwatSpeedMax) * (big() ? 2.0f : 1.0f);
    const float ahead = left_ ? -1.0f : 1.0f, reach = kSwatRoom * world_.bodyScale();
    Vec2 dir{ahead, rng_.range(-0.5f, 0.5f)};
    // Against an edge or the pot it would only bounce back, so the cat hooks the ball out into the open.
    float room = world_.ballRoom({dir.x, dir.y * kDepth}, reach);
    for (int i = 0; i < 16 && room < reach; ++i) {
        const float angle = rng_.range(0, 6.2831853f);
        const Vec2 other = i == 0 ? Vec2{ahead, 0} : i == 1 ? Vec2{-ahead, 0} : Vec2{std::cos(angle), std::sin(angle)};
        const float r = world_.ballRoom({other.x, other.y * kDepth}, reach);
        if (r > room) dir = other, room = r;
    }
    dir = dir * (speed / length(dir));
    world_.kickBall({dir.x, dir.y * kDepth}, rng_.range(0, 150));
    kickGrace_ = 0.8f;
}

void Brain::runLaser(float dt) {
    if (state_ != CatState::LaserRest) hunted_ += dt;
    if (grounded()) {
        if (laserGone_ > 0.3f) return search();
        if (state_ != CatState::LaserRest && (hunted_ > kLaserTire || energy_ < kEnergyExhausted)) {
            enter(CatState::LaserRest);
            return;
        }
    }
    const float moved = floorDistance(dot_, state_ == CatState::Stalk ? stalkAt_ : pouncedAt_);

    switch (state_) {
    case CatState::Notice:
        face(dot_.x);
        if (stateTime_ >= kNoticeTime) enter(CatState::Chase);
        break;
    case CatState::Chase: chaseLaser(dt); break;
    case CatState::Stalk:
        face(dot_.x);
        if (moved > kLaserRechase) enter(CatState::Chase);
        else if (stateTime_ >= stateDur_) pounce(dot_);
        break;
    case CatState::Pounce:
        if (grounded() && stateTime_ >= seconds(AnimId::CatPounce)) enter(CatState::TrapLaser);
        break;
    case CatState::TrapLaser:
        if (stateTime_ < kTrapHold) break;
        setAnim(AnimId::CatLook, 2);
        if (moved > kLaserRechase) enter(CatState::Chase);
        else if (stateTime_ >= kTrapHold + kTrapLook + 1.5f) enter(CatState::Swat);
        break;
    case CatState::Swat:
        if (!hit_ && animTime_ >= 2 / animDef(AnimId::CatSwat).fps) swatHit();
        if (stateTime_ >= seconds(AnimId::CatSwat)) {
            enter(CatState::TrapLaser);
            stateTime_ = kTrapHold;  // the paws are already up
            setAnim(AnimId::CatLook, 2);
        }
        break;
    case CatState::LaserRest:
        look(dot_);
        if (stateTime_ >= kLaserRest && energy_ >= kEnergyExhausted) {
            hunted_ = 0;
            enter(CatState::Chase);
        }
        break;
    default: enter(CatState::Chase); break;
    }
}

void Brain::chaseLaser(float dt) {
    const Vec2 here = world_.cat().pos;
    const Vec2 spot = sideSpot(dot_, scaled(70));
    const float distance = floorDistance(here, dot_);
    const float dx = std::abs(dot_.x - here.x), dy = std::abs(dot_.y - here.y) / kDepth;
    bool ready = distance < kStalkDistance && ((dx >= dy && distance > scaled(30)) || floorDistance(here, spot) < 30);
    if (!ready) ready = move(spot, kRunSpeed * (big() ? kBigSpeedFactor : 1), dt) && distance < kStalkDistance;
    if (ready && stateTime_ > 0.25f) {
        face(dot_.x);
        stalkAt_ = dot_;
        enter(CatState::Stalk);
    }
}

void Brain::pounce(Vec2 target) {
    face(target.x);
    enter(CatState::Pounce);
    pouncedAt_ = target;
    const float airTime = 2 * kPounceLift / kGravity;
    const Vec2 to{target.x - (left_ ? -1.0f : 1.0f) * scaled(20), target.y};  // the paws land on it
    world_.launchCat((to - world_.cat().pos) * (1 / airTime), kPounceLift);
    emit(SoundId::Pounce, world_.cat().pos);
}

// --- the pot ---

void Brain::runPot() {
    if (stateTime_ < kPotBurst) {
        if (stateTime_ < kPotShakeStart) return;
        const bool peek = static_cast<int>((stateTime_ - kPotShakeStart) / 0.3f) % 2 == 0;
        const AnimId a = peek ? AnimId::PotPeek : AnimId::PotShake;
        if (a != potAnim_) {
            potAnim_ = a;
            potTime_ = 0;
            if (peek) emit(SoundId::PotRattle, world_.pot().pos);
        }
        return;
    }
    const float scale = world_.bodyScale();
    if (!burst_) {
        burst_ = true;
        potAnim_ = AnimId::PotBurst;
        potTime_ = 0;
        const Vec2 pot = world_.pot().pos;
        emit(SoundId::PotPop, pot);
        effects_.push_back({AnimId::Sparkle, pot, pot.y - world_.potMouth().y});

        float roomLeft = 0, roomRight = 0;
        for (const Rect& a : world_.floor().areas)
            if (pot.y >= a.t && pot.y <= a.b && pot.x >= a.l && pot.x <= a.r) {
                roomLeft = pot.x - a.l;
                roomRight = a.r - pot.x;
            }
        const float side = roomRight >= roomLeft ? 1.0f : -1.0f;
        smokePos_ = world_.clampToFloor({pot.x + side * kPotSmokeSide * scale, pot.y},
                                        kCatWidth * 0.5f * kBigFactor * scale, kCatHeight * kBigFactor * scale);
        effects_.push_back({AnimId::Smoke, smokePos_, kPotSmokeHeight * scale, 0, kBigFactor});
    }
    if (stateTime_ < kPotSpawn) return;
    bigLeft_ = bigSeconds_;
    bigCounting_ = false;
    size_ = kBigFactor;
    world_.setCatSize(size_);
    world_.setCatInPot(false);
    Body& cat = world_.cat();
    cat.pos = smokePos_;
    cat.z = kPotSmokeHeight * scale;
    cat.vel = {};
    cat.vz = 0;
    enter(CatState::Falling);
}

void Brain::stepPotAnim(float dt) {
    potTime_ += dt;
    if (state_ == CatState::InPot) return;
    const bool hint = state_ == CatState::Held && !big() && world_.pot().visible && world_.catOverPot();
    AnimId want = AnimId::PotIdle;
    if (hint || bonkShake_ > 0) want = AnimId::PotShake;
    else if (potAnim_ == AnimId::PotBurst && potTime_ < seconds(AnimId::PotBurst)) return;
    if (want != potAnim_) {
        potAnim_ = want;
        potTime_ = 0;
    }
}

// --- timers and cues ---

void Brain::stepDrives(float dt) {
    const bool running = state_ == CatState::Chase || state_ == CatState::Pounce || state_ == CatState::Zoomies ||
                         state_ == CatState::ComeWhenCalled;
    const bool playing = (toy_ != Toy::None && state_ != CatState::LaserRest) || state_ == CatState::Zoomies;
    const float energy = state_ == CatState::Sleep ? kEnergySleep : running ? kEnergyChase : kEnergyAwake;
    energy_ = std::clamp(energy_ + energy * dt / 60, 0.0f, 100.0f);
    play_ = std::clamp(play_ + (playing ? kPlayPlaying : kPlayRest) * dt / 60, 0.0f, 100.0f);
}

void Brain::stepBig(float dt) {
    if (!big() || !bigCounting_) return;
    bigLeft_ -= dt;
    if (bigLeft_ > kBigWarning) return;
    if (bigLeft_ > 0) {
        static const float wobble[] = {2, 1.5f, 2, 1.5f, 1, 1.5f, 2, 1};
        size_ = wobble[static_cast<int>((kBigWarning - bigLeft_) / 0.25f) % 8];
        world_.setCatSize(size_);
        return;
    }
    if (!grounded() || state_ == CatState::Pounce || state_ == CatState::InPot) {
        bigLeft_ = 0.001f;  // wait until it is on the floor
        size_ = kBigFactor;
        world_.setCatSize(size_);
        return;
    }
    bigLeft_ = 0;
    bigCounting_ = false;
    size_ = 1;
    world_.setCatSize(size_);
    const Vec2 at = world_.cat().pos;
    emit(SoundId::Shrink, at);
    effects_.push_back({AnimId::Smoke, at, scaled(kCatHeight * 0.5f)});
    toy_ = Toy::None;
    enter(CatState::Confused);
}

void Brain::stepCues(float dt) {
    AnimId emote = AnimId::None;
    if (alertLeft_ > 0 && state_ != CatState::Held && state_ != CatState::InPot) emote = AnimId::EmoteAlert;
    else if (state_ == CatState::Petted || (state_ == CatState::Sleep && petting_)) emote = AnimId::EmoteHeart;
    else if (state_ == CatState::Sleep) emote = AnimId::EmoteZzz;
    else if (state_ == CatState::Searching || state_ == CatState::Confused) emote = AnimId::EmoteQuestion;
    emoteTime_ = emote == emote_ ? std::fmod(emoteTime_ + dt, 60.0f) : 0;
    emote_ = emote;

    syncPurr();

    if (isRun(anim_) && floorSpeed(world_.cat().vel) > 1 && grounded()) {
        const int f = frame();
        if (f != lastStep_ && (f == 0 || f == 3)) emit(SoundId::PawStep, world_.cat().pos);
        lastStep_ = f;
    } else {
        lastStep_ = -1;
    }

    sinceMeow_ += dt;
    const bool idle = state_ == CatState::Sit || state_ == CatState::Walk || state_ == CatState::Groom ||
                      state_ == CatState::WatchCursor;
    if (sinceMeow_ > 600 && idle && rng_.chance(dt / 60) && !world_.catCovered(world_.cat().pos)) {
        sinceMeow_ = 0;
        emit(SoundId::Meow, world_.cat().pos);
    }
}

// --- helpers ---

bool Brain::move(Vec2 target, float speed, float dt) {
    const bool arrived = world_.moveCat(target, speed, dt);
    const Vec2 v = world_.cat().vel;
    const float across = std::abs(v.x), deep = std::abs(v.y) / kDepth;
    if (across + deep < 1) {
        face(target.x);
        return arrived;
    }
    const bool running = speed > 2 * kWalkSpeed;  // big cats are slower, but not that slow
    const bool wasDeep = anim_ == AnimId::CatWalkToward || anim_ == AnimId::CatWalkAway ||
                         anim_ == AnimId::CatRunToward || anim_ == AnimId::CatRunAway;
    // Different thresholds for entering and leaving, so that the choice does not flicker.
    if (deep > (wasDeep ? 1.2f : 1.6f) * across) {
        if (v.y > 0) setAnim(running ? AnimId::CatRunToward : AnimId::CatWalkToward);
        else setAnim(running ? AnimId::CatRunAway : AnimId::CatWalkAway);
    } else {
        setAnim(running ? AnimId::CatRunSide : AnimId::CatWalkSide);
    }
    if (across > 8) left_ = v.x < 0;
    return arrived;
}

bool Brain::grounded() const { return !world_.cat().airborne() && !world_.cat().held; }

float Brain::scaled(float v) const { return v * world_.bodyScale() * size_; }

Vec2 Brain::catSpot(Vec2 p) const { return world_.clampToFloor(p, scaled(kCatWidth * 0.5f), scaled(kCatHeight)); }

// Left or right of the target: the nearer side, unless there is no room there.
Vec2 Brain::sideSpot(Vec2 target, float reach) const {
    const float side = world_.cat().pos.x < target.x ? -1.0f : 1.0f;
    const Vec2 near = catSpot({target.x + side * reach, target.y});
    if (std::abs(near.x - target.x) >= reach - 8) return near;
    const Vec2 far = catSpot({target.x - side * reach, target.y});
    return std::abs(far.x - target.x) > std::abs(near.x - target.x) ? far : near;
}

void Brain::face(float x) {
    const float dx = x - world_.cat().pos.x;
    if (std::abs(dx) > 6) left_ = dx < 0;
}

void Brain::look(Vec2 p) {
    face(p.x);
    const float dy = p.y - (world_.cat().screen().y - scaled(50));
    setAnim(AnimId::CatLook, dy < -60 ? 0 : dy > 50 ? 2 : 1);
}

void Brain::setAnim(AnimId a, int pose) {
    pose_ = pose;
    if (a == anim_) return;
    // Changing direction keeps the step phase.
    if (!(isWalk(a) && isWalk(anim_)) && !(isRun(a) && isRun(anim_))) animTime_ = 0;
    anim_ = a;
}

void Brain::emit(SoundId id, Vec2 at, bool stop) {
    SoundEvent e;
    e.id = id;
    e.pitch = big() ? 0.7f : 1.0f;
    e.stop = stop;
    e.at = at;
    sounds_.push_back(e);
}

void Brain::syncPurr() {
    const bool want = state_ == CatState::Petted || (state_ == CatState::Sleep && petting_);
    if (want == purring_) return;
    purring_ = want;
    emit(SoundId::Purr, world_.cat().pos, !want);
}

}  // namespace dc
