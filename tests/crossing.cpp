#include "rewind.hpp"
#include <cassert>
#include <cstdio>

static Game fifth(unsigned seed, int mode, bool peaceful) {
    Run run;
    run.begin(seed, {});
    run.stage = 5;
    Game g;
    if (peaceful)
        g.rules = FlightRules::preset(FlightRules::Peaceful);
    g.stage(run, mode);
    return g;
}

// Short control tape from spawn. Clear the first two gaps, cut left of the
// sling's upwash, dive onto the first courier, then spring back onto the wing.
static void shortcut() {
    Game g = fifth(1, 0, true);
    Rewind rewind;
    const auto lives = g.run.lives;
    bool boarded = false, leapt = false;
    for (int n = 0; n < 1150 && !g.dead && g.floor != 4; ++n) {
        rewind.record(g);
        Input i;
        i.f = 1;
        i.jump = n == 155 || n == 458 || n == 734 || n == 975;
        i.hold = (n >= 155 && n < 270) || (n >= 458 && n < 610) || n >= 734;
        i.dive = (n >= 189 && n < 255) || (n >= 563 && n < 606) || (n >= 938 && n < 972);
        i.dash = n == 1035;
        static constexpr struct {
            int until;
            float yaw;
        } turns[] = {{155, 0},      {270, -.129f}, {305, 0},     {357, .1f},   {458, -.012f},
                     {610, .115f}, {650, -.22f},  {734, -.037f}, {746, .43f},  {900, .85f},
                     {920, .43f},  {975, -.08f},  {990, -.3f},   {1150, -.73f}};
        for (auto turn : turns)
            if (n < turn.until) {
                g.yaw = turn.yaw;
                break;
            }
        g.step(i);
        if (g.floor == 3) {
            assert(g.section == 0 && !Rewind::safe(g));
            boarded = true;
        }
        if (n == 975) {
            assert(boarded && (g.flags & Spring) && g.floor < 0 && g.carry.z < -5);
            leapt = true;
        }
    }
    assert(leapt && !g.dead && g.floor == 4 && g.section < 0 && g.last == 4);
    g.dead = true;
    rewind.start(g);
    bool replayed = false;
    for (int n = 0; n < 240 && rewind.active; ++n) {
        rewind.advance(g, 1.f / 120.f);
        replayed |= g.section >= 0;
    }
    assert(replayed && !rewind.active && Rewind::safe(g) && g.run.lives == lives && g.floor == 2);
}

static void traffic() {
    int approaches = 0, count = 0;
    for (unsigned seed = 0; seed < 80; ++seed)
        for (int mode = 0; mode < 3; ++mode) {
            auto g = fifth(seed * 19, mode, seed % 2);
            auto &sling = g.fleet[3];
            assert(sling.climb && g.boxCraft != 3);
            // A racer sees their own approach. In co-op the front runner
            // triggers the train for both, even if the second waits at spawn.
            g.racing = g.peerLive = true;
            g.peerPos = sling.pose.p + vec3(0, 0, 45);
            g.tick({});
            assert(!g.crossingStarted);
            g.racing = false;
            g.linked = true;
            g.tick({});
            assert(g.crossingStarted);
            ++approaches;
            bool touched[3]{};
            for (int n = 0; n < 2120; ++n) {
                g.tick({});
                if (n % 6)
                    continue;
                for (int j = 0; j < 3; ++j) {
                    auto &s = g.sections[j];
                    if (!s.live())
                        continue;
                    assert(s.owner == 3 && s.kind == Section::Courier && s.side * s.pose.v.x > 0);
                    if (j && g.sections[j - 1].live())
                        assert(glm::distance(s.pose.p, g.sections[j - 1].pose.p) > 18.f);
                    vec3 relative = sling.pose.local(s.pose.p);
                    if (abs(relative.x) < 6.f)
                        assert(relative.y < Craft::bottom(sling.climb) - 2.4f);
                    if (!s.landable() || touched[j] || s.stall - s.age > .49f)
                        continue;
                    touched[j] = true;
                    Game copy = g;
                    copy.floor = -1;
                    copy.p = s.pose.world({0, -.08f, 0});
                    copy.contacts(s.old.world({0, .04f, 0}));
                    assert(copy.floor == 3 && copy.last == 3 && copy.section == j && !Rewind::safe(copy));
                    // Two independent simulations must stay on the same spot
                    // and agree exactly after restoring a moving-deck snapshot.
                    Game replay = copy;
                    for (int t = 0; t < 15; ++t) {
                        copy.tick({});
                        replay.tick({});
                    }
                    assert(copy.section == j && copy.p == replay.p && !copy.dead);
                    assert(glm::length(copy.sections[j].pose.local(copy.p)) < .01f);
                    // A missed jump must launch the rider while the drone
                    // is still alongside, not after its sharp lateral turn.
                    for (int t = 0; t < 80 && replay.section >= 0; ++t)
                        replay.tick({});
                    assert(!replay.dead && replay.floor < 0 && (replay.flags & Spring));
                    assert(replay.charged && replay.velocity.y > 11 && abs(replay.carry.x) < 6);
                    copy.wreckCraft(3);
                    assert(copy.floor == 3 && copy.section == j);
                    ++count;
                }
            }
            assert(!g.dead && g.floor == 0 && touched[0] && touched[1] && touched[2]);
            for (const auto &s : g.sections)
                assert(!s.live());
        }
    std::printf("Flight 5 passed %d approaches and %d moving landings.\n", approaches, count);
}

int main() {
    auto g = fifth(1, 0, false);
    g.convoy.active = true;
    g.p = g.fleet[2].pose.p;
    g.advanceSections();
    assert(!g.crossingStarted);
    shortcut();
    traffic();
}
