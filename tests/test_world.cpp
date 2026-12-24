#include <cmath>

#include "../src/core/world.h"
#include "check.h"

using namespace dc;
using namespace dc::tune;

namespace {

constexpr float kDt = kStep;

FloorInfo single(float w = 1920, float h = 1040) { return {{{0, 0, w, h}}, {}, {}}; }
FloorInfo twoMonitors() { return {{{0, 0, 1920, 1040}, {1920, 0, 3200, 700}}, {}, {}}; }
FloorInfo lShape() { return {{{0, 0, 1000, 1000}, {1000, 600, 2200, 1000}}, {}, {}}; }

struct Fixture {
    Rng rng{7};
    World w{rng};
    explicit Fixture(FloorInfo f = single()) {
        w.setFloor(std::move(f));
        w.pot().pos = {1500, 900};
        w.pot().visible = false;
        w.ball().visible = false;
        w.cat().pos = {300, 800};
        w.ball().pos = {600, 800};
    }
    std::vector<WorldEvent> run(float seconds) {
        std::vector<WorldEvent> all;
        for (int i = 0; i < static_cast<int>(seconds / kDt); ++i) {
            w.step(kDt);
            for (auto& e : w.takeEvents()) all.push_back(e);
        }
        return all;
    }
};

int count(const std::vector<WorldEvent>& v, WorldEvent::Type t) {
    int n = 0;
    for (auto& e : v) n += e.type == t;
    return n;
}

bool inPot(const World& w, Vec2 p, float grow = 0.98f) {
    const float a = kPotHalfWidth * w.bodyScale(), b = kPotHalfDepth * w.bodyScale();
    const float x = (p.x - w.pot().pos.x) / a, y = (p.y - w.pot().pos.y) / b;
    return x * x + y * y < grow * grow;
}

}  // namespace

TEST(floor_union_and_clamp) {
    Fixture f(twoMonitors());
    World& w = f.w;
    CHECK(w.onFloor({10, 10}));
    CHECK(w.onFloor({2500, 700}));
    CHECK(!w.onFloor({2500, 900}));
    // Across the seam the body is not pushed away from the shared edge.
    Vec2 p = w.clampToFloor({1920, 500}, 48, 80);
    CHECK(p.x == 1920 && p.y == 500);
    p = w.clampToFloor({1900, 900}, 48, 80);  // sticks out below the second monitor
    CHECK(p.x == 1900 || p.x == 1872);
    p = w.clampToFloor({1960, 900}, 48, 80);
    CHECK(w.onFloor({p.x - 48, p.y}) && w.onFloor({p.x + 48, p.y}) && w.onFloor({p.x, p.y - 80}));
    p = w.clampToFloor({-100, -100}, 48, 80);
    CHECK(p.x == 48 && p.y == 80);
}

TEST(floor_tiny) {
    Fixture f({{{0, 0, 60, 30}}, {}, {}});
    Vec2 p = f.w.clampToFloor({500, 500}, 48, 80);
    CHECK(f.w.onFloor(p));
    f.w.cat().z = 200;
    f.w.ball().visible = true;
    f.w.pot().visible = true;
    f.w.kickBall({2000, 2000}, 500);
    f.run(3);
    CHECK(f.w.onFloor(f.w.cat().pos));
    CHECK(f.w.onFloor(f.w.ball().pos));
    CHECK(f.w.onFloor(f.w.pot().pos));
    f.w.moveCat({1000, 1000}, 260, kDt);
    CHECK(f.w.onFloor(f.w.cat().pos));
    f.w.pickRestSpot({0, 0});
}

TEST(set_floor_rescues_and_leaves_alone) {
    Fixture f;
    f.w.cat().pos = {1900, 1000};
    f.w.ball().pos = {100, 100};
    f.w.setFloor(single(800, 600));
    CHECK(f.w.cat().pos.x == 800 - 48 && f.w.cat().pos.y == 600);
    CHECK(f.w.ball().pos.x == 100 && f.w.ball().pos.y == 100);
    f.w.cat().pos = {5, 100};
    f.w.setFloor(single(800, 600));
    CHECK(f.w.cat().pos.x == 5);
}

TEST(ball_bounces_rolls_stops) {
    Fixture f;
    f.w.ball().visible = true;
    f.w.ball().z = 200;
    f.w.kickBall({300, 0}, 0);
    auto ev = f.run(6);
    CHECK(count(ev, WorldEvent::BallBounced) >= 2);
    CHECK(f.w.ball().z == 0 && f.w.ball().vz == 0);
    CHECK(f.w.ball().vel.x == 0 && f.w.ball().vel.y == 0);
}

TEST(ball_never_tunnels) {
    Fixture f(twoMonitors());
    World& w = f.w;
    w.ball().visible = true;
    w.pot().visible = true;
    Rng r{3};
    int outside = 0, inside = 0;
    for (int shot = 0; shot < 300; ++shot) {
        w.pot().pos = shot % 3 == 0 ? Vec2{60, 1040} : Vec2{1500, 600};
        w.ball().pos = {r.range(100, 1300), r.range(100, 1000)};
        w.ball().z = 0;
        const float angle = r.range(0, 6.283f);
        const Vec2 toPot = w.pot().pos - w.ball().pos;
        const Vec2 dir = shot % 2 ? toPot * (1 / length(toPot)) : Vec2{std::cos(angle), std::sin(angle)};
        w.kickBall(dir * 2500, shot % 4 < 2 ? 0 : r.range(0, 875));
        for (int i = 0; i < 180; ++i) {
            w.step(kDt);
            w.takeEvents();
            const Body& b = w.ball();
            outside += !w.onFloor(b.pos);
            inside += b.z < kPotMouthHeight - 1 && inPot(w, b.pos);
        }
    }
    CHECK(outside == 0);
    CHECK(inside == 0);
}

TEST(ball_falls_into_pot_and_is_spat_out) {
    Fixture f;
    World& w = f.w;
    w.ball().visible = w.pot().visible = true;
    for (int i = 0; i < 20; ++i) {
        w.pot().pos = i % 2 ? Vec2{1900, 900} : Vec2{700, 900};
        w.ball().pos = w.pot().pos;
        w.ball().z = 300;
        w.ball().vel = {};
        w.ball().vz = 0;
        auto ev = f.run(4);
        CHECK(count(ev, WorldEvent::BallFellInPot) == 1);
        CHECK(!inPot(w, w.ball().pos));
    }
}

TEST(ball_hidden_behind_pot_is_nudged) {
    for (float x : {700.f, 1900.f, 20.f}) {
        Fixture f;
        World& w = f.w;
        w.ball().visible = w.pot().visible = true;
        w.pot().pos = {x == 20 ? 60.f : x == 1900 ? 1860.f : x, 900};
        w.ball().pos = {w.pot().pos.x + 5, 860};
        f.run(4);
        CHECK(std::abs(w.ball().pos.x - w.pot().pos.x) >= kPotHalfWidth);
        CHECK(w.ball().vel.x == 0);
    }
}

TEST(ball_hits_cat_once) {
    Fixture f;
    World& w = f.w;
    w.ball().visible = true;
    w.cat().pos = {800, 800};
    w.ball().pos = {600, 800};
    w.kickBall({600, 0}, 0);
    CHECK(count(f.run(1), WorldEvent::BallHitCat) == 1);
    w.setCatInPot(true);
    w.ball().pos = {600, 800};
    w.kickBall({600, 0}, 0);
    CHECK(count(f.run(1), WorldEvent::BallHitCat) == 0);
}

TEST(cat_falls_and_lands) {
    Fixture f;
    f.w.cat().z = 500;
    auto ev = f.run(2);
    CHECK(count(ev, WorldEvent::CatLanded) == 1);
    CHECK(ev[0].speed > 1000 && ev[0].speed <= kMaxFall + 1);
    CHECK(f.w.cat().z == 0 && f.w.cat().pos.y == 800);
}

TEST(hold_and_release) {
    Fixture f;
    World& w = f.w;
    w.hold(ObjectId::Cat, {500, 300});
    CHECK(w.cat().held && w.cat().z == 60 && w.cat().screen().y == 300);
    w.hold(ObjectId::Cat, {500, 1020});
    CHECK(w.cat().z == 20 && w.cat().screen().y == 1020);
    w.hold(ObjectId::Cat, {500, 1100});
    CHECK(w.cat().z == 0);
    w.release(ObjectId::Cat, {});
    CHECK(count(f.run(0.5f), WorldEvent::CatLanded) == 1);
    w.hold(ObjectId::Cat, {500, 300});
    w.release(ObjectId::Cat, {3000, 0});
    CHECK(std::abs(w.cat().vel.x - kCatTossCap) < 1);
    CHECK(std::abs(w.cat().vz - kCatTossCap * kThrowLift) < 1);
    w.hold(ObjectId::Ball, {500, 300});
    w.release(ObjectId::Ball, {0, -9000});
    CHECK(std::abs(w.ball().vel.y + kBallThrowCap) < 1);
    w.hold(ObjectId::Pot, {500, 300});
    w.pot().visible = true;
    w.release(ObjectId::Pot, {900, 0});
    CHECK(w.pot().vel.x == 0 && w.pot().vz == 0);
    CHECK(count(f.run(1), WorldEvent::PotLanded) == 1);
}

TEST(cat_into_pot) {
    for (float scale : {0.5f, 1.f, 1.5f}) {
        Fixture f;
        World& w = f.w;
        w.setBodyScale(scale);
        w.pot().visible = true;
        const Vec2 mouth = w.potMouth();
        CHECK(mouth.y == 900 - kPotMouthHeight * scale);
        w.hold(ObjectId::Cat, mouth + Vec2{20 * scale, 10});
        CHECK(w.catOverPot());
        w.hold(ObjectId::Cat, mouth + Vec2{80 * scale, 0});
        CHECK(!w.catOverPot());
        w.hold(ObjectId::Cat, mouth + Vec2{0, kCatGrabAboveFeet * scale});  // the cursor at the mouth
        CHECK(w.catOverPot());
        w.cat().held = false;
        w.cat().pos = w.pot().pos;
        w.cat().z = 300;
        w.cat().vz = 0;
        CHECK(count(f.run(1), WorldEvent::CatFellInPot) >= 1);
    }
}

TEST(big_cat_bonks) {
    Fixture f;
    World& w = f.w;
    w.pot().visible = true;
    w.setCatSize(2);
    w.cat().pos = w.pot().pos;
    w.cat().z = 300;
    CHECK(!w.catOverPot());
    auto ev = f.run(3);
    CHECK(count(ev, WorldEvent::BigCatBonked) == 1);
    CHECK(count(ev, WorldEvent::CatFellInPot) == 0);
    CHECK(count(ev, WorldEvent::CatLanded) == 1);
    CHECK(!inPot(w, w.cat().pos));
}

TEST(walk_around_pot_from_all_sides) {
    for (float size : {1.f, 2.f})
        for (Vec2 pot : {Vec2{900, 600}, Vec2{60, 1040}, Vec2{900, 90}})
            for (int i = 0; i < 16; ++i) {
                Fixture f;
                World& w = f.w;
                w.pot().visible = true;
                w.pot().pos = pot;
                w.setCatSize(size);
                const float angle = i * 6.283185f / 16;
                const Vec2 off{250 * std::cos(angle), 150 * std::sin(angle)};
                const float hw = 48 * size, h = 80 * size;
                w.cat().pos = w.clampToFloor(pot + off, hw, h);
                const Vec2 target = w.clampToFloor(pot - off, hw, h);
                bool done = false;
                int crossed = 0, t = 0;
                bool was = inPot(w, w.cat().pos);
                for (; t < 900 && !done; ++t) {
                    done = w.moveCat(target, 260, kDt);
                    // Some starts are inside the footprint: count only entering it.
                    const bool in = inPot(w, w.cat().pos);
                    crossed += in && !was;
                    was = in;
                    CHECK(w.onFloor(w.cat().pos));
                }
                CHECK(done);
                CHECK(crossed == 0);
                const bool clear = !inPot(w, target, 2.2f);
                if (clear) CHECK(floorDistance(w.cat().pos, target) <= 5);
                if (clear && floorDistance(w.cat().pos, target) > 5)
                    std::printf("    size %.0f pot %.0f,%.0f dir %d at %.0f,%.0f want %.0f,%.0f\n", size, pot.x, pot.y, i,
                                w.cat().pos.x, w.cat().pos.y, target.x, target.y);
            }
}

TEST(walk_target_inside_pot) {
    Fixture f;
    World& w = f.w;
    w.pot().visible = true;
    bool done = false;
    for (int t = 0; t < 2000 && !done; ++t) done = w.moveCat(w.pot().pos, 260, kDt);
    CHECK(done);
    CHECK(!inPot(w, w.cat().pos));
    CHECK(floorDistance(w.cat().pos, w.pot().pos) < 150);
}

TEST(walk_speed_is_floor_speed) {
    Fixture f;
    for (int i = 0; i < 60; ++i) f.w.moveCat({300, 200}, 60, kDt);
    CHECK(std::abs((800 - f.w.cat().pos.y) - 60 * kDepth) < 1);
    CHECK(std::abs(f.w.cat().vel.y + 60 * kDepth) < 1);
}

TEST(walk_l_shape) {
    Fixture f(lShape());
    World& w = f.w;
    const Vec2 ends[] = {{300, 150}, {2100, 900}, {300, 150}, {1900, 700}, {60, 90}};
    w.cat().pos = ends[4];
    for (Vec2 goal : ends) {
        bool done = false;
        for (int t = 0; t < 1500 && !done; ++t) {
            done = w.moveCat(goal, 260, kDt);
            CHECK(w.onFloor(w.cat().pos));
        }
        CHECK(done);
        CHECK(floorDistance(w.cat().pos, goal) <= 5);
    }
}

TEST(walk_unreachable_gives_up) {
    Fixture f({{{0, 0, 500, 500}, {900, 0, 1400, 500}}, {}, {}});  // a gap between them
    World& w = f.w;
    w.cat().pos = {200, 300};
    bool done = false;
    int t = 0;
    for (; t < 1000 && !done; ++t) done = w.moveCat({1200, 300}, 260, kDt);
    CHECK(done);
    CHECK(t < 200);
    CHECK(w.cat().pos.x <= 452);
}

TEST(coverage) {
    Fixture f;
    World& w = f.w;
    FloorInfo info = single();
    info.covered = {{0, 0, 1920, 700}, {0, 0, 1920, 700}};  // twice over: counted once
    w.setFloor(info);
    CHECK(w.pointCovered({10, 10}));
    CHECK(!w.pointCovered({10, 800}));
    CHECK(w.catCovered({500, 500}));
    CHECK(!w.catCovered({500, 760}));  // a quarter hidden
    for (int i = 0; i < 100; ++i) {
        auto r = w.pickRestSpot({500, 300});
        auto t = w.pickWalkTarget({500, 800});
        CHECK(r && !w.catCovered(*r));
        CHECK(t && !w.catCovered(*t));
    }
    auto v = w.nearestVisible({500, 300});
    CHECK(v && !w.catCovered(*v) && std::abs(v->x - 500) < 80 && v->y < 780);
    info.covered = {{0, 0, 1920, 1040}};
    w.setFloor(info);
    CHECK(!w.pickRestSpot({500, 300}));
    CHECK(!w.pickWalkTarget({500, 300}));
    CHECK(!w.nearestVisible({500, 300}));
    // Only a small patch beside a window is left.
    info.covered = {{0, 0, 1920, 900}, {0, 900, 1500, 1040}, {1640, 900, 1920, 1040}};
    w.setFloor(info);
    auto r = w.pickRestSpot({100, 100});
    CHECK(r && !w.catCovered(*r));
}

TEST(rest_spot_manners) {
    Fixture f;
    World& w = f.w;
    FloorInfo info = single();
    info.icons = {{0, 0, 400, 1040}};
    w.setFloor(info);
    w.pot().visible = true;
    w.pot().pos = {800, 1000};
    for (int i = 0; i < 100; ++i) {
        auto r = w.pickRestSpot({200, 950});
        CHECK(r && r->x - 48 >= 400 - 1);
        CHECK(r && r->y >= 1040 - kRestStrip);
        r = w.pickRestSpot({800, 970});
        CHECK(r && !inPot(w, *r) && !(r->y < 1000 && r->y > 940 && std::abs(r->x - 800) < 60));
    }
    info.icons = {{0, 0, 1920, 1040}};
    w.setFloor(info);
    CHECK(w.pickRestSpot({200, 950}).has_value());
}

TEST_MAIN()
