#include <cmath>
#include <optional>

#include "../src/core/sim.h"
#include "check.h"

using namespace dc;
using namespace dc::tune;

namespace {

constexpr Vec2 kAway{100, 100};  // a cursor that disturbs nothing

FloorInfo desk() { return {{{0, 0, 1920, 1040}}, {}, {}}; }

struct Game {
    Sim sim{11};
    Vec2 cursor = kAway;
    double now = 0;

    explicit Game(bool toys = false, FloorInfo f = desk()) {
        sim.setFloor(std::move(f));
        sim.setVisible(ObjectId::Ball, toys);
        sim.setVisible(ObjectId::Pot, toys);
        run(2);
    }
    void frame(double dt = kStep) {
        now += dt;
        FrameInput in;
        in.cursor = cursor;
        sim.update(dt, in);
    }
    void run(double seconds) {
        for (int i = 0; i < static_cast<int>(seconds / kStep + 0.5); ++i) frame();
    }
    void down(ObjectId id, Vec2 p) {
        cursor = p;
        sim.pointerDown(id, p, now);
    }
    // Moves to `p` at a steady speed, then leaves the button down.
    void drag(Vec2 p, double seconds) {
        const Vec2 from = cursor;
        const int n = std::max(1, static_cast<int>(seconds / kStep + 0.5));
        for (int i = 1; i <= n; ++i) {
            cursor = from + (p - from) * (static_cast<float>(i) / n);
            now += kStep;
            sim.pointerMove(cursor, now);
            FrameInput in;
            in.cursor = cursor;
            sim.update(kStep, in);
        }
    }
    void up() { sim.pointerUp(cursor, now); }
    Body& cat() { return sim.world().cat(); }
    CatState state() { return sim.brain().state(); }
    std::optional<DrawItem> item(Slot s) {
        for (const DrawItem& d : sim.draw())
            if (d.slot == s) return d;
        return {};
    }
    Vec2 catCentre() { return cat().screen() + Vec2{0, -40}; }
};

bool finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }

// Zigzag over the cat without a button.
void stroke(Game& g, int turns) {
    const Vec2 c = g.catCentre();
    float x = -30, dir = 1;
    int made = 0;
    while (made < turns) {
        x += dir * 10;
        if (x >= 30 || x <= -30) dir = -dir, ++made;
        g.cursor = c + Vec2{x, 0};
        g.sim.pointerHover(ObjectId::Cat, g.cursor, g.now);
        g.frame();
    }
}

}  // namespace

TEST(first_floor_places_and_cat_drops_in) {
    Sim sim(1);
    CHECK(sim.draw().empty());
    sim.setFloor(desk());
    CHECK(sim.world().ball().pos.x > 1400 && sim.world().pot().pos.x > 1600);
    CHECK(sim.world().cat().screen().y < 5);
    FrameInput in;
    for (int i = 0; i < 120; ++i) sim.update(kStep, in);
    CHECK(sim.world().cat().z == 0);
    CHECK(sim.world().cat().pos.y > 900);
}

TEST(place_object_restores_without_falling) {
    Game g;
    g.sim.placeObject(ObjectId::Cat, {400, 500});
    g.sim.placeObject(ObjectId::Pot, {-50, 5000});
    CHECK(g.cat().pos.x == 400 && g.cat().pos.y == 500 && g.cat().z < 1);
    CHECK(g.sim.world().pot().pos.x == kPotHalfWidth && g.sim.world().pot().pos.y == 1040);
    g.run(0.2);
    CHECK(g.cat().z == 0);
}

TEST(drag_follows_cursor_and_drops) {
    Game g;
    g.sim.placeObject(ObjectId::Cat, {600, 800});
    g.run(0.2);
    g.down(ObjectId::Cat, g.catCentre());
    g.sim.pointerMove({900, 400}, g.now);
    CHECK(g.sim.dragging());
    auto d = g.item(Slot::Cat);  // at once
    CHECK(d && std::abs(d->at.x - 900) < 0.5f && std::abs(d->at.y - (400 + kCatGrabAboveFeet)) < 0.5f);
    CHECK(g.state() == CatState::Held);
    CHECK(g.sim.wantedRate() == 60);
    g.cursor = {1000, 450};  // no move event, only the frame's cursor
    g.frame();
    d = g.item(Slot::Cat);
    CHECK(d && std::abs(d->at.x - 1000) < 0.5f);
    g.run(0.3);
    g.sim.pointerMove(g.cursor, g.now);
    g.run(0.3);
    g.up();
    CHECK(!g.sim.dragging());
    CHECK(g.cat().vel.x == 0 && g.cat().vel.y == 0);
    g.run(1);
    CHECK(g.cat().z == 0);
    CHECK(std::abs(g.cat().pos.x - 1000) < 1);
    CHECK(std::abs(g.cat().pos.y - (450 + kCatGrabAboveFeet + kHoldHeight)) < 1);
}

TEST(throw_velocity) {
    Game g(true);
    g.sim.placeObject(ObjectId::Ball, {300, 700});
    g.sim.placeObject(ObjectId::Cat, {1700, 300});
    const Vec2 p = g.sim.world().ball().screen();
    g.down(ObjectId::Ball, p);
    g.drag(p + Vec2{300, 0}, 0.3);
    CHECK(std::abs(g.sim.world().ball().pos.x - 600) < 1);  // grabbed where it was
    g.up();
    CHECK(std::abs(g.sim.world().ball().vel.x - 1000) < 60);
    CHECK(std::abs(g.sim.world().ball().vz - 350) < 25);
    g.run(4);

    const Vec2 q = g.sim.world().ball().screen();
    g.down(ObjectId::Ball, q);
    g.drag(q + Vec2{-200, 0}, 0.2);
    g.run(0.2);  // the mouse rests
    g.up();
    CHECK(g.sim.world().ball().vel.x == 0 && g.sim.world().ball().vel.y == 0);
    g.run(2);

    const Vec2 r = g.sim.world().ball().screen();
    g.down(ObjectId::Ball, r);
    g.drag(r + Vec2{300, 0}, 0.1);
    g.sim.pointerCancel();
    CHECK(!g.sim.dragging());
    CHECK(g.sim.world().ball().vel.x == 0);
}

TEST(poke_and_drag_threshold) {
    Game g;
    g.sim.placeObject(ObjectId::Cat, {600, 800});
    g.run(0.3);
    g.down(ObjectId::Cat, g.catCentre());
    g.sim.pointerMove(g.cursor + Vec2{3, 0}, g.now);
    CHECK(!g.sim.dragging());
    g.up();
    CHECK(g.state() == CatState::Poked);
    CHECK(g.cat().pos.x == 600 && g.cat().z == 0);
    bool meow = false;
    for (const SoundEvent& e : g.sim.takeSounds()) meow |= e.id == SoundId::Meow;
    CHECK(meow);

    g.run(2);
    g.down(ObjectId::Cat, g.catCentre());
    g.sim.pointerMove(g.cursor + Vec2{6, 0}, g.now);
    CHECK(g.sim.dragging());
    g.up();
    CHECK(g.state() == CatState::Falling);
}

TEST(petting) {
    Game g;
    g.sim.placeObject(ObjectId::Cat, {600, 800});
    g.run(0.3);
    // Jitter is not a stroke.
    const Vec2 c = g.catCentre();
    for (int i = 0; i < 60; ++i) {
        g.sim.pointerHover(ObjectId::Cat, c + Vec2{i % 2 ? 2.0f : -2.0f, 0}, g.now);
        g.frame();
    }
    CHECK(g.state() != CatState::Petted);
    g.run(1);
    stroke(g, 6);
    CHECK(g.state() == CatState::Petted);
    CHECK(g.sim.wantedRate() == 30);
    bool purr = false;
    for (const SoundEvent& e : g.sim.takeSounds()) purr |= e.id == SoundId::Purr && !e.stop;
    CHECK(purr);
    g.run(1.2);
    CHECK(g.state() != CatState::Petted);
    bool stopped = false;
    for (const SoundEvent& e : g.sim.takeSounds()) stopped |= e.id == SoundId::Purr && e.stop;
    CHECK(stopped);
}

TEST(hidden_cat_is_silent) {
    Game g;
    g.sim.placeObject(ObjectId::Cat, {600, 800});
    g.run(0.3);
    stroke(g, 6);
    CHECK(!g.sim.takeSounds().empty());
    FloorInfo f = desk();
    f.covered = {{0, 0, 1920, 1040}};
    g.sim.setFloor(f);
    bool stopped = false;
    for (const SoundEvent& e : g.sim.takeSounds()) stopped |= e.id == SoundId::Purr && e.stop;
    CHECK(stopped);
    g.run(1.5);
    g.sim.takeSounds();
    g.down(ObjectId::Cat, g.catCentre());
    g.up();
    CHECK(g.sim.takeSounds().empty());
}

TEST(draw_order_and_items) {
    Game g(true);
    g.sim.placeObject(ObjectId::Cat, {600, 700});
    g.sim.placeObject(ObjectId::Ball, {900, 500});
    g.sim.placeObject(ObjectId::Pot, {1400, 900});
    g.run(0.1);
    auto items = g.sim.draw();
    CHECK(items.size() >= 6);
    const Slot expected[] = {Slot::ShadowPot, Slot::ShadowBall, Slot::ShadowCat, Slot::Ball, Slot::Cat, Slot::Pot};
    for (size_t i = 0; i < 6 && i < items.size(); ++i) CHECK(items[i].slot == expected[i]);
    CHECK(items[0].clickTarget == ObjectId::None && items[0].anim == AnimId::None);
    CHECK(items[3].clickTarget == ObjectId::Ball && items[4].clickTarget == ObjectId::Cat);
    CHECK(items[5].clickTarget == ObjectId::Pot && items[4].scale == 1);
    CHECK(std::abs(items[2].shadowWidth - kCatWidth * 0.8f) < 1 && std::abs(items[2].alpha - 0.35f) < 0.01f);
    // Held high up: smaller, fainter shadow.
    g.down(ObjectId::Ball, g.sim.world().ball().screen());
    g.drag({900, -400}, 0.1);
    auto s = g.item(Slot::ShadowBall);
    CHECK(s && s->alpha < 0.35f && s->alpha >= 0.12f - 0.001f && s->shadowWidth < 2 * kBallRadius * 0.8f);
}

TEST(visibility) {
    Game g(true);
    CHECK(g.sim.visible(ObjectId::Ball));
    g.down(ObjectId::Ball, g.sim.world().ball().screen());
    g.drag(g.cursor + Vec2{-100, -100}, 0.1);
    CHECK(g.sim.dragging());
    g.sim.setVisible(ObjectId::Ball, false);
    CHECK(!g.sim.dragging() && !g.sim.world().ball().held);
    CHECK(!g.item(Slot::Ball) && !g.item(Slot::ShadowBall));
    g.sim.setVisible(ObjectId::Pot, false);
    CHECK(!g.item(Slot::Pot) && !g.item(Slot::ShadowPot));
    g.down(ObjectId::Pot, g.sim.world().pot().screen());
    g.drag(g.cursor + Vec2{-100, 0}, 0.1);
    CHECK(!g.sim.dragging());
    g.sim.setVisible(ObjectId::Ball, true);
    CHECK(g.item(Slot::Ball).has_value());
}

TEST(laser) {
    Game g;
    g.cursor = {500, 500};
    g.sim.setLaser(true);
    g.frame();
    auto d = g.item(Slot::Laser);
    CHECK(d && d->at.x == 500 && d->clickTarget == ObjectId::None);
    CHECK(g.sim.wantedRate() == 60);
    FloorInfo f = desk();
    f.covered = {{400, 400, 600, 600}};
    g.sim.setFloor(f);
    CHECK(!g.item(Slot::Laser));
    g.run(kLaserAutoOff - 5);
    CHECK(g.sim.laser());
    g.cursor = {700, 700};
    g.run(10);
    CHECK(g.sim.laser());
    g.run(kLaserAutoOff);
    CHECK(!g.sim.laser());
}

TEST(rates) {
    Game g;
    g.sim.brain().setDrives(100, 0);
    g.run(1);
    for (int i = 0; i < 3000; ++i) {
        g.frame();
        const float r = g.sim.wantedRate();
        if (g.state() == CatState::Sit) CHECK(r == 10);
        if (g.state() == CatState::Sleep) CHECK(r == 2);
        if (g.state() == CatState::Walk) CHECK(r == 30);
    }
}

TEST(pot_makes_a_big_cat_for_a_while) {
    for (float scale : {0.5f, 1.0f, 1.5f}) {
        Game g(true);
        g.sim.setBodyScale(scale);
        g.sim.setVisible(ObjectId::Ball, false);
        g.sim.setBigSeconds(3);
        g.sim.placeObject(ObjectId::Pot, {900, 800});
        g.sim.placeObject(ObjectId::Cat, {300, 800});
        g.run(0.3);
        g.down(ObjectId::Cat, g.catCentre());
        // The cursor goes to the mouth of the pot.
        g.drag(g.sim.world().potMouth(), 0.3);
        g.run(0.1);
        g.up();
        CHECK(g.state() == CatState::InPot);
        CHECK(!g.item(Slot::Cat) && !g.item(Slot::ShadowCat));
        g.down(ObjectId::Cat, g.sim.world().pot().screen());
        g.drag(g.cursor + Vec2{100, 0}, 0.1);
        CHECK(!g.sim.dragging());
        double t = 0;
        for (; t < 5 && g.state() == CatState::InPot; t += kStep) g.frame();
        CHECK(t > 0.8 && t < 2);
        g.run(1.2);
        CHECK(g.sim.brain().big() && g.sim.brain().size() == kBigFactor);
        auto d = g.item(Slot::Cat);
        CHECK(d && d->scale == kBigFactor);
        CHECK(g.cat().z == 0);
        g.run(4);
        CHECK(!g.sim.brain().big() && g.sim.brain().size() == 1);
    }
}

TEST(tossed_cat_can_land_in_pot) {
    Game g(true);
    g.sim.setVisible(ObjectId::Ball, false);
    g.sim.placeObject(ObjectId::Pot, {900, 800});
    g.run(0.1);
    // Feet level with the mouth, released moving right from where the arc ends in it.
    g.down(ObjectId::Cat, g.catCentre());
    const Vec2 grip = g.sim.world().potMouth() + Vec2{0, -kCatGrabAboveFeet};
    g.drag(grip + Vec2{-380, 0}, 0.2);
    g.run(0.2);
    g.sim.pointerMove(g.cursor, g.now);
    g.drag(grip + Vec2{-210, 0}, 0.2);
    g.up();
    bool in = false;
    for (int i = 0; i < 90; ++i) g.frame(), in |= g.state() == CatState::InPot;
    CHECK(in);
}

TEST(soak) {
    constexpr double kHours = 48;
    constexpr float kBig = 8;
    Sim sim(2024);
    Rng r(99);
    const FloorInfo floors[] = {
        desk(),
        {{{0, 0, 1920, 1040}, {1920, 0, 3200, 700}}, {}, {{0, 0, 300, 900}}},
        {{{0, 0, 1000, 1000}, {1000, 600, 2200, 1000}}, {}, {}},
        {{{0, 0, 800, 560}}, {}, {}},
    };
    FloorInfo floor = floors[0];
    sim.setBigSeconds(kBig);
    sim.setFloor(floor);
    double now = 0, nextEvent = 5, dragEnd = 0, userBack = 0, coveredUntil = 0, stateTime = 0, bigTime = 0;
    Vec2 cursor{500, 500}, dragTo;
    float dragSpeed = 0;
    ObjectId drag = ObjectId::None;
    double stroking = 0;
    CatState last = CatState::Count;
    int bad = 0, pots = 0, visited[static_cast<int>(CatState::Count)] = {};

    auto point = [&] {
        const Rect& a = floor.areas[r.index(static_cast<int>(floor.areas.size()))];
        return Vec2{r.range(a.l - 50, a.r + 50), r.range(a.t - 50, a.b + 50)};
    };
    auto fail = [&](const char* what) {
        if (bad++ < 10) {
            const Body& c = sim.world().cat();
            std::printf("    %s at %.1f s, state %s, cat %.1f,%.1f,%.1f big %d size %.1f\n", what, now,
                        stateName(sim.brain().state()), c.pos.x, c.pos.y, c.z, sim.brain().big(), sim.brain().size());
        }
    };

    const long long steps = static_cast<long long>(kHours * 3600 / kStep);
    for (long long i = 0; i < steps; ++i) {
        now += kStep;
        World& w = sim.world();
        if (coveredUntil > 0 && now > coveredUntil) {
            coveredUntil = 0;
            floor.covered.clear();
            sim.setFloor(floor);
        }
        if (drag != ObjectId::None) {
            const Vec2 d = dragTo - cursor;
            const float len = length(d), step = dragSpeed * kStep;
            cursor = len > step ? cursor + d * (step / len) : dragTo;
            sim.pointerMove(cursor, now);
            if (now >= dragEnd || (len <= step && r.chance(0.1f))) {
                if (r.chance(0.05f)) sim.pointerCancel();
                else sim.pointerUp(cursor, now);
                drag = ObjectId::None;
            }
        } else if (now < stroking) {
            const Vec2 c = w.cat().screen();
            cursor = {c.x + 30 * std::sin(static_cast<float>(now) * 14), c.y - 40};
            sim.pointerHover(ObjectId::Cat, cursor, now);
        } else if (now >= nextEvent) {
            nextEvent = now + (r.chance(0.3f) ? r.range(200, 900) : r.range(1, 30));
            switch (r.index(12)) {
                case 0:
                case 1:
                case 2: {
                    const ObjectId id = r.chance(0.5f) ? ObjectId::Cat : r.chance(0.6f) ? ObjectId::Ball : ObjectId::Pot;
                    const Vec2 p = w.body(id).screen();
                    sim.pointerDown(id, p, now);
                    if (r.chance(0.2f)) {  // only a click
                        sim.pointerUp(p, now);
                        break;
                    }
                    cursor = p;
                    drag = id;
                    dragTo = point();
                    if (id == ObjectId::Cat && r.chance(0.4f)) dragTo = w.potMouth(), ++pots;
                    dragSpeed = r.range(100, 4000);
                    dragEnd = now + r.range(0.05f, 4);
                    break;
                }
                case 3: sim.setLaser(!sim.laser()); break;
                case 4: cursor = point(); break;
                case 5: sim.setBodyScale(0.5f * (1 + r.index(3))); break;
                case 6: {
                    const ObjectId id = r.chance(0.5f) ? ObjectId::Ball : ObjectId::Pot;
                    sim.setVisible(id, !sim.visible(id) || r.chance(0.5f));
                    break;
                }
                case 7:
                    floor = floors[r.index(4)];
                    coveredUntil = 0;
                    sim.setFloor(floor);
                    break;
                case 8: {
                    floor.covered.clear();
                    for (int k = r.index(4); k > 0; --k) {
                        const Vec2 a = point(), b = point();
                        floor.covered.push_back(
                            {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)});
                    }
                    if (r.chance(0.2f)) floor.covered = {{-100, -100, 4000, 2000}};
                    coveredUntil = now + r.range(5, 120);
                    sim.setFloor(floor);
                    break;
                }
                case 9: sim.callCat(point()); break;
                case 10: stroking = now + r.range(0.5f, 8); break;
                default: userBack = now + r.range(30, 600); break;
            }
        }
        if (r.chance(0.0005f)) cursor = point();

        FrameInput in;
        in.cursor = cursor;
        in.userIdle = now < userBack ? 1000.0f : 0.0f;
        in.hour = static_cast<int>(now / 3600) * 5 % 24;
        sim.update(kStep, in);

        for (const Body* b : {&w.cat(), &w.ball(), &w.pot()}) {
            if (!finite(b->pos) || !finite(b->vel) || !std::isfinite(b->z) || b->z < 0) fail("bad number");
            else if (!w.onFloor(b->pos) && !(b == &w.cat() && sim.brain().catHidden())) fail("off the floor");
        }
        const CatState s = sim.brain().state();
        ++visited[static_cast<int>(s)];
        stateTime = s == last ? stateTime + kStep : 0;
        last = s;
        const bool allCovered = coveredUntil > 0;
        if (stateTime > (s == CatState::Sleep ? 1800 : 180) && !(s == CatState::Sit && allCovered)) {
            fail("stuck in a state");
            stateTime = 0;
        }
        if (!sim.brain().big()) bigTime = 0;
        else if (!w.cat().held) bigTime += kStep;
        if (bigTime > kBig + 6) {
            fail("big too long");
            bigTime = 0;
        }
        if (i % 7 == 0) {
            unsigned used = 0;
            for (const DrawItem& d : sim.draw()) {
                const unsigned bit = 1u << static_cast<int>(d.slot);
                if ((used & bit) || !finite(d.at)) fail("bad draw item");
                used |= bit;
            }
            sim.takeSounds();
        }
    }
    CHECK(bad == 0);
    std::printf("    %.0f h, %d pot drops, states visited:", kHours, pots);
    for (int s = 0; s < static_cast<int>(CatState::Count); ++s)
        if (!visited[s]) std::printf(" (never %s)", stateName(static_cast<CatState>(s)));
    std::printf("\n");
}

TEST_MAIN()
