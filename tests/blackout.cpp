#include "flight.hpp"
#include "rewind.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game stage(int route, FlightRules::Preset preset, int root = 73) {
    Run trip;
    trip.begin(root, {});
    trip.stage = 20;
    Game g;
    g.rules = FlightRules::preset(preset);
    g.stage(trip, route);
    return g;
}

void takePlace(Game &g, int id, float age, float z = -6.f) {
    g.time = Game::relayPeriod - (g.relayClock() - g.time) + age;
    for (auto &d : g.fleet)
        d.old = d.pose = d.at(g.time);
    g.floor = g.last = id;
    g.started = true;
    g.yaw = 0;
    g.p = g.fleet[id].pose.world({0, 0, z});
    g.velocity = {0, 0, -16};
    g.charged = true;
}

int launch(Game &g, int delay, bool hold) {
    for (int i = 0; i < 324; ++i) {
        Input input;
        input.jump = i == max(0, -delay);
        input.dash = i == max(0, delay);
        input.f = 1;
        input.hold = hold && i >= max(0, -delay);
        if (g.linked)
            g.step(input);
        else
            g.tick(input);
        if (i == abs(delay))
            assert((g.flags & Boost) && g.padFX == .6f && !g.charged);
        if (g.dead || (i > max(0, -delay) && g.floor >= 0))
            return i;
    }
    return 324;
}
void guards() {
    Input run;
    run.f = 1;
    run.jump = run.dash = run.hold = true;
    for (int type : {0, 1, 2, 3}) {
        auto g = stage(1, FlightRules::Standard);
        takePlace(g, 4, type == 0 ? 4.1f : .45f);
        auto input = run;
        if (type == 1) input.x = .55f;
        if (type == 2) g.fleet[7].wreck = 1;
        if (type == 3) g.p = g.fleet[4].pose.world({3.f, 0, -5.f});
        g.tick(input);
        assert((g.flags & Burst) && !g.relayHold && !(g.flags & Boost));
    }
    auto g = stage(1, FlightRules::Standard);
    takePlace(g, 4, .45f);
    g.tick(run);
    assert(g.relayHold);
    g.tick({});
    assert(!g.relayHold);
    run.jump = run.dash = false;
    for (int i = 0; i < 110; i++)
        g.tick(run);
    assert(g.gliding);
    auto quiet = stage(0, FlightRules::Standard);
    quiet.rules.enemiesPct = 15;
    quiet.run.quietFlight = true;
    takePlace(quiet, 4, 3.28f);
    assert(quiet.relayReady());
    quiet.run.quietFlight = false;
    assert(!quiet.relayReady());
}

void rewind() {
    auto g = stage(2, FlightRules::Peaceful);
    takePlace(g, 4, .45f);
    auto start = g;
    Rewind history;
    assert(Rewind::safe(g));
    history.record(g);
    Input run;
    run.jump = run.dash = true;
    run.f = 1;
    for (int i = 0; i < 145; ++i) {
        g.tick(run);
        run.jump = run.dash = false;
        history.record(g);
    }
    assert(g.floor == -1);
    history.start(g);
    history.advance(g, 2.f);
    assert(!history.active && !history.fallback && g.relayReady() && !g.relayHold);
    assert(g.time == start.time && g.relayAge() == start.relayAge() && g.run.lives == start.run.lives);
    int expected = launch(start, 0, true);
    int actual = launch(g, 0, true);
    assert(expected == actual && g.floor == 7 && g.p == start.p);
}

// Long idle waits must not produce repeated strikes or flashes.
void clockTest() {
    for (int i = 1; i <= 17; ++i) {
        auto g = stage(0, FlightRules::Standard, i);
        int strikes = 0;
        float flash = 0;
        for (int tick = 0; tick < 144 * 120; ++tick) {
            g.time += timestep;
            strikes += g.relayStrike();
            assert(abs(g.lightning() - flash) < .032f);
            flash = g.lightning();
        }
        assert(strikes == g.relayCycle());
    }
}
} // namespace
int main() {
    guards();
    rewind();
    clockTest();
    int total = 0;
    for (int route : {0, 1, 2}) {
        for (auto preset : {FlightRules::Standard, FlightRules::Assist, FlightRules::Expert, FlightRules::Peaceful}) {
            for (int seed = 0; seed < 10; ++seed) {
                auto source = stage(route, preset, 1 + seed);
                assert(source.weather == Weather::Blackout && !source.convoy.active);
                int pads = 0;
                for (int id = 0; id < int(source.fleet.size()); ++id) {
                    if (!source.relayWing(id))
                        continue;
                    ++pads;
                    assert(source.fleet[id+2].compact() && !source.fleet[id+2].breakaway);
                    assert(source.fleet[id+3].style == 3);
                    for (bool hold : {false, true}) {
                        for (int delay : {-12, 0, 15}) {
                            Game g = source;
                            constexpr float positions[]{8.f, -6.f, -10.f};
                            takePlace(g, id, .45f, positions[seed % 3]);
                            g.linked = g.peerLive = seed % 2;
                            g.peerFloor = 0;
                            g.peerPos = g.fleet[0].pose.p;
                            assert(g.relayReady());
                            const int steps = launch(g, delay, hold);
                            assert(!g.dead && g.floor == id + 3 && steps < 235);
                            ++total;
                        }
                    }
                }
                assert(pads == 2);
            }
        }
    }
    printf("Relay Zero passed %d transfers, off-rail handling, clock, quiet mode and rewind.\n", total);
}
