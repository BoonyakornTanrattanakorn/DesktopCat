#include "world.h"

namespace dc {
namespace {

using namespace tune;

constexpr float kEps = 0.01f;
constexpr float kBigThreshold = 1.2f;  // cat sizes above this do not fit in the pot
constexpr float kSubStep = 4;          // longest distance moved without a collision check

// Is q (possibly flat) covered by areas[i..]?
bool covers(const std::vector<Rect>& areas, Rect q, size_t i) {
    if (i >= areas.size()) return false;
    const Rect& a = areas[i];
    auto overlap = [](float lo, float hi, float l, float r) {
        return hi - lo > kEps ? lo < r - kEps && l < hi - kEps : lo >= l - kEps && lo <= r + kEps;
    };
    if (!overlap(q.l, q.r, a.l, a.r) || !overlap(q.t, q.b, a.t, a.b)) return covers(areas, q, i + 1);
    if (q.l < a.l - kEps && !covers(areas, {q.l, q.t, a.l, q.b}, i + 1)) return false;
    if (q.r > a.r + kEps && !covers(areas, {a.r, q.t, q.r, q.b}, i + 1)) return false;
    const float l = std::max(q.l, a.l), r = std::min(q.r, a.r);
    if (q.t < a.t - kEps && !covers(areas, {l, q.t, r, a.t}, i + 1)) return false;
    if (q.b > a.b + kEps && !covers(areas, {l, a.b, r, q.b}, i + 1)) return false;
    return true;
}

bool same(const std::vector<Rect>& a, const std::vector<Rect>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Rect& x, const Rect& y) {
        return x.l == y.l && x.t == y.t && x.r == y.r && x.b == y.b;
    });
}

// Position relative to an ellipse, scaled so that the rim has length 1.
Vec2 toUnit(Vec2 p, Vec2 centre, float a, float b) { return {(p.x - centre.x) / a, (p.y - centre.y) / b}; }
Vec2 fromUnit(Vec2 u, Vec2 centre, float a, float b) { return {centre.x + u.x * a, centre.y + u.y * b}; }

float segmentDistance(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 d = b - a;
    const float len2 = d.x * d.x + d.y * d.y;
    const float t = len2 > 0 ? std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / len2, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + d * t));
}

float fall(float vz, float dt) { return std::max(vz - kGravity * dt, -kMaxFall); }

}  // namespace

World::World(Rng& rng) : rng_(rng) {}

Body& World::body(ObjectId id) { return id == ObjectId::Ball ? ball_ : id == ObjectId::Pot ? pot_ : cat_; }

float World::halfWidth(ObjectId id) const {
    if (id == ObjectId::Ball) return kBallRadius * bodyScale_;
    if (id == ObjectId::Pot) return kPotHalfWidth * bodyScale_;
    return kCatWidth * 0.5f * bodyScale_ * catSize_;
}

float World::height(ObjectId id) const {
    if (id == ObjectId::Ball) return 2 * kBallRadius * bodyScale_;
    if (id == ObjectId::Pot) return kPotMouthHeight * bodyScale_;
    return kCatHeight * bodyScale_ * catSize_;
}

// --- floor ---

void World::setFloor(FloorInfo info) {
    const bool moved = !same(floor_.areas, info.areas);
    floor_ = std::move(info);
    if (!moved) return;
    for (ObjectId id : {ObjectId::Cat, ObjectId::Ball, ObjectId::Pot}) {
        Body& b = body(id);
        if (!b.held) b.pos = clampToFloor(b.pos, halfWidth(id), height(id));
    }
    best_ = 1e9f;
}

bool World::onFloor(Vec2 p) const { return covers(floor_.areas, {p.x, p.y, p.x, p.y}, 0); }

bool World::fits(Vec2 p, float hw, float h) const {
    return floor_.areas.empty() || covers(floor_.areas, {p.x - hw, p.y - h, p.x + hw, p.y}, 0);
}

Vec2 World::clampToFloor(Vec2 p, float hw, float h) const {
    if (fits(p, hw, h)) return p;
    // The nearest valid point has each coordinate either unchanged or on an inset edge.
    std::vector<float> xs{p.x}, ys{p.y};
    for (const Rect& a : floor_.areas) {
        xs.insert(xs.end(), {a.l + hw, a.r - hw});
        ys.insert(ys.end(), {a.t + h, a.b});
    }
    Vec2 best = p;
    float bestD = -1;
    for (float x : xs)
        for (float y : ys) {
            const float d = length(Vec2{x, y} - p);
            if ((bestD < 0 || d < bestD) && fits({x, y}, hw, h)) best = {x, y}, bestD = d;
        }
    if (bestD >= 0) return best;
    // The body is larger than every area: centre it on the nearest one.
    for (const Rect& a : floor_.areas) {
        const Vec2 q{a.width() >= 2 * hw ? std::clamp(p.x, a.l + hw, a.r - hw) : (a.l + a.r) * 0.5f,
                     a.height() >= h ? std::clamp(p.y, a.t + h, a.b) : a.b};
        const float d = length(q - p);
        if (bestD < 0 || d < bestD) best = q, bestD = d;
    }
    return best;
}

void World::settle(Body& b, float hw, float h) const {
    const Vec2 q = clampToFloor(b.pos, hw, h);
    if (b.z > 0) b.z = std::max(0.0f, b.z + q.y - b.pos.y);  // keep the place on screen
    b.pos = q;
}

bool World::pointCovered(Vec2 p) const {
    return std::any_of(floor_.covered.begin(), floor_.covered.end(), [&](const Rect& r) { return r.contains(p); });
}

float World::coveredShare(Vec2 feet) const {
    if (floor_.covered.empty()) return 0;
    constexpr int n = 4;  // sample points, so overlapping windows are not counted twice
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    int hidden = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            hidden += pointCovered({feet.x - hw + 2 * hw * (i + 0.5f) / n, feet.y - h + h * (j + 0.5f) / n});
    return hidden / static_cast<float>(n * n);
}

bool World::catCovered(Vec2 feet) const { return coveredShare(feet) > 1.0f / 3; }

bool World::onIcons(Vec2 feet) const {
    const float hw = halfWidth(ObjectId::Cat);
    const Rect body{feet.x - hw, feet.y - height(ObjectId::Cat), feet.x + hw, feet.y};
    return std::any_of(floor_.icons.begin(), floor_.icons.end(), [&](const Rect& r) { return r.intersects(body); });
}

bool World::potHides(Vec2 feet, float hw, float h) const {
    if (!potSolid()) return false;
    return feet.y < pot_.pos.y && std::abs(feet.x - pot_.pos.x) < halfWidth(ObjectId::Pot) + hw * 0.3f &&
           feet.y - h * 0.5f > pot_.pos.y - height(ObjectId::Pot);
}

// Cat positions worth testing: a grid over every area, and places beside each window.
std::vector<Vec2> World::candidates(int columns, int rows) const {
    std::vector<Vec2> out;
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    auto add = [&](Vec2 p) { out.push_back(clampToFloor(p, hw, h)); };
    const int shrink = floor_.areas.size() > 2 ? 2 : 1;
    for (const Rect& a : floor_.areas) {
        const float l = a.l + hw, r = std::max(l, a.r - hw), t = a.t + h, b = std::max(t, a.b);
        const int nx = columns / shrink, ny = rows / shrink;
        for (int i = 0; i <= nx; ++i) {
            const float x = l + (r - l) * i / nx;
            for (int j = 0; j <= ny; ++j) add({x, t + (b - t) * j / ny});
            add({x, std::max(t, b - kRestStrip * 0.5f)});
        }
    }
    const size_t windows = std::min<size_t>(floor_.covered.size(), 16);
    for (size_t i = 0; i < windows; ++i) {
        const Rect& c = floor_.covered[i];
        const float mx = (c.l + c.r) * 0.5f, my = (c.t + c.b) * 0.5f;
        for (Vec2 p : {Vec2{c.l - hw, c.b}, Vec2{c.r + hw, c.b}, Vec2{c.l - hw, my}, Vec2{c.r + hw, my},
                       Vec2{mx, c.b + h}, Vec2{mx, c.t}})
            add(p);
    }
    return out;
}

std::optional<Vec2> World::pickRestSpot(Vec2 from) {
    if (!hasFloor()) return {};
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    std::vector<Vec2> list = candidates(8, 4);
    list.push_back(clampToFloor(from, hw, h));
    std::optional<Vec2> best;
    float bestScore = 0;
    for (Vec2 c : list) {
        const float share = coveredShare(c);
        if (share > 1.0f / 3) continue;
        float score = floorDistance(c, from) + share * 300 + rng_.range(0, 40);
        if (onIcons(c)) score += 1e5f;
        if (potSolid() && (potHides(c, hw, h) || length(aroundPot(c, hw * 0.6f, 10, hw, h) - c) > 1)) score += 1e6f;
        if (onFloor({c.x, c.y + kRestStrip})) score += 100;  // not in the lowest strip
        if (!best || score < bestScore) best = c, bestScore = score;
    }
    return best;
}

std::optional<Vec2> World::pickWalkTarget(Vec2 from) {
    if (!hasFloor()) return {};
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    auto good = [&](Vec2 c) {
        return !catCovered(c) && !potHides(c, hw, h) && floorDistance(c, from) > 40 &&
               (!potSolid() || length(aroundPot(c, hw * 0.6f, 10, hw, h) - c) < 1);
    };
    for (int i = 0; i < 40; ++i) {
        const Rect& a = floor_.areas[rng_.index(static_cast<int>(floor_.areas.size()))];
        const Vec2 c = clampToFloor({rng_.range(a.l, a.r), rng_.range(a.t, a.b)}, hw, h);
        if (good(c)) return c;
    }
    std::vector<Vec2> open;
    for (Vec2 c : candidates(8, 4))
        if (!catCovered(c)) open.push_back(c);
    if (open.empty()) return {};
    return open[rng_.index(static_cast<int>(open.size()))];
}

std::optional<Vec2> World::nearestVisible(Vec2 p) const {
    if (!hasFloor()) return {};
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    const Vec2 here = clampToFloor(p, hw, h);
    if (!catCovered(here)) return here;
    std::optional<Vec2> best;
    float bestD = 0;
    for (Vec2 c : candidates(16, 9)) {
        const float d = floorDistance(c, p);
        if ((!best || d < bestD) && !catCovered(c)) best = c, bestD = d;
    }
    if (best) {  // close the gap to p that the grid leaves
        Vec2 far = here;
        for (int i = 0; i < 10; ++i) {
            const Vec2 mid = clampToFloor((*best + far) * 0.5f, hw, h);
            (catCovered(mid) ? far : *best) = mid;
        }
    }
    return best;
}

// --- pot ---

Vec2 World::potMouth() const { return {pot_.pos.x, pot_.pos.y - pot_.z - height(ObjectId::Pot)}; }

Vec2 World::aroundPot(Vec2 p, float padX, float padY, float hw, float h) const {
    const float a = halfWidth(ObjectId::Pot) + padX, b = kPotHalfDepth * bodyScale_ + padY;
    const Vec2 u = toUnit(p, pot_.pos, a, b);
    if (length(u) >= 1) return p;
    Vec2 best = fromUnit(length(u) > 0 ? u * (1.02f / length(u)) : Vec2{0, 1.02f}, pot_.pos, a, b);
    if (fits(best, hw, h)) return best;
    float bestD = -1;
    for (int i = 0; i < 48; ++i) {
        const float angle = i * 6.2831853f / 48;
        const Vec2 q = fromUnit({1.02f * std::cos(angle), 1.02f * std::sin(angle)}, pot_.pos, a, b);
        const float d = floorDistance(p, q);
        if ((bestD < 0 || d < bestD) && fits(q, hw, h)) best = q, bestD = d;
    }
    return best;
}

float World::roomToSide(Vec2 p) const {
    const float reach = 250 * bodyScale_;
    const bool left = onFloor({p.x - reach, p.y}), right = onFloor({p.x + reach, p.y});
    if (left != right) return right ? 1.0f : -1.0f;
    return rng_.chance(0.5f) ? 1.0f : -1.0f;
}

bool World::catOverPot() const {
    if (catSize_ > kBigThreshold || !potSolid()) return false;
    const Vec2 feet = cat_.screen();
    const Vec2 grab{feet.x, feet.y - kCatGrabAboveFeet * bodyScale_ * catSize_};
    return segmentDistance(potMouth(), grab, feet) <= kPotCapture * bodyScale_;
}

// --- physics ---

void World::step(float dt) {
    stepPot(dt);
    stepBall(dt);
    stepCat(dt);
    hitCat();
}

void World::stepPot(float dt) {
    if (pot_.held) return;
    settle(pot_, halfWidth(ObjectId::Pot), height(ObjectId::Pot));
    if (!pot_.airborne()) return;
    pot_.vz = fall(pot_.vz, dt);
    pot_.z += pot_.vz * dt;
    if (pot_.z <= 0) {
        events_.push_back({WorldEvent::PotLanded, -pot_.vz});
        pot_.z = pot_.vz = 0;
    }
}

void World::spitBall() {
    events_.push_back({WorldEvent::BallFellInPot, -ball_.vz});
    const float side = roomToSide(pot_.pos);
    ball_.pos = pot_.pos;
    ball_.z = height(ObjectId::Pot) + 2;
    ball_.vz = 600;
    ball_.vel = {side * rng_.range(230, 340) * bodyScale_, rng_.range(-30, 60) * bodyScale_};
}

void World::stepBall(float dt) {
    Body& b = ball_;
    if (b.held || !b.visible) return;
    const float r = halfWidth(ObjectId::Ball), h = height(ObjectId::Ball);
    settle(b, r, h);

    const float travel = std::max(length(b.vel), std::abs(b.vz) + kGravity * dt) * dt;
    const int n = std::clamp(static_cast<int>(std::ceil(travel / kSubStep)), 1, 32);
    const float s = dt / n;
    const float rim = height(ObjectId::Pot);
    const float potA = halfWidth(ObjectId::Pot), potB = kPotHalfDepth * bodyScale_;
    for (int i = 0; i < n; ++i) {
        const Vec2 before = b.pos;
        const float zBefore = b.z;
        if (b.airborne()) {
            b.vz = fall(b.vz, s);
            b.z += b.vz * s;
        }

        // Edges, one axis at a time so that the ball can roll on to the next monitor.
        const Vec2 alongX{b.pos.x + b.vel.x * s, b.pos.y};
        if (fits(alongX, r, h)) {
            b.pos = alongX;
        } else {
            events_.push_back({WorldEvent::BallBounced, std::abs(b.vel.x)});
            b.vel.x *= -kBallBounce;
        }
        const Vec2 alongY{b.pos.x, b.pos.y + b.vel.y * s};
        if (fits(alongY, r, h)) {
            b.pos = alongY;
        } else {
            events_.push_back({WorldEvent::BallBounced, std::abs(b.vel.y)});
            b.vel.y *= -kBallBounce;
        }

        if (potSolid()) {
            if (b.vz < 0 && zBefore >= rim && b.z < rim && length(toUnit(b.pos, pot_.pos, potA, potB)) < 1) {
                spitBall();
                return;
            }
            const float a = potA + r, d = potB + r * kDepth;
            const Vec2 u = toUnit(b.pos, pot_.pos, a, d);
            const float q = length(u);
            if (b.z < rim && q < 1) {
                const Vec2 normal{u.x / a, u.y / d};
                const float len = length(normal);
                const Vec2 nv = len > 0 ? normal * (1 / len) : Vec2{0, 1};
                const float into = b.vel.x * nv.x + b.vel.y * nv.y;
                if (into < 0) {
                    events_.push_back({WorldEvent::BallBounced, -into});
                    b.vel = b.vel - nv * ((1 + kBallBounce) * into);
                }
                Vec2 out = fromUnit(q > 0 ? u * (1.001f / q) : Vec2{0, 1.001f}, pot_.pos, a, d);
                if (!fits(out, r, h)) {
                    const bool wasClear = length(toUnit(before, pot_.pos, a, d)) >= 1;
                    out = wasClear ? before : clampToFloor(aroundPot(b.pos, r, r * kDepth, r, h), r, h);
                }
                b.pos = out;
            }
        }

        if (b.z <= 0 && b.vz < 0) {
            const float impact = -b.vz;
            if (impact > 40) events_.push_back({WorldEvent::BallBounced, impact});
            b.z = 0;
            b.vz = impact * kBallBounce > 80 ? impact * kBallBounce : 0;
            b.vel = b.vel * 0.9f;
        }
    }

    if (b.airborne()) return;
    const float speed = length({b.vel.x, b.vel.y / kDepth});
    const float slower = speed - kBallFriction * dt;
    b.vel = slower > 0 ? b.vel * (slower / speed) : Vec2{};
    if (slower <= 0) nudgeBall();
}

// A ball at rest behind the pot rolls out to where it can be grabbed.
void World::nudgeBall() {
    const float r = halfWidth(ObjectId::Ball), h = height(ObjectId::Ball);
    const float potA = halfWidth(ObjectId::Pot);
    const float dx = ball_.pos.x - pot_.pos.x;
    if (!potSolid() || ball_.pos.y >= pot_.pos.y || std::abs(dx) >= potA ||
        ball_.pos.y - r <= pot_.pos.y - height(ObjectId::Pot))
        return;
    float side = dx >= 0 ? 1.0f : -1.0f;
    if (!fits({pot_.pos.x + side * (potA + r + 8), ball_.pos.y}, r, h)) side = -side;
    const float distance = potA + r + 6 - side * dx;
    ball_.vel = {side * std::sqrt(2 * kBallFriction * distance), 0};
}

void World::hitCat() {
    const float r = halfWidth(ObjectId::Ball);
    const float s = bodyScale_ * catSize_;
    const bool inReach = ball_.visible && !ball_.held && cat_.visible && !cat_.held && !catInPot_ && cat_.z <= 0 &&
                         ball_.z < height(ObjectId::Cat) * 0.8f &&
                         length(toUnit(ball_.pos, cat_.pos, kCatWidth * 0.375f * s + r, 14 * s + r * kDepth)) < 1;
    const float speed = length({ball_.vel.x, ball_.vel.y / kDepth});
    if (inReach && !touching_ && speed > 40) {
        events_.push_back({WorldEvent::BallHitCat, speed});
        touching_ = true;
    }
    if (!inReach) touching_ = false;
}

void World::stepCat(float dt) {
    Body& c = cat_;
    if (catInPot_ || c.held || !c.airborne()) return;
    const float hw = halfWidth(ObjectId::Cat);
    const float zBefore = c.z;
    c.vz = fall(c.vz, dt);
    c.z += c.vz * dt;

    const int n = std::clamp(static_cast<int>(std::ceil(length(c.vel) * dt / kSubStep)), 1, 32);
    for (int i = 0; i < n; ++i) {
        const Vec2 alongX{c.pos.x + c.vel.x * dt / n, c.pos.y};
        if (fits(alongX, hw, 0)) c.pos = alongX;
        else c.vel.x = 0;
        const Vec2 alongY{c.pos.x, c.pos.y + c.vel.y * dt / n};
        if (fits(alongY, hw, 0)) c.pos = alongY;
        else c.vel.y = 0;
    }

    // The cat's feet count as through the mouth at the height it is carried at, so that
    // a toss can reach it.
    const float rim = kHoldHeight * bodyScale_;
    if (potSolid() && c.vz <= 0 && zBefore >= rim - kEps && c.z < rim &&
        length(toUnit(c.pos, pot_.pos, halfWidth(ObjectId::Pot) * 0.85f, kPotHalfDepth * 1.5f * bodyScale_)) < 1) {
        const float impact = -c.vz;
        if (catSize_ > kBigThreshold) {
            events_.push_back({WorldEvent::BigCatBonked, impact});
            const float side = roomToSide(pot_.pos);
            c.z = height(ObjectId::Pot);
            c.vz = 500;
            c.vel = {side * 420 * bodyScale_, 40};
        } else {
            events_.push_back({WorldEvent::CatFellInPot, impact});
            c.pos = pot_.pos;
            c.z = rim * 0.9f;  // below the rim: reported once even if the brain lets it drop
            c.vz = 0;
            c.vel = {};
        }
        return;
    }

    if (c.z <= 0 && c.vz <= 0) {
        events_.push_back({WorldEvent::CatLanded, -c.vz});
        c.z = c.vz = 0;
        c.vel = {};
        if (potSolid()) c.pos = aroundPot(c.pos, hw * 0.6f, 10 * bodyScale_ * catSize_, hw, height(ObjectId::Cat));
        c.pos = clampToFloor(c.pos, hw, height(ObjectId::Cat));
    }
}

bool World::moveCat(Vec2 target, float speed, float dt) {
    Body& c = cat_;
    if (catInPot_ || c.held || c.airborne()) return false;
    const float hw = halfWidth(ObjectId::Cat), h = height(ObjectId::Cat);
    const float padX = hw * 0.6f, padY = 10 * bodyScale_ * catSize_;
    c.pos = clampToFloor(c.pos, hw, h);

    Vec2 goal = clampToFloor(target, hw, h);
    if (potSolid()) goal = clampToFloor(aroundPot(goal, padX, padY, hw, h), hw, h);

    const float distance = floorDistance(c.pos, goal);
    if ((c.vel.x == 0 && c.vel.y == 0) || floorDistance(goal, goal_) > 8) {
        best_ = distance;
        stillTime_ = lostTime_ = 0;
        side_ = 0;
    }
    goal_ = goal;
    if (distance <= 4) {
        c.vel = {};
        return true;
    }

    const float a = halfWidth(ObjectId::Pot) + padX, b = kPotHalfDepth * bodyScale_ + padY;
    const Vec2 u = toUnit(c.pos, pot_.pos, a, b);
    const float radius = length(u);
    Vec2 aim = goal;
    bool blockedByPot = false;
    if (potSolid() && radius < 0.98f) {  // the pot was put down on the cat: get out
        aim = aroundPot(c.pos, padX, padY, hw, h);
        blockedByPot = true;
    } else if (potSolid()) {
        const Vec2 g = toUnit(goal, pot_.pos, a, b);
        float turn = std::atan2(g.y, g.x) - std::atan2(u.y, u.x);
        turn = std::remainder(turn, 6.2831853f);
        if (segmentDistance({0, 0}, u, g) < 0.99f && std::abs(turn) > 0.15f) {
            blockedByPot = true;
            if (side_ == 0) side_ = turn >= 0 ? 1 : -1;
            const float ahead = std::acos(std::min(1.0f, 1 / std::max(radius, 1.0f))) + 0.3f;
            const float angle = std::atan2(u.y, u.x) + side_ * ahead;
            aim = fromUnit({1.15f * std::cos(angle), 1.15f * std::sin(angle)}, pot_.pos, a, b);
            if (!fits(aim, hw, h)) side_ = -side_;  // no room on this side
        } else {
            side_ = 0;
        }
    }

    Vec2 d{aim.x - c.pos.x, (aim.y - c.pos.y) / kDepth};
    const float len = length(d);
    if (len > 0) d = d * (1 / len);
    const float stepLength = blockedByPot ? speed * dt : std::min(speed * dt, len);
    const Vec2 want{d.x * stepLength, d.y * stepLength * kDepth};

    Vec2 next = c.pos + want;
    if (!fits(next, hw, h)) {
        // Slide along the edge, using the whole step on the axis that is left.
        const float sx = std::clamp(aim.x - c.pos.x, -speed * dt, speed * dt);
        const float sy = std::clamp(aim.y - c.pos.y, -speed * dt * kDepth, speed * dt * kDepth);
        const Vec2 alongX{c.pos.x + sx, c.pos.y}, alongY{c.pos.x, c.pos.y + sy};
        if (std::abs(sx) > kEps && fits(alongX, hw, h)) next = alongX;
        else if (std::abs(sy) > kEps && fits(alongY, hw, h)) next = alongY;
        else next = c.pos;
    }
    if (potSolid() && radius >= 0.98f) {
        const Vec2 v = toUnit(next, pot_.pos, a, b);
        const float q = length(v);
        if (q < 1 && q > 0) {
            const Vec2 out = fromUnit(v * (1 / q), pot_.pos, a, b);
            next = fits(out, hw, h) ? out : c.pos;
        }
    }

    const Vec2 moved = next - c.pos;
    c.pos = next;
    c.vel = length(moved) > kEps ? moved * (1 / dt) : Vec2{want.x / dt, want.y / dt};

    // Give up when stuck against something, or going back and forth for a long time.
    stillTime_ = floorDistance(next, next - moved) < speed * dt * 0.25f ? stillTime_ + dt : 0;
    const float now = floorDistance(c.pos, goal);
    if (now < best_ - 2) {
        best_ = now;
        lostTime_ = 0;
    } else {
        lostTime_ += dt;
    }
    if (stillTime_ > 1 || lostTime_ > 8) {
        c.vel = {};
        return true;
    }
    if (now <= 4) {
        c.vel = {};
        return true;
    }
    return false;
}

void World::launchCat(Vec2 vel, float vz) {
    cat_.vel = vel;
    cat_.vz = vz;
}

void World::kickBall(Vec2 vel, float vz) {
    ball_.vel = vel;
    ball_.vz = vz;
}

float World::ballRoom(Vec2 direction, float reach) const {
    const float r = halfWidth(ObjectId::Ball), h = height(ObjectId::Ball);
    const float a = halfWidth(ObjectId::Pot) + r, d = kPotHalfDepth * bodyScale_ + r * kDepth;
    const float step = 15 * bodyScale_;
    const Vec2 unit = direction * (1 / length(direction));
    float room = 0;
    while (room < reach) {
        const Vec2 p = ball_.pos + unit * (room + step);
        if (!fits(p, r, h) || (potSolid() && length(toUnit(p, pot_.pos, a, d)) < 1)) break;
        room += step;
    }
    return std::min(room, reach);
}

void World::hop(ObjectId id, float vz) {
    Body& b = body(id);
    if (!b.held) b.vz = vz;
}

// --- holding with the mouse ---

void World::hold(ObjectId id, Vec2 feet) {
    Body& b = body(id);
    b.held = true;
    b.vel = {};
    b.vz = 0;
    b.pos = clampToFloor({feet.x, feet.y + kHoldHeight * bodyScale_});
    b.z = std::max(0.0f, b.pos.y - feet.y);
}

void World::release(ObjectId id, Vec2 vel) {
    Body& b = body(id);
    b.held = false;
    const float cap = id == ObjectId::Cat ? kCatTossCap : id == ObjectId::Ball ? kBallThrowCap : 0;
    const float speed = length(vel);
    if (cap <= 0) vel = {};
    else if (speed > cap) vel = vel * (cap / speed);
    b.vel = vel;
    b.vz = kThrowLift * length(vel);
    settle(b, halfWidth(id), height(id));
    if (b.z <= 0 && b.vz <= 0) b.z = 0.1f;  // so that it still lands
}

std::vector<WorldEvent> World::takeEvents() {
    std::vector<WorldEvent> out;
    out.swap(events_);
    return out;
}

}  // namespace dc
