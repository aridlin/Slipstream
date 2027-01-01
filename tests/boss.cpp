#include "flight.hpp"
#include "siegetest.inc"
#include <cassert>
#include <cstdio>

namespace {
Game stage(int n) {
    Run run;
    run.begin(1, {});
    run.stage = n;
    Game g;
    g.stage(run, 0);
    g.trigger = 99; // Isolate each specialist from regular waves.
    return g;
}

void siphon() {
    Game g = stage(16);
    Enemy &e = *g.spawn(Relay, 1, 7);
    for (int i = 0; i < 200; ++i)
        g.step({});
    assert(!e.locked && !e.boarded && g.yb == 1);
    for (int i = 0; i < 45; ++i)
        g.step({});
    assert(e.locked && g.yb < .95f && !g.bossShielded());
    Game dash = g;
    Input evade;
    evade.dash = true;
    dash.step(evade);
    assert(dash.dashLeft > 0 && dash.yb == g.yb);
    for (int i = 0; i < 880; ++i)
        g.step({});
    assert(!e.hp && !e.locked && !g.yb && !g.run.kills && !g.dead);
}

void shell() {
    Game g = stage(17);
    Enemy &e = *g.spawn(Mortar, -1, 7);
    for (int i = 0; i < 230 && !e.locked; ++i)
        g.step({});
    assert(e.locked && e.muzzle > 0 && (g.flags & Volley));
    const int hearts = g.run.hearts;
    Game dodge = g;
    // Move after lock. The painted impact point must follow the convoy,
    // not track the runner's new position.
    Input run;
    run.f = 1;
    const vec3 mark = e.aim;
    for (int tick = 0; tick < 170; ++tick) {
        dodge.step(tick < 70 ? run : Input{});
        g.step({});
        if (tick == 90)
            assert(glm::distance(dodge.foes[0].aim, mark + wind * (91 * timestep)) < .01f);
    }
    assert(g.run.hearts == hearts - 1 && !e.locked);
    assert(dodge.run.hearts == hearts && !dodge.dead);
    for (int tick = 0; tick < 850; ++tick)
        g.step({});
    assert(!e.hp && !g.run.kills && g.run.hearts == hearts - 2 && !g.dead);
}

void shoot(Game &g, const Enemy &enemy) {
    const vec3 ray = enemy.pos - g.p - vec3(0, g.eyeHeight(), 0);
    g.yaw = atan2f(-ray.x, -ray.z);
    g.pitch = atan2f(ray.y, glm::length(vec2(ray.x, ray.z)));
    Input fire;
    fire.fire = true;
    g.step(fire);
}
void enterHold(Game &g) {
    g.floor = g.last = int(g.fleet.size()) - 1;
    g.p = g.fleet.back().pose.world({0, 0, 1});
    g.velocity = {};
    g.step({});
}
void cathedral() {
    Game g = stage(stages);
    assert(g.lockout() && !g.flagship);
    Input walk;
    walk.f = 1;
    g.step(walk);
    assert(g.flagship && g.bossShielded() && g.bossPhase == 1);
    Game early = g;
    enterHold(early);
    assert(!early.won && early.lockout());
    auto &hull = g.foes[0];
    assert(hull.kind == Cathedral && hull.hp == hull.plating());
    shoot(g, hull);
    assert((g.flags & Fire) && hull.hp == hull.plating());
    // Take out one shield plane at a time through the ordinary weapon path.
    for (int i : {1, 2}) {
        auto &wing = g.foes[i];
        assert(wing.kind == Relay && wing.hp > 0 && wing.boarded && wing.locked);
        for (int ticks = 0; ticks < 250 && wing.hp; ++ticks)
            shoot(g, wing);
        assert(!wing.hp && g.bossShielded() == (i == 1));
        assert(hull.hp == hull.plating());
    }
    assert(g.bossPhase == 2 && !g.bossShielded() && g.lockout());
    bool finalPass = false;
    for (int ticks = 0; ticks < 960 && !g.bossDown && !g.dead; ++ticks) {
        shoot(g, hull);
        finalPass |= g.bossPhase == 3 && hull.hp > 0;
    }
    assert(finalPass && !g.dead && g.bossDown && !g.lockout() && g.finaleFX > 0);
    assert(!hull.hp && g.run.kills >= 3 && g.run.drones == g.run.kills - 1);
    g.step({});
    assert(!hull.hp && !g.bossShielded());
    enterHold(g);
    assert(g.won);
}
} // namespace

int main() {
    siphon();
    shell();
    cathedral();
    int total = 0, passed = 0;
    for (int route : {0, 1, 2})
        for (unsigned seed = 1; seed <= 12; seed++)
            for (bool eject : {false, true}) {
                Game g;
                auto inspect = [](const char *) {};
                ++total;
                bool ok = sabotageRun(g, route, seed, eject, inspect);
                if (ok)
                    ++passed;
                else
                    printf("Missed %d/%u e%d t%.2f hp%d dead%d boss%d cut%.1f ride%d floor%d aim%d last%d\n",
                           route, seed, int(eject), g.time, g.run.hearts, int(g.dead), int(g.bossDown),
                           g.breach.cut, g.ride, g.floor, g.rideGoal, g.last);
            }
    assert(passed == total);
    printf("Board, sabotage and escape %d/%d\n", passed, total);
    puts("Relay drain and dash, Mortar lock and dodge, Cathedral shields, phases and extraction passed");
}
