#include "rewind.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game approach(int leg, int route, unsigned root, FlightRules::Preset preset) {
    Game g;
    Run run;
    run.begin(root, {});
    run.stage = leg;
    g.rules = FlightRules::preset(preset);
    g.stage(run, route);
    // Start at the launch wing. No combat knockback in a movement fixture.
    g.trigger = int(g.fleet.size());
    g.floor = g.last = 4;
    g.p = g.fleet[4].pose.p;
    g.started = true;
    return g;
}

enum Plan { High, Low, Exit };
struct Result {
    int rising = 0;
    bool crested = false;
    float peak = 0;
};

// Standard stick input with held jump. Steer to the lip, then cut the
// wingsuit close to the moving destination. No changes to the pilot pose.
Result fly(Game &g, Plan plan, Rewind *tape = nullptr) {
    Result r;
    for (int n = 0; n < 1020; ++n) {
        if (tape) tape->record(g);
        bool exit = plan == Exit && r.peak > 7;
        vec3 aim = g.updraftAt(g.updraft.climbing ? Game::Updraft::height : 0);
        if (g.updraft.crest || exit || plan == Low)
            aim = g.fleet[g.updraft.crest ? 7 : 6].pose.p;
        vec3 d = aim - g.p;
        float range = glm::length(vec2(d.x, d.z));
        Input i;
        i.x = d.x / max(4.f, range);
        i.f = -d.z / max(4.f, range);
        i.jump = n == 3;
        i.hold = n >= 3 && !exit;
        i.dash = plan == Low && n == 58;
        i.dive = (g.updraft.crest || exit) && range < 7.5f;
        g.step(i);
        r.peak = max(r.peak, g.p.y - g.fleet[4].base.y);
        r.rising += g.updraft.climbing;
        r.crested |= g.updraft.crest;
        if (g.updraft.climbing)
            assert(g.gliding && g.current == Game::Thermal && g.currentFX > 0);
        if (g.updraft.crest && g.floor < 0)
            assert(!g.run.scrap);
        if (g.dead || g.floor > 4)
            break;
    }
    return r;
}

void exclusions() {
    for (int leg = 1; leg <= 30; ++leg) {
        Game g = approach(leg, 1, 21, FlightRules::Standard);
        const bool fork = leg == 18 || leg == 22 || leg == 24 || leg == 27 || leg == 29;
        assert(g.hasUpdraft() == fork);
        if (!fork) continue;
        for (auto *block : {&g.rules.peaceful, &g.linked, &g.racing, &g.convoy.active,
                            &g.convoy.ranked, &g.shop, &g.won, &g.dead}) {
            *block = true;
            assert(!g.hasUpdraft());
            *block = false;
        }
    }
}

void rewind() {
    auto g = approach(18, 1, 1, FlightRules::Standard);
    Rewind tape;
    g.yb = 1;
    auto r = fly(g, High, &tape);
    assert(r.crested && g.floor == 7 && g.run.scrap == 3 && !g.hasUpdraft());
    assert(tape.fork(g));
    tape.advance(g, 9);
    assert(!tape.active && g.echo.active && g.floor == 4 && g.run.scrap == 0);
    assert(!g.updraft.crest && !g.updraft.climbing);
    bool sawCrest = false;
    for (int n = 0; n < 950 && g.echo.active; ++n) {
        tape.play(g);
        sawCrest |= g.echo.active && g.echo.p.y > g.fleet[4].base.y + Game::Updraft::height;
        g.step({});
        assert(!g.updraft.crest && !g.run.scrap && !g.dead);
    }
    assert(sawCrest && !g.echo.active);
}

void routes() {
    int attempted = 0, success = 0, exits = 0;
    for (int leg : {18, 22, 24, 27, 29}) {
        for (auto preset : {FlightRules::Assist, FlightRules::Standard, FlightRules::Expert}) {
            for (int route : {0, 1, 2}) {
                int landed = 0, returned = 0;
                for (int n = 0; n < 12; ++n) {
                    auto g = approach(leg, route, 231 * n + 1, preset);
                    auto lower = g, miss = g;
                    auto high = fly(g, High);
                    ++attempted;
                    assert(high.rising && high.peak > 8);
                    if (g.floor == 7 && high.crested) {
                        ++success;
                        ++landed;
                        assert(g.run.scrap == 3 && high.peak > 15 && !g.hasUpdraft());
                        for (int j = 0; j < 8; ++j) g.step({});
                        assert(g.run.scrap == 3);
                    } else
                        assert(!g.run.scrap);
                    auto early = fly(miss, Exit);
                    assert(early.rising && !early.crested && !miss.run.scrap);
                    if (miss.floor == 6) {
                        ++exits;
                        ++returned;
                    }
                    auto low = fly(lower, Low);
                    assert(!low.rising && !low.crested && !lower.run.scrap);
                }
                // Require a genuine transfer and a recovery on each combination.
                // A fixed AI steering pattern may still miss a moving aircraft.
                assert(landed && returned);
            }
        }
    }
    printf("Updraft: %d/%d transfers, %d early returns; no automatic taxi boosts.\n",
           success, attempted, exits);
}
} // namespace

int main() {
    exclusions();
    rewind();
    routes();
}
