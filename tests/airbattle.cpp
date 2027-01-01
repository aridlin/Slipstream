#include "airbattle.hpp"
#include <cassert>
#include <cstdio>

static Game route(unsigned seed, int d, FlightRules::Preset preset = FlightRules::Standard) {
    Game g;
    g.rules = FlightRules::preset(preset);
    Run run;
    run.begin(seed, {});
    run.stage = 25;
    g.stage(run, d);
    // Keep these precise jump fixtures free of combat knockback. The campaign
    // suite runs the regular route with the full encounter director.
    g.trigger = int(g.fleet.size());
    return g;
}

static void fromApproach(Game &g) {
    g.floor = g.last = 4;
    g.p = g.fleet[4].pose.p;
    g.started = true;
}

static void transfer(int d) {
    Game g = route(1, d);
    fromApproach(g);
    float side = airbattle::side(g, 1);
    bool boarded = false, sprang = false;
    for (int n = 0; n < 860; ++n) {
        Input i;
        if (n >= 254 && n < 400) {
            i.f = .68f;
            i.x = side * .76f;
            i.jump = n == 257;
            i.dash = n == 299;
        } else if (n >= 605) {
            i.jump = n == 605;
            i.f = !d ? .3f : -.2f;
            i.x = -side;
            if (n > 693) {
                i.f = clamp(.17f * (g.p.z - g.fleet[7].pose.p.z), -1.f, 1.f);
                i.x = clamp(.17f * (g.fleet[7].pose.p.x - g.p.x), -1.f, 1.f);
            }
        }
        g.step(i);
        if (g.section >= 0) {
            assert(g.floor == 5 && airbattle::ferry(g.sections[g.section]));
            boarded = true;
        }
        if (boarded && (g.flags & Spring) && (g.flags & Leap))
            sprang = true;
        if (g.floor == 7)
            break;
    }
    assert(boarded && sprang && g.floor == 7 && !g.dead);
}

// Conservatively envelope the traffic around the deck itself. Even at
// missile release the high pass must clear the helicopter's rotor disk.
static void clearance(const Game &g) {
    for (int pass = 0; pass < 5; ++pass) {
        const float side = airbattle::side(g, pass);
        const auto origin = g.fleet[airbattle::station(g, pass)].base;
        for (int id = 0; id < airbattle::count(pass); ++id) {
            for (float t = 0; t < 5.f; t += 4 * timestep) {
                float radius = 7.f * airbattle::scale(pass, id, t);
                if (radius < .01f)
                    continue;
                auto p = origin + airbattle::offset(pass, id, t, side);
                for (auto &deck : g.fleet) {
                    const auto d = p - deck.base;
                    if (abs(d.z) > 40 || abs(d.x) > 45)
                        continue;
                    bool bay = deck.style == 5;
                    float x = deck.heli() ? 10 : deck.compact() ? 3 : bay ? 24 : 16;
                    float z = deck.heli() ? 10 : deck.compact() ? 3 : bay ? 16 : 12;
                    float top = deck.heli() ? 14 : deck.compact() ? 1 : bay ? 11 : 6;
                    auto gap = vec3(abs(d.x) - x, max(d.y - top, -6.f - d.y), abs(d.z) - z);
                    assert(glm::length(glm::max(vec3(0), gap)) > radius);
                }
            }
        }
    }
}

static void routeIntegrity() {
    for (int d : {0, 1, 2}) {
        for (unsigned n = 0; n < 32; ++n) {
            Game g = route(n * 47 + 1, d, n % 2 ? FlightRules::Assist : FlightRules::Standard);
            clearance(g);
            const auto ships = g.fleet;
            fromApproach(g);
            int wing = 0;
            for (int i = 0; i < 860; ++i) {
                g.tick({});
                for (auto &s : g.sections) {
                    if (!s.landable())
                        continue;
                    assert(airbattle::ferry(s));
                    ++wing;
                    // The lane beside the sling is still a usable alternative.
                    auto local = g.fleet[6].pose.local(s.pose.p);
                    if (abs(local.z) < 6.f)
                        assert(abs(local.x) > s.half.x + 2.45f);
                }
            }
            assert(wing > 490 && g.floor == 4 && g.section < 0 && !g.dead);
            assert(ships.size() == g.fleet.size());
            for (unsigned i = 0; i < ships.size(); ++i)
                assert(ships[i].base == g.fleet[i].base && g.fleet[i].wreck < 0 && !g.fleet[i].stress);
        }
    }
}

static void gating() {
    for (int mode = 0; mode < 4; ++mode) {
        Game g = route(1, 1, mode == 0 ? FlightRules::Peaceful : FlightRules::Standard);
        if (mode == 1) g.convoy.active = true;
        if (mode == 2) g.run.stage = 24;
        if (mode == 3) g.rules.enemiesPct = 0;
        fromApproach(g);
        for (int n = 0; n < 370; ++n)
            g.tick({});
        for (float age : g.sorties)
            assert(age == 0);
        for (auto &s : g.sections)
            assert(!s.live());
    }
    Game g = route(5, 0);
    for (int n = 0; n < 144; ++n)
        g.tick({});
    assert(!g.sorties[0]);
    g.peerLive = g.linked = true;
    g.peerPos = g.fleet[4].pose.p;
    auto race = g;
    race.racing = true;
    g.tick({});
    race.tick({});
    assert(g.sorties[1] > 0 && !race.sorties[1]);
    g.peerLive = g.linked = false;
    for (int n = 0; n < 118; ++n)
        g.tick({});
    Game before = g;
    for (int j = 0; j < 220; ++j) {
        g.tick({});
        before.tick({});
    }
    assert(before.sorties == g.sorties && g.sections[0].live());
    assert(g.sections[0].pose.p == before.sections[0].pose.p);
    g.stage(g.run, 0);
    assert(!g.sorties[1] && !g.sections[0].live());
}

int main() {
    gating();
    routeIntegrity();
    for (int d : {0, 1, 2})
        transfer(d);
    puts("Flight 25 passed 96 route checks, 3 spring-wing transfers, retry and mode gates.");
}
