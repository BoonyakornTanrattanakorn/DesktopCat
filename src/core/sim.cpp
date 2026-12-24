#include "sim.h"

#include <iterator>

namespace dc {
namespace {

using namespace tune;

constexpr float kStrokeJitter = 6;    // smaller reversals are not a turn
constexpr float kStrokeTimeout = 0.7f;
constexpr float kBounceAudible = 80;  // slower ball impacts are silent

}  // namespace

Sim::Sim(uint64_t seed) : rng_(seed), world_(rng_), brain_(world_, rng_) {}

Vec2 Sim::restingPlace(ObjectId id, Vec2 pos) const {
    const float s = world_.bodyScale();
    float hw = kCatWidth * 0.5f * brain_.size(), h = kCatHeight * brain_.size();
    if (id == ObjectId::Ball) hw = kBallRadius, h = 2 * kBallRadius;
    if (id == ObjectId::Pot) hw = kPotHalfWidth, h = kPotMouthHeight;
    return world_.clampToFloor(pos, hw * s, h * s);
}

void Sim::setFloor(FloorInfo info) {
    world_.setFloor(std::move(info));
    if (!placed_ && world_.hasFloor()) placeAll();
}

// Bottom right of the primary area, with the cat falling in from the top of the screen.
void Sim::placeAll() {
    placed_ = true;
    const Rect a = world_.floor().areas.front();
    const float s = world_.bodyScale();
    world_.pot().pos = restingPlace(ObjectId::Pot, {a.r - 100 * s, a.b - 30 * s});
    world_.ball().pos = restingPlace(ObjectId::Ball, {a.r - 230 * s, a.b - 20 * s});
    Body& cat = world_.cat();
    cat.pos = restingPlace(ObjectId::Cat, {a.r - 360 * s, a.b - 30 * s});
    cat.z = std::max(0.0f, cat.pos.y - a.t);
}

void Sim::setBodyScale(float s) { world_.setBodyScale(s); }
void Sim::setBigSeconds(float s) { brain_.setBigSeconds(s); }

void Sim::setVisible(ObjectId id, bool visible) {
    if (id != ObjectId::Ball && id != ObjectId::Pot) return;
    Body& b = world_.body(id);
    if (b.visible == visible) return;
    b.visible = visible;
    if (pressed_ == id) pressed_ = dragging_ = ObjectId::None;
    b.held = false;
    b.z = b.vz = 0;
    b.vel = {};
    if (!visible && id == ObjectId::Ball) brain_.onBallHidden();
}

bool Sim::visible(ObjectId id) const {
    if (id == ObjectId::Ball) return world_.ball().visible;
    if (id == ObjectId::Pot) return world_.pot().visible;
    return true;
}

void Sim::setLaser(bool on) {
    laser_ = on;
    laserStill_ = 0;
}

bool Sim::laserVisible() const {
    return laser_ && world_.onFloor(input_.cursor) && !world_.pointCovered(input_.cursor);
}

void Sim::callCat(Vec2 where) { brain_.call(where); }

void Sim::placeObject(ObjectId id, Vec2 pos) {
    if (id == ObjectId::None || !world_.hasFloor()) return;
    Body& b = world_.body(id);
    b.pos = restingPlace(id, pos);
    // A hair above the floor, so that the cat still gets its landing.
    b.z = id == ObjectId::Cat ? 0.1f : 0.0f;
    b.vz = 0;
    b.vel = {};
}

// --- mouse ---

void Sim::pointerDown(ObjectId id, Vec2 p, double now) {
    pointerCancel();
    if (id == ObjectId::None || !world_.hasFloor()) return;
    if (id == ObjectId::Cat && brain_.catHidden()) return;
    if (id == ObjectId::Ball && brain_.ballHugged()) return;
    if (!visible(id)) return;
    endStroking();
    pressed_ = id;
    pressPoint_ = p;
    grabOffset_ = world_.body(id).screen() - p;
    samples_.assign(1, {p, now});
}

void Sim::follow(Vec2 cursor) {
    Vec2 feet = cursor + grabOffset_;
    if (dragging_ == ObjectId::Cat)  // hangs from its back
        feet = cursor + Vec2{0, kCatGrabAboveFeet * world_.bodyScale() * brain_.size()};
    world_.hold(dragging_, feet);
}

void Sim::pointerMove(Vec2 p, double now) {
    if (pressed_ == ObjectId::None) return;
    samples_.push_back({p, now});
    // Keep one sample older than the throw window, to interpolate from.
    while (samples_.size() > 2 && samples_[1].t <= now - kThrowWindow) samples_.erase(samples_.begin());

    if (dragging_ == ObjectId::None) {
        if (length(p - pressPoint_) <= kDragThreshold) return;
        // The cat may have gone into the pot or taken the ball since the press.
        if ((pressed_ == ObjectId::Cat && brain_.catHidden()) || (pressed_ == ObjectId::Ball && brain_.ballHugged())) {
            pressed_ = ObjectId::None;
            return;
        }
        dragging_ = pressed_;
        if (dragging_ == ObjectId::Cat) brain_.onPickedUp();
    }
    follow(p);
}

// Movement over the last kThrowWindow seconds, zero if the mouse had come to rest.
Vec2 Sim::throwVelocity(Vec2 p, double now) const {
    if (samples_.empty()) return {};
    const double from = std::max(now - kThrowWindow, samples_.front().t);
    Vec2 start = samples_.front().p;
    Sample prev = samples_.front();
    for (size_t i = 1; i <= samples_.size(); ++i) {
        const Sample next = i < samples_.size() ? samples_[i] : Sample{p, now};
        if (next.t >= from) {
            const double span = next.t - prev.t;
            const float f = span > 0 ? static_cast<float>(std::clamp((from - prev.t) / span, 0.0, 1.0)) : 1.0f;
            start = prev.p + (next.p - prev.p) * f;
            break;
        }
        prev = next;
        start = next.p;
    }
    const float dt = static_cast<float>(now - from);
    return dt > 0.004f ? (p - start) * (1 / dt) : Vec2{};
}

void Sim::endPress(Vec2 throwVel) {
    const ObjectId dragged = dragging_;
    pressed_ = dragging_ = ObjectId::None;
    samples_.clear();
    if (dragged == ObjectId::None) return;
    world_.release(dragged, throwVel);
    if (dragged == ObjectId::Cat) brain_.onReleased();
}

void Sim::pointerUp(Vec2 p, double now) {
    if (dragging_ != ObjectId::None) {
        follow(p);
        endPress(throwVelocity(p, now));
        return;
    }
    if (pressed_ == ObjectId::Cat && !brain_.catHidden()) brain_.onPoked();
    endPress({});
}

void Sim::pointerCancel() { endPress({}); }

void Sim::endStroking() {
    turns_.clear();
    strokeDir_ = 0;
    strokeIdle_ = 1e9f;
    if (petting_) brain_.setPetting(false);
    petting_ = false;
}

void Sim::pointerHover(ObjectId id, Vec2 p, double now) {
    if (id != ObjectId::Cat || pressed_ != ObjectId::None || brain_.catHidden()) return;
    if (strokeIdle_ > kStrokeTimeout) {  // a new stroke
        endStroking();
        strokeX_ = p.x;
        strokeIdle_ = 0;
        return;
    }
    const float moved = p.x - strokeX_;
    if (strokeDir_ == 0) {
        if (std::abs(moved) >= kStrokeJitter) {
            strokeDir_ = moved > 0 ? 1 : -1;
            strokeX_ = p.x;
        }
    } else if (moved * strokeDir_ > 0) {
        strokeX_ = p.x;
    } else if (-moved * strokeDir_ >= kStrokeJitter) {
        strokeDir_ = -strokeDir_;
        strokeX_ = p.x;
        strokeIdle_ = 0;
        turns_.push_back(now);
        std::erase_if(turns_, [&](double t) { return now - t > kStrokeWindow; });
        if (petting_ || static_cast<int>(turns_.size()) >= kStrokeTurns) {
            petting_ = true;
            brain_.setPetting(true);
        }
    }
}

// --- simulation ---

void Sim::update(double realSeconds, const FrameInput& in) {
    input_ = in;
    if (!world_.hasFloor()) return;
    if (laser_ && length(in.cursor - lastCursor_) > 1) laserStill_ = 0;
    lastCursor_ = in.cursor;
    if (dragging_ != ObjectId::None) follow(in.cursor);

    accumulator_ += std::clamp(realSeconds, 0.0, static_cast<double>(kMaxFrame));
    while (accumulator_ >= kStep - 1e-7) {
        accumulator_ -= kStep;
        step();
    }
}

void Sim::step() {
    time_ = std::fmod(time_ + kStep, 3600.0f);
    if (laser_ && (laserStill_ += kStep) >= kLaserAutoOff) laser_ = false;
    strokeIdle_ += kStep;
    if (petting_ && strokeIdle_ > kStrokeTimeout) endStroking();

    world_.step(kStep);
    for (const WorldEvent& e : world_.takeEvents()) {
        brain_.onWorldEvent(e);
        if (e.type == WorldEvent::BallBounced && e.speed > kBounceAudible)
            sounds_.push_back({SoundId::BallBounce, std::clamp(e.speed / 1200, 0.15f, 1.0f), 1, false,
                               world_.ball().pos});
    }
    BrainInput bi;
    bi.cursor = input_.cursor;
    bi.laserVisible = laserVisible();
    bi.userIdle = input_.userIdle;
    bi.hour = input_.hour;
    brain_.step(kStep, bi);
    collectSounds();

    const Body& ball = world_.ball();
    if (ball.visible && !ball.held) ballRoll_ += (ball.vel.x < 0 ? -1.0f : 1.0f) * length(ball.vel) * kStep;
    ballRoll_ = std::fmod(ballRoll_, 10000.0f);
}

void Sim::collectSounds() {
    for (const SoundEvent& e : brain_.takeSounds()) sounds_.push_back(e);
    if (sounds_.size() > 512) sounds_.erase(sounds_.begin(), sounds_.end() - 256);
}

std::vector<SoundEvent> Sim::takeSounds() {
    collectSounds();
    const Body& cat = world_.cat();
    const bool catUnseen = world_.catCovered(cat.screen());
    std::vector<SoundEvent> out;
    for (const SoundEvent& e : sounds_) {
        const bool loop = soundDef(e.id).loops;
        const bool hidden = world_.pointCovered(e.at) || (catUnseen && floorDistance(e.at, cat.pos) < 2);
        if (!e.stop && hidden) continue;
        if (loop) loopOn_[static_cast<int>(e.id)] = !e.stop;
        out.push_back(e);
    }
    sounds_.clear();
    if (catUnseen || brain_.catHidden()) {
        for (int i = 0; i < static_cast<int>(SoundId::Count); ++i)
            if (loopOn_[i]) {
                out.push_back({static_cast<SoundId>(i), 1, 1, true, cat.pos});
                loopOn_[i] = false;
            }
    }
    return out;
}

// --- output ---

std::vector<DrawItem> Sim::draw() const {
    std::vector<DrawItem> out;
    if (!world_.hasFloor()) return out;
    const float s = world_.bodyScale();
    const float size = brain_.size();
    const Body &cat = world_.cat(), &ball = world_.ball(), &pot = world_.pot();
    const bool showCat = !brain_.catHidden();
    const bool showBall = ball.visible && !brain_.ballHugged();
    const bool showPot = pot.visible || brain_.catHidden();  // a transformation finishes first

    auto shadow = [&](Slot slot, const Body& b, float width) {
        const float high = std::clamp(b.z / 300, 0.0f, 1.0f);
        DrawItem d{slot};
        d.at = b.pos;
        d.shadowWidth = width * 0.8f * (1 - 0.4f * high);
        d.alpha = 0.35f - 0.23f * high;
        out.push_back(d);
    };
    if (showPot) shadow(Slot::ShadowPot, pot, 2 * kPotHalfWidth * s);
    if (showBall) shadow(Slot::ShadowBall, ball, 2 * kBallRadius * s);
    if (showCat) shadow(Slot::ShadowCat, cat, kCatWidth * s * size);

    struct Solid {
        float depth;
        bool lifted;
        DrawItem item;
    };
    Solid solids[3];
    int n = 0;
    auto solid = [&](Slot slot, const Body& b, AnimId anim, int frame, ObjectId target) -> DrawItem& {
        DrawItem d{slot, anim, frame};
        d.at = b.screen();
        d.clickTarget = target;
        solids[n] = {b.pos.y, b.held || b.z > 0, d};
        return solids[n++].item;
    };
    if (showCat) {
        DrawItem& d = solid(Slot::Cat, cat, brain_.anim(), brain_.frame(), ObjectId::Cat);
        d.flip = brain_.facingLeft();
        d.scale = size;
    }
    if (showBall) {
        const int frames = animDef(AnimId::BallRoll).frames;
        const float perFrame = 6.2831853f * kBallRadius * s / frames;
        const int frame = static_cast<int>(std::floor(ballRoll_ / perFrame)) % frames;
        solid(Slot::Ball, ball, AnimId::BallRoll, (frame + frames) % frames, ObjectId::Ball);
    }
    if (showPot) solid(Slot::Pot, pot, brain_.potAnim(), brain_.potFrame(), ObjectId::Pot);
    std::stable_sort(solids, solids + n, [](const Solid& a, const Solid& b) {
        return a.depth != b.depth ? a.depth < b.depth : a.lifted < b.lifted;
    });
    for (int i = 0; i < n; ++i) out.push_back(solids[i].item);

    // One window each, so only the youngest effect of a kind is shown.
    for (auto [anim, slot] : {std::pair{AnimId::Smoke, Slot::Smoke}, std::pair{AnimId::Sparkle, Slot::Sparkle}}) {
        const Effect* youngest = nullptr;
        for (const Effect& e : brain_.effects())
            if (e.anim == anim && (!youngest || e.age < youngest->age)) youngest = &e;
        if (!youngest) continue;
        DrawItem d{slot, anim, animDef(anim).frameAt(youngest->age)};
        d.at = {youngest->pos.x, youngest->pos.y - youngest->z};
        d.scale = youngest->scale;
        out.push_back(d);
    }
    if (showCat && brain_.emote() != AnimId::None) {
        DrawItem d{Slot::Emote, brain_.emote(), brain_.emoteFrame()};
        d.at = {cat.pos.x, cat.pos.y - cat.z - kCatHeight * s * size};
        d.scale = 1 + (size - 1) * 0.35f;
        out.push_back(d);
    }
    if (laserVisible()) {
        DrawItem d{Slot::Laser, AnimId::LaserDot, animDef(AnimId::LaserDot).frameAt(time_)};
        d.at = input_.cursor;
        out.push_back(d);
    }
    return out;
}

float Sim::wantedRate() const {
    auto moving = [](const Body& b) { return b.airborne() || b.vel.x != 0 || b.vel.y != 0; };
    const CatState state = brain_.state();
    if (dragging_ != ObjectId::None || laser_ || !brain_.effects().empty()) return 60;
    if ((!brain_.catHidden() && world_.cat().airborne()) || (world_.ball().visible && moving(world_.ball())) ||
        world_.pot().airborne())
        return 60;
    switch (state) {
        case CatState::Chase:
        case CatState::Zoomies:
        case CatState::ComeWhenCalled:
        case CatState::Pounce:
        case CatState::InPot:
        case CatState::Held:
        case CatState::Falling: return 60;
        default: break;
    }
    if (strokeIdle_ <= kStrokeTimeout) return 30;
    switch (state) {
        case CatState::Sit:
        case CatState::WatchCursor:
        case CatState::LaserRest: return 10;
        case CatState::Sleep: return 2;
        default: return 30;
    }
}

}  // namespace dc
