// Exercise fixed-step world motion, collision and real rewind snapshots.
#include "flight.hpp"
#include "rewind.hpp"
#include <cassert>
#include <cstdio>

static Game route(unsigned seed = 155) {
    Game g;
    g.seed = seed;
    g.fleet.resize(3);
    g.fleet[1].base = {0, 0, -28};
    g.fleet[1].breakaway = true;
    g.fleet[2].base = {0, -1.5f, -55};
    g.fleet[2].style = 5;
    g.retry();
    g.run.begin(seed, {});
    g.run.setRewinds(2);
    g.boxCraft = -1;
    return g;
}

static void protectedRoute() {
    auto g = route();
    auto &d = g.fleet[1];
    d.breakaway = false;
    assert(!g.stressCraft(1));
    d.breakaway = true;
    g.floor = 1;
    assert(!g.stressCraft(1));
    g.floor = 0;
    g.peerLive = true;
    g.peerFloor = 1;
    assert(!g.stressCraft(1));
    g.peerLive = false;
    d.supply = 1;
    assert(!g.stressCraft(1));
    d.supply = 0;
    g.boxCraft = 1;
    assert(!g.stressCraft(1));
    g.boxCraft = -1;
    assert(!g.stressCraft(2) && !g.stressCraft(-1) && !g.stressCraft(0));
    d.breakaway = false;
    Craft alternate = d;
    alternate.base.x += 12.f;
    g.fleet.insert(g.fleet.begin() + 2, alternate);
    assert(g.stressCraft(1) && !g.stressCraft(2));
    assert(!g.stressCraft(1));
    int warning = 0, crack = 0, blast = 0;
    for (int n = 0; n < 220; ++n) {
        g.tick({});
        if (g.flags & Stress) {
            assert(!n);
            ++warning;
        }
        if (g.flags & Snap) {
            assert(n > 95 && n < 135);
            ++crack;
        }
        if (g.flags & Detonation) {
            assert(n > 180 && n < 210);
            ++blast;
        }
        assert(!g.dead && g.fleet[2].wreck < 0 && g.fleet[2].stress == 0);
    }
    assert(warning == 1 && crack == 1 && blast == 1);
    assert(g.fleet[1].wreck > 0 && g.sections[0].live());
    g.retry();
    assert(g.fleet[1].wreck < 0 && !g.fleet[1].stress && !g.sections[0].live());
}

static void wingRide(unsigned seed) {
    auto g = route(seed);
    auto &wreck = g.fleet[1];
    g.rocket.pos = wreck.pose.world({-6, -1, 0});
    g.detonate();
    assert(wreck.wreck == 0 && wreck.tear == -1);
    auto &wing = g.sections[2];
    assert(wing.kind == Section::Wing && wing.owner == 1);
    // Launching up through the sheet must not attach boots to its underside.
    g.floor = -1;
    g.p = wing.pose.world({0, -.05f, 0});
    g.velocity.y = 14;
    g.tick({});
    assert(g.floor < 0 && g.section < 0);
    g.p = wing.pose.world({.74f, .87f, .3f});
    g.velocity = {0, -11, 0};
    for (int i = 0; i < 30 && g.floor < 0; ++i)
        g.tick({});
    assert(g.floor == 1 && g.section == 2 && (g.flags & Touch));
    vec3 local = wing.pose.local(g.p);
    assert(abs(local.y) < .001f);
    assert(!Rewind::safe(g));
    for (int i = 0; i < 88; ++i) {
        g.tick({});
        assert(g.section == 2 && !g.dead && !(g.flags & Touch));
        assert(glm::distance(wing.pose.local(g.p), local) < .006f);
    }
    auto late = g;
    auto previous = g.p;
    Input leap;
    leap.jump = true;
    g.tick(leap);
    vec3 transfer = (wing.pose.world(wing.old.local(previous)) - previous) / timestep - wind;
    assert(g.section < 0 && g.floor < 0 && (g.flags & Leap) && (g.flags & Spring));
    assert(glm::distance(g.carry, transfer) < .001f);
    assert(g.carry.x < -1.f && g.carry.z < -2.f);
    assert(abs(g.p.z - previous.z - (wind.z + transfer.z) * timestep) < .001f);
    while (late.sections[2].landable())
        late.tick({});
    assert(!late.dead && late.floor < 0 && late.velocity.y > 8 && late.hang > 0 && late.charged);
    late.tick(leap);
    assert(late.velocity.y > 9.f);
    late.dead = true;
    late.rescue();
    assert(late.floor == 0 && late.section < 0);
    for (int i = 0; i < 360; ++i)
        late.tick({});
    for (const auto &s : late.sections)
        assert(!s.live());
}

static void rebase() {
    auto g = route();
    g.convoy.active = true;
    g.time = 96;
    for (auto &d : g.fleet) {
        d.base.z -= 1600;
        d.pose = d.old = d.at(g.time);
    }
    g.wreckCraft(1);
    auto &s = g.sections[1];
    g.section = 1;
    g.floor = 1;
    g.p = s.pose.p;
    g.shiftOrigin();
    assert(glm::distance(g.p, s.pose.p) < .001f && glm::distance(g.p, s.old.p) < .001f);
    g.tick({});
    assert(g.section == 1 && g.floor == 1 && glm::length(s.pose.local(g.p)) < .005f);
}

static void budget() {
    auto g = route();
    g.fleet.resize(16);
    for (int i = 3; i < 16; ++i)
        g.wreckCraft(i);
    for (const auto &s : g.sections)
        assert(s.live() && s.landable() && s.owner >= 3 && s.owner < 7);
}

static void transferAndRewind() {
    for (int launch : {116, 122, 128, 134, 137}) {
        auto g = route();
        Rewind rewind;
        rewind.record(g);
        assert(g.stressCraft(1, 1));
        int wait = 0;
        for (int t = 0; t < 650 && !g.dead && !g.won; ++t) {
            Input i;
            i.f = 1;
            i.jump = t == launch || wait == 2;
            i.dash = wait == 38;
            i.hold = wait > 0;
            g.tick(i);
            rewind.record(g);
            if (g.section >= 0) {
                assert(!Rewind::safe(g));
                assert(g.sections[g.section].kind == Section::Cargo);
                if (!wait) {
                    auto copy = g;
                    for (int j = 0; j < 20; ++j)
                        copy.tick({});
                    auto again = g;
                    for (int j = 0; j < 20; ++j)
                        again.tick({});
                    assert(copy.p == again.p && copy.sections[2].pose.p == again.sections[2].pose.p);
                }
            }
            if (wait || g.section >= 0)
                ++wait;
        }
        assert(wait > 0 && g.won && !g.dead && g.section < 0 && g.floor == 2);
        // Rewind a copy through the spill to a stable foothold before takeoff.
        g.won = false;
        g.dead = true;
        const int remaining = g.run.lives - 1;
        rewind.start(g);
        bool debris = false;
        for (int i = 0; i < 240 && rewind.active; ++i) {
            rewind.advance(g, 1.f / 120.f);
            debris |= g.sections[0].live();
        }
        assert(debris && !rewind.active && Rewind::safe(g) && g.floor == 0 && g.run.lives == remaining);
        assert(!g.sections[0].live());
    }
}

static void tenthFlight() {
    int rewires = 0, arrivals = 0;
    for (unsigned seed = 0; seed < 80; ++seed) {
        for (int mode = 0; mode < 3; ++mode) {
            Run run;
            run.begin(seed, {});
            run.stage = 10;
            Game g;
            if (seed % 2)
                g.rules = FlightRules::preset(FlightRules::Peaceful);
            g.stage(run, mode);
            auto &high = g.fleet[5], &low = g.fleet[6];
            assert(high.breakaway && high.climb && high.heli() && !low.breakaway && low.compact());
            assert(high.base.z == low.base.z && high.base.y - low.base.y >= 5);
            assert(g.boxCraft != 5);
            if (run.sideJob() == Run::Rewire) {
                ++rewires;
                assert(g.boxCraft > 0);
            }
            // The failure is distance-triggered. Neither waiting at spawn nor
            // standing far behind a partner in a race should start the fuse.
            g.racing = g.peerLive = true;
            g.peerPos = high.pose.p + vec3(0, 0, 34);
            g.tick({});
            assert(!high.stress);
            g.racing = false;
            g.linked = seed % 3 == 0;
            if (!g.linked) {
                g.floor = -1;
                g.p = high.pose.p + vec3(0, 60, 43.5f);
            }
            for (int n = 0; n < 205; ++n)
                g.tick({});
            assert(high.wreck >= 0 && low.wreck < 0 && !low.stress);
            assert(!g.dead && (!(run.sideJob() == Run::Rewire) || g.fleet[g.boxCraft].wreck < 0));
            for (int n = 0; n < 130; ++n) {
                g.tick({});
                if (n == 124) {
                    const auto &rear = g.sections[0], &middle = g.sections[1], &front = g.sections[2];
                    assert(rear.pose.p.z > middle.pose.p.z + 2 && middle.pose.p.z > front.pose.p.z + 3);
                    assert(rear.pose.p.y < middle.pose.p.y && middle.pose.p.y < front.pose.p.y);
                }
            }
            for (int i = 0; i < 3; ++i) {
                const auto &s = g.sections[i];
                assert(s.landable() && s.owner == 5 && s.kind == Section::Cargo);
                // Sweep the boots from above each real generated pallet.
                Game copy = g;
                copy.floor = -1;
                copy.p = s.pose.world({0, -.04f, 0});
                copy.contacts(s.old.world({0, .05f, 0}));
                assert(copy.section == i && copy.floor == 5 && copy.last == 6 && !Rewind::safe(copy));
                ++arrivals;
            }
        }
    }
    assert(rewires && arrivals == 720);
    std::printf("Flight 10 passed 240 approaches and %d cargo landings including %d rewire routes.\n",
                arrivals, rewires);
}

int main() {
    protectedRoute();
    tenthFlight();
    for (unsigned seed : {1u, 2u, 17u, 459u, 9876543u})
        wingRide(seed);
    rebase();
    budget();
    transferAndRewind();
    std::puts("Breakup warnings, protected routes, physical debris, carry, fallback, convoy rebase, budget, "
              "5 cargo transfers and rewinds passed.");
}
