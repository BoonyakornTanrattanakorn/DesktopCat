#include <functional>
#include <map>
#include <set>
#include <string>
#include "../src/core/brain.h"
#include "check.h"

using namespace dc;
using namespace dc::tune;
using S = CatState;

namespace {

const Rect kScreen{0, 0, 1920, 1040};

// Drives World and Brain the way Sim does.
struct Game {
    Rng rng;
    World world;
    Brain brain;
    BrainInput in;
    float t = 0;
    std::vector<SoundEvent> sounds;
    std::vector<S> history;

    explicit Game(uint64_t seed = 1) : rng(seed), world(rng), brain(world, rng) {
        world.setFloor({{kScreen}, {}, {}});
        world.cat().pos = {900, 700};
        world.ball().pos = {1700, 950};
        world.ball().visible = false;
        world.pot().pos = {200, 500};
        world.pot().visible = false;
        in.cursor = {1900, 20};
        run(1);  // lands
    }
    void step() {
        world.step(kStep);
        for (const WorldEvent& e : world.takeEvents()) brain.onWorldEvent(e);
        brain.step(kStep, in);
        t += kStep;
        drain();
        if (history.empty() || history.back() != brain.state()) history.push_back(brain.state());
    }
    void drain() {
        for (const SoundEvent& s : brain.takeSounds()) sounds.push_back(s);
    }
    void run(float s) {
        for (int i = 0, n = static_cast<int>(s / kStep + 0.5f); i < n; ++i) step();
    }
    bool until(const std::function<bool()>& done, float timeout) {
        for (float end = t + timeout; t < end;) {
            if (done()) return true;
            step();
        }
        return done();
    }
    bool reach(S s, float timeout) { return until([&] { return state() == s; }, timeout); }
    S state() const { return brain.state(); }
    int count(SoundId id, bool stop = false) {
        drain();
        int n = 0;
        for (const SoundEvent& s : sounds) n += s.id == id && s.stop == stop;
        return n;
    }
    bool saw(S s) const { return std::find(history.begin(), history.end(), s) != history.end(); }
    Vec2 cat() { return world.cat().pos; }

    void rested(float play = 60) { brain.setDrives(100, play); }
    void ball(Vec2 pos, Vec2 vel = {}) {
        Body& b = world.ball();
        b.visible = true;
        b.held = false;
        b.pos = pos;
        b.vel = vel;
        b.z = b.vz = 0;
    }
    void laser(Vec2 p) {
        in.laserVisible = true;
        in.cursor = p;
    }
    void laserOff() { in.laserVisible = false; }
    void pickUp() {
        world.hold(ObjectId::Cat, world.cat().screen());
        brain.onPickedUp();
    }
    void hold(Vec2 feet) { world.hold(ObjectId::Cat, feet); }
    void drop(Vec2 vel = {}) {
        world.release(ObjectId::Cat, vel);
        brain.onReleased();
    }
    void sleep() {
        brain.setDrives(30, 0);
        in.userIdle = 400;
        reach(S::Sleep, 90);
    }
    // Puts the cat into the pot by hand.
    void intoPot() {
        world.pot().visible = true;
        world.pot().pos = {600, 600};
        pickUp();
        hold({600, world.potMouth().y + 40});
        step();
        drop();
    }
    void makeBig() {
        intoPot();
        until([&] { return brain.big() && state() != S::InPot && state() != S::Falling; }, 5);
    }
};

bool isPlay(S s) {
    return s == S::Notice || s == S::Chase || s == S::Stalk || s == S::Pounce || s == S::Swat || s == S::HoldBall ||
           s == S::PawsUp || s == S::TrapLaser;
}

}  // namespace

TEST(names) {
    for (int i = 0; i < static_cast<int>(S::Count); ++i) CHECK(std::string(stateName(static_cast<S>(i))) != "?");
}

TEST(starts_falling_and_lands) {
    Game g;
    CHECK(g.saw(S::Landing) || g.state() == S::Landing);
    CHECK(g.count(SoundId::LandSoft) == 1);
}

TEST(priority_table) {
    // Autonomy < petted < ball < laser
    Game g;
    g.rested();
    g.brain.setPetting(true);
    g.step();
    CHECK(g.state() == S::Petted);
    CHECK(g.brain.emote() == AnimId::EmoteHeart);
    g.ball({1000, 700}, {120, 0});
    g.step();
    CHECK(isPlay(g.state()));
    g.laser({400, 700});
    g.step();
    g.run(1);
    CHECK(isPlay(g.state()));
    CHECK(g.cat().x < 900);
    // Fast ball startles even during the laser hunt
    g.brain.onWorldEvent({WorldEvent::BallHitCat, 900});
    g.step();
    CHECK(g.state() == S::Startled);
    g.run(1);
    CHECK(isPlay(g.state()));
    // Falling beats laser, held beats falling, pot beats everything
    g.pickUp();
    g.step();
    CHECK(g.state() == S::Held);
    g.brain.onWorldEvent({WorldEvent::BallHitCat, 900});
    g.step();
    CHECK(g.state() == S::Held);
    g.hold({900, 300});
    g.step();
    g.drop();
    g.step();
    CHECK(g.state() == S::Falling);
    g.run(1.5f);
    CHECK(isPlay(g.state()));
    g.laserOff();
    g.world.ball().visible = false;
    g.run(4);
    g.intoPot();
    CHECK(g.state() == S::InPot);
    g.laser({400, 700});
    g.brain.onPickedUp();
    g.brain.onPoked();
    g.brain.call({100, 900});
    g.brain.setPetting(true);
    g.run(0.5f);
    CHECK(g.state() == S::InPot);
    CHECK(g.brain.catHidden());
}

TEST(ball_starts_play_within_a_second) {
    for (uint64_t seed = 1; seed <= 5; ++seed) {
        Game g(seed);
        g.rested();
        g.ball({1100, 720}, {-60, 0});
        CHECK(g.until([&] { return g.state() == S::Chase; }, 1));
        CHECK(g.saw(S::Notice));
        CHECK(g.until([&] { return g.count(SoundId::Swat) + g.count(SoundId::Pounce) > 0 || g.state() == S::HoldBall; }, 8));
    }
}

TEST(ball_still_only_attracts_when_playful) {
    Game g;
    g.rested(50);
    g.ball({1050, 700});
    g.run(1);
    CHECK(!isPlay(g.state()));
    g.rested(80);
    CHECK(g.until([&] { return isPlay(g.state()); }, 1));
}

TEST(ball_play_has_variety_and_gets_bored) {
    std::set<S> seen;
    for (uint64_t seed = 1; seed <= 4; ++seed) {
        Game g(seed);
        g.rested(100);
        g.ball({1100, 720});
        CHECK(g.until([&] { return g.brain.playfulness() < kPlayBored; }, 420));
        g.run(3);
        CHECK(!isPlay(g.state()));
        CHECK(g.count(SoundId::Swat) > 5);
        seen.insert(g.history.begin(), g.history.end());
    }
    CHECK(seen.count(S::Swat));
    CHECK(seen.count(S::Stalk));
    CHECK(seen.count(S::Pounce));
    CHECK(seen.count(S::HoldBall));
}

// In the corner beside the pot the ball bounces straight back, so the cat has to bat it out of there.
TEST(ball_play_leaves_the_corner) {
    int longest = 0, left = 0;
    for (bool big : {false, true}) {
        for (uint64_t seed = 1; seed <= 20; ++seed) {
            Game g(seed);
            if (big) g.makeBig();
            g.world.pot().visible = true;
            g.world.pot().pos = {1820, 1010};
            g.world.cat().pos = {1650, 1030};
            g.ball({1825, 1040});
            g.rested(100);
            int row = 0;
            bool out = false;
            size_t from = g.history.size();
            for (int i = 0; i < 60 * 15; ++i) {
                g.step();
                if (big && !g.brain.big()) break;
                out = out || g.world.ball().pos.x < 1600 || g.world.ball().pos.y < 850;
            }
            left += out;
            for (size_t i = from; i < g.history.size(); ++i) {
                if (g.history[i] == S::Swat) longest = std::max(longest, ++row);
                else if (g.history[i] != S::Chase) row = 0;
            }
        }
    }
    std::printf("longest row of swats %d, got the ball out %d of 40\n", longest, left);
    CHECK(longest <= 10);
    CHECK(left >= 36);
}

TEST(ball_hugged_stays_with_cat) {
    Game g(3);
    g.rested(100);
    g.ball({1000, 700});
    CHECK(g.reach(S::HoldBall, 200));
    if (g.state() != S::HoldBall) return;
    g.run(1);
    CHECK(g.brain.ballHugged());
    CHECK(floorDistance(g.world.ball().pos, g.cat()) < 2);
    g.pickUp();
    CHECK(floorDistance(g.world.ball().pos, g.cat()) > 20);
}

TEST(ball_held_by_user_gets_paws_up_and_hops) {
    Game g;
    g.rested(100);
    g.ball({1100, 700});
    float highest = 0;
    bool up = false;
    for (int i = 0; i < 60 * 12; ++i) {
        g.world.hold(ObjectId::Ball, {1100, 660});
        g.step();
        up = up || g.state() == S::PawsUp;
        if (g.state() == S::PawsUp) highest = std::max(highest, g.world.cat().z);
    }
    CHECK(up);
    CHECK(highest > 5);
    CHECK(floorDistance(g.cat(), g.world.ball().pos) < 100);
}

TEST(ball_hidden_or_covered) {
    Game g;
    g.rested();
    g.ball({1100, 700}, {100, 0});
    g.run(0.6f);
    g.world.ball().visible = false;
    g.brain.onBallHidden();
    g.step();
    CHECK(g.state() == S::Searching);
    CHECK(g.brain.emote() == AnimId::EmoteQuestion);
    g.run(2.5f);
    CHECK(g.state() != S::Searching);

    Game h;
    h.rested();
    h.ball({1100, 700}, {100, 0});
    h.run(0.5f);
    CHECK(isPlay(h.state()));
    h.world.ball().pos = {1700, 300};
    h.world.ball().vel = {};
    h.world.setFloor({{kScreen}, {{1500, 0, 1920, 600}}, {}});
    h.run(kBallUnreachable + 1.5f);
    CHECK(!isPlay(h.state()));
}

TEST(ball_hits_sleeping_cat) {
    for (float energy : {60.0f, 5.0f}) {
        Game g;
        g.sleep();
        CHECK(g.state() == S::Sleep);
        g.brain.setDrives(energy, 80);
        g.ball({1100, 700}, {-10, 0});
        g.run(2);
        CHECK(g.state() == S::Sleep);  // a ball rolling past does not wake it
        g.brain.onWorldEvent({WorldEvent::BallHitCat, 200});
        g.step();
        CHECK(g.state() == S::Startled);
        CHECK(g.count(SoundId::Yelp) == 1);
        g.run(1);
        if (energy > 15) CHECK(isPlay(g.state()));
        else CHECK(g.state() == S::Sleep);
    }
}

TEST(laser_follows_in_eight_directions_and_pounces) {
    const Vec2 dirs[] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    for (Vec2 d : dirs) {
        Game g;
        g.rested();
        const Vec2 dot{900 + d.x * 500, 600 + d.y * 300};
        g.world.cat().pos = {900, 600};
        g.laser(dot);
        CHECK(g.until([&] { return g.state() == S::TrapLaser; }, 10));
        CHECK(floorDistance(g.cat(), dot) < 60);
        CHECK(g.saw(S::Stalk) && g.saw(S::Pounce));
        CHECK(g.count(SoundId::Pounce) >= 1);
        // chases again once the dot moves
        g.laser({900, 600});
        CHECK(g.until([&] { return g.state() == S::Chase; }, 3));
    }
}

TEST(laser_still_dot_gets_swatted) {
    Game g;
    g.rested();
    g.laser({1200, 700});
    CHECK(g.reach(S::TrapLaser, 10));
    CHECK(g.reach(S::Swat, 5));
    CHECK(g.reach(S::TrapLaser, 2));
}

TEST(laser_near_edges_is_reachable) {
    for (Vec2 dot : {Vec2{2, 2}, Vec2{1919, 1039}, Vec2{1000, 1200}, Vec2{960, 5}}) {
        Game g;
        g.rested();
        g.laser(dot);
        CHECK(g.until([&] { return g.state() == S::TrapLaser; }, 14));
    }
}

TEST(laser_tired_rest_then_resumes) {
    Game g;
    g.rested();
    float phase = 0;
    bool resting = g.until(
        [&] {
            phase += kStep;
            g.laser({900 + 500 * std::cos(phase), 650 + 200 * std::sin(phase)});
            return g.state() == S::LaserRest;
        },
        kLaserTire + 10);
    CHECK(resting);
    CHECK(g.t > kLaserTire - 5);
    const Vec2 where = g.cat();
    g.run(kLaserRest - 2);
    CHECK(g.state() == S::LaserRest);
    CHECK(floorDistance(where, g.cat()) < 2);
    g.run(4);
    CHECK(g.state() != S::LaserRest);
}

TEST(laser_exhausted_only_watches) {
    Game g;
    g.brain.setDrives(10, 80);
    const Vec2 where = g.cat();
    g.laser({200, 200});
    g.run(5);
    CHECK(g.state() == S::LaserRest);
    CHECK(g.brain.anim() == AnimId::CatLook);
    CHECK(g.brain.frame() == 0);
    CHECK(g.brain.facingLeft());
    CHECK(floorDistance(where, g.cat()) < 2);
    g.laserOff();
    g.run(0.5f);
    CHECK(g.state() == S::Searching);
}

TEST(laser_off_searches_and_laser_beats_ball) {
    Game g;
    g.rested(100);
    g.ball({1000, 700});
    g.laser({300, 700});
    const Vec2 ball = g.world.ball().pos;
    g.run(3);
    CHECK(g.cat().x < 450);
    CHECK(length(g.world.ball().pos - ball) < 1);
    g.world.ball().visible = false;
    g.laserOff();
    g.run(0.2f);
    CHECK(g.state() != S::Searching);
    g.run(0.5f);
    CHECK(g.state() == S::Searching);
    g.run(2.5f);
    CHECK(g.state() != S::Searching);
}

TEST(sleep_and_wake_rules) {
    Game g;
    g.sleep();
    CHECK(g.state() == S::Sleep);
    CHECK(g.saw(S::Yawn));
    CHECK(g.brain.emote() == AnimId::EmoteZzz);
    g.run(1500);
    CHECK(g.state() == S::Sleep);  // energy is full but the user is away
    CHECK(g.brain.energy() > kWakeEnergy);
    g.ball({1100, 700}, {300, 0});
    g.run(1);
    CHECK(g.state() == S::Sleep);
    g.brain.setPetting(true);
    g.run(1);
    CHECK(g.state() == S::Sleep);
    CHECK(g.brain.emote() == AnimId::EmoteHeart);
    g.brain.setPetting(false);
    g.run(0.1f);
    CHECK(g.count(SoundId::Purr) == 1 && g.count(SoundId::Purr, true) == 1);
    g.world.ball().visible = false;
    g.laser({100, 100});  // far away
    g.run(3);
    CHECK(g.state() == S::Sleep);
    g.laser({g.cat().x + 50, g.cat().y});
    g.run(1.3f);
    CHECK(g.state() == S::Sleep);
    g.run(0.5f);
    CHECK(g.state() != S::Sleep);

    Game h;
    h.sleep();
    h.in.userIdle = 0;
    h.run(kSleepMin - 10);
    CHECK(h.state() == S::Sleep);
    CHECK(h.reach(S::Stretch, 900));
    CHECK(h.brain.energy() >= kWakeEnergy);
    CHECK(h.reach(S::Sit, 2));

    Game p;
    p.sleep();
    p.pickUp();
    CHECK(p.state() == S::Held);
    CHECK(p.count(SoundId::Yelp) == 1 && p.count(SoundId::Mrrp) == 0);

    Game q;
    q.sleep();
    q.brain.onPoked();
    q.step();
    CHECK(q.state() == S::Poked);
}

TEST(pokes_and_annoyance) {
    Game g;
    g.in.cursor = {g.cat().x + 30, g.cat().y - 200};
    g.brain.onPoked();
    g.step();
    CHECK(g.state() == S::Poked);
    CHECK(g.brain.frame() == 0);
    CHECK(g.count(SoundId::Meow) == 1);
    const float x = g.cat().x;
    g.run(0.5f);
    g.brain.onPoked();
    g.run(0.5f);
    g.brain.onPoked();
    CHECK(g.state() == S::Walk);
    g.run(5);
    CHECK(x - g.cat().x > 150);
}

TEST(call_brings_the_cat) {
    Game g;
    g.sleep();
    g.in.userIdle = 0;
    g.brain.call({300, 900});
    CHECK(g.state() == S::ComeWhenCalled);
    CHECK(g.reach(S::Sit, 8));
    CHECK(floorDistance(g.cat(), {300, 900}) < 30);
    g.world.setFloor({{kScreen}, {{0, 0, 900, 1040}}, {}});
    g.brain.call({100, 500});
    g.reach(S::Sit, 8);
    CHECK(!g.world.catCovered(g.cat()));
}

TEST(walk_animation_by_direction) {
    const std::pair<Vec2, AnimId> cases[] = {{{1500, 700}, AnimId::CatRunSide},
                                             {{900, 1000}, AnimId::CatRunToward},
                                             {{900, 150}, AnimId::CatRunAway}};
    for (auto& c : cases) {
        Game g;
        g.brain.call(c.first);
        g.run(0.3f);
        CHECK(g.brain.anim() == c.second);
        CHECK(g.count(SoundId::PawStep) > 0);
    }
}

TEST(pot_full_cycle_and_timing) {
    Game g;
    g.world.ball().visible = true;
    g.world.ball().pos = {800, 620};
    g.rested(0);
    g.world.pot().visible = true;
    g.world.pot().pos = {600, 600};
    g.pickUp();
    g.hold({600, g.world.potMouth().y + 40});
    g.step();
    CHECK(g.brain.potAnim() == AnimId::PotShake);  // the hint
    g.drop();
    CHECK(g.state() == S::InPot);
    CHECK(g.brain.catHidden() && g.world.catInPot());
    CHECK(g.count(SoundId::PotEnter) == 1);
    const float t0 = g.t;
    std::set<AnimId> pot;
    while (g.t - t0 < kPotBurst - 0.05f) {
        g.step();
        pot.insert(g.brain.potAnim());
    }
    CHECK(pot.count(AnimId::PotShake) && pot.count(AnimId::PotPeek));
    CHECK(g.count(SoundId::PotRattle) >= 2);
    CHECK(g.brain.effects().empty());
    g.run(0.1f);
    CHECK(g.brain.potAnim() == AnimId::PotBurst);
    CHECK(g.count(SoundId::PotPop) == 1);
    CHECK(g.brain.effects().size() == 2);
    CHECK(g.state() == S::InPot);
    CHECK(g.reach(S::Falling, 0.2f));
    CHECK(std::abs(g.t - t0 - kPotSpawn) < 0.05f);
    CHECK(g.brain.size() == 2 && g.world.catSize() == 2 && !g.brain.catHidden());
    CHECK(std::abs(std::abs(g.cat().x - 600) - kPotSmokeSide) < 1);
    CHECK(g.world.cat().z > 100);
    CHECK(g.reach(S::Landing, 2));
    const float landed = g.t;
    CHECK(g.count(SoundId::LandHeavy) == 1);
    CHECK(g.brain.potAnim() == AnimId::PotIdle);
    for (const SoundEvent& s : g.sounds)
        if (s.id == SoundId::LandHeavy) CHECK(s.pitch < 0.8f);
    g.run(kBigSeconds - kBigWarning - 0.1f);
    CHECK(g.brain.size() == 2);
    std::set<float> sizes;
    while (g.brain.big()) {
        g.step();
        sizes.insert(g.brain.size());
    }
    CHECK(sizes == (std::set<float>{1, 1.5f, 2}));
    CHECK(std::abs(g.t - landed - kBigSeconds) < 0.1f);
    CHECK(g.brain.size() == 1 && g.world.catSize() == 1);
    CHECK(g.state() == S::Confused);
    CHECK(g.count(SoundId::Shrink) == 1);
    g.run(2);
    CHECK(g.state() != S::Confused);
}

TEST(big_timer_ends_while_held) {
    Game g;
    g.brain.setBigSeconds(4);
    g.makeBig();
    g.pickUp();
    g.run(6);
    CHECK(g.brain.big() && g.brain.size() == 2);
    g.hold({1200, 300});
    g.step();
    g.drop();
    g.step();
    CHECK(g.brain.big());
    CHECK(g.until([&] { return !g.brain.big(); }, 2));
    CHECK(!g.world.cat().airborne());
    CHECK(g.state() == S::Confused);
}

TEST(big_cat_bonks_off_the_pot) {
    Game g;
    g.makeBig();
    g.run(1);
    g.pickUp();
    g.hold({600, g.world.potMouth().y + 40});
    g.run(0.5f);
    CHECK(g.brain.potAnim() == AnimId::PotIdle);
    g.drop();
    CHECK(g.state() == S::Falling);
    CHECK(g.until([&] { return g.count(SoundId::Bonk) > 0; }, 1));
    g.step();
    CHECK(g.brain.potAnim() == AnimId::PotShake);
    CHECK(g.reach(S::Landing, 3));
    CHECK(g.brain.big());
    g.run(kBigSeconds + 1);
    CHECK(!g.brain.big());  // not extended
}

TEST(pot_moved_and_hidden_during_sequence) {
    Game g;
    g.intoPot();
    g.run(0.5f);
    g.world.pot().pos = {1400, 800};
    g.world.pot().visible = false;
    CHECK(g.reach(S::Falling, 2));
    CHECK(std::abs(std::abs(g.cat().x - 1400) - kPotSmokeSide) < 1);
    CHECK(g.reach(S::Landing, 2));

    Game h;
    h.world.pot().pos = {600, 600};
    h.pickUp();
    h.hold({600, h.world.potMouth().y + 40});
    h.drop();
    CHECK(h.state() == S::Falling);  // a hidden pot catches nothing
}

TEST(tossed_into_the_pot) {
    Game g;
    g.world.pot().visible = true;
    g.world.pot().pos = {600, 600};
    g.pickUp();
    g.brain.onReleased();
    g.world.cat().held = false;
    g.world.cat().pos = {600, 600};
    g.world.cat().z = 200;
    g.world.cat().vz = 0;
    CHECK(g.reach(S::InPot, 2));
}

TEST(dropped_cat_stays_put) {
    Game g;
    g.rested();
    g.world.setFloor({{kScreen}, {{0, 0, 900, 1040}}, {}});
    g.pickUp();
    g.hold({400, 600});
    g.step();
    g.drop();
    g.run(1);
    const Vec2 where = g.cat();
    g.run(kStayAfterDrop - 2);
    CHECK(floorDistance(where, g.cat()) < 2);
    CHECK(g.until([&] { return !g.world.catCovered(g.cat()); }, 60));
}

TEST(covered_cat_moves_to_a_visible_place) {
    for (bool asleep : {false, true}) {
        Game g;
        if (asleep) g.sleep();
        else g.run(2);
        const Vec2 at = g.cat();
        g.world.setFloor({{kScreen}, {{at.x - 300, at.y - 300, at.x + 300, at.y + 100}}, {}});
        CHECK(g.world.catCovered(at));
        CHECK(g.until([&] { return !g.world.catCovered(g.cat()); }, kCoveredPatience + 25));
        CHECK(g.count(SoundId::Yelp) == 0);
        if (asleep) CHECK(g.reach(S::Sleep, 20));
    }
}

TEST(everything_covered) {
    Game g;
    g.brain.setDrives(50, 100);
    g.world.setFloor({{kScreen}, {kScreen}, {}});
    g.history.clear();
    g.run(1800);
    CHECK(!g.saw(S::Zoomies));
    for (S s : g.history) CHECK(s == S::Sit || s == S::Yawn || s == S::Sleep || s == S::Stretch || s == S::Walk);
    CHECK(g.count(SoundId::Meow) == 0);
}

TEST(autonomy_over_hours) {
    std::map<S, int> seen;
    for (uint64_t seed = 1; seed <= 3; ++seed) {
        Game g(seed);
        g.world.ball().visible = seed != 3;
        S last = S::Count;
        for (int i = 0; i < 3 * 3600 * 60; ++i) {
            g.in.cursor = (i / 3600) % 2 ? Vec2{g.cat().x + 100, g.cat().y} : Vec2{1900, 20};
            const S before = g.state();
            g.step();
            const S s = g.state();
            if (s == before) continue;
            ++seen[s];
            // what the idle picker chose
            if (s == S::Notice) {
                last = s;
            } else if (s == S::Walk || s == S::Groom || s == S::WatchCursor || s == S::Yawn || s == S::Zoomies) {
                CHECK(s != last);
                last = s;
            } else if (s == S::Sit) {
                last = s;
            }
        }
    }
    for (S s : {S::Sit, S::Walk, S::Groom, S::Yawn, S::Sleep, S::Stretch, S::WatchCursor, S::Zoomies, S::Chase})
        CHECK(seen[s] > 0);
    CHECK(seen[S::Sit] > seen[S::Groom]);
}

TEST(nothing_gets_stuck_and_purr_balances) {
    for (uint64_t seed = 11; seed <= 15; ++seed) {
        Game g(seed);
        Rng r(seed * 7);
        g.world.pot().visible = true;
        g.world.ball().visible = true;
        S last = g.state();
        float since = 0, laserLeft = 0, holdLeft = 0, petLeft = 0, worst = 0;
        S worstState = S::Sit;
        for (int i = 0; i < 3600 * 60; ++i) {
            if (laserLeft > 0 && (laserLeft -= kStep) <= 0) g.laserOff();
            if (petLeft > 0 && (petLeft -= kStep) <= 0) g.brain.setPetting(false);
            if (holdLeft > 0 && (holdLeft -= kStep) <= 0) g.drop({r.range(-900, 900), r.range(-900, 900)});
            if (i % 600 == 0) {
                const Vec2 p{r.range(0, 1920), r.range(0, 1040)};
                switch (r.index(12)) {
                case 0: laserLeft = r.range(1, 100); g.laser(p); break;
                case 1: if (g.state() != S::InPot) { g.pickUp(); g.hold(r.chance(0.4f) ? Vec2{g.world.potMouth().x, g.world.potMouth().y + 30} : p); holdLeft = r.range(0.1f, 3); } break;
                case 2: g.brain.onPoked(); break;
                case 3: petLeft = r.range(1, 5); g.brain.setPetting(true); break;
                case 4: g.brain.call(p); break;
                case 5: g.world.ball().visible = true; g.world.kickBall({r.range(-900, 900), r.range(-500, 500)}, r.range(0, 300)); break;
                case 6: g.world.ball().visible = false; g.brain.onBallHidden(); break;
                case 7: g.world.setFloor({{kScreen}, {{p.x, p.y, p.x + 900, p.y + 700}}, {}}); break;
                case 8: g.world.setFloor({{kScreen}, {r.chance(0.3f) ? kScreen : Rect{}}, {}}); break;
                case 9: g.in.userIdle = r.chance(0.5f) ? 600.0f : 0.0f; break;
                default: break;
                }
            }
            if (laserLeft > 0 && i % 90 == 0) g.in.cursor = {r.range(0, 1920), r.range(0, 1040)};
            g.step();
            since = g.state() == last ? since + kStep : 0;
            last = g.state();
            const float limit = last == S::Sleep ? 3000.0f : 100.0f;
            if (since / limit > worst) worst = since / limit, worstState = last;
            if (g.history.size() > 100) g.history.erase(g.history.begin(), g.history.end() - 1);
        }
        if (worst >= 1) std::printf("    stuck in %s (seed %d)\n", stateName(worstState), static_cast<int>(seed));
        CHECK(worst < 1);
        g.brain.setPetting(false);
        g.pickUp();
        g.step();
        CHECK(g.count(SoundId::Purr) == g.count(SoundId::Purr, true));
        CHECK(g.count(SoundId::Purr) > 0);
    }
}

TEST_MAIN()
