#include "rewind.hpp"
#include <cassert>
#include <cstdio>

static Game leg(int stage = 6, int route = 0) {
    Run r;
    r.begin(1, {});
    r.stage = stage;
    Game g;
    g.stage(r, route);
    return g;
}

static void tick(Game &g, Rewind &r, Input input = {}) {
    r.record(g);
    r.play(g);
    g.step(input);
}
static void finish(Game &g, Rewind &r) {
    while (r.active) {
        assert(!g.echo.active);
        r.advance(g, .04f);
    }
    assert(g.floor >= 0);
}

static void live(int route, int samples, bool byChoice) {
    auto g = leg(6, route);
    Rewind r;
    std::vector<vec3> position;
    std::vector<int> fire;
    int lives = g.run.lives;
    for (int j = 0; j < samples; ++j) {
        position.push_back(g.p);
        Input i;
        i.fire = i.leftPress = j == samples-170 || j == samples-69;
        tick(g,r,i);
        if (g.echoRange > 0) fire.push_back(j);
        assert(!g.dead && !g.won);
    }
    position.push_back(g.p);
    assert(fire.size() == 2);
    assert(g.floor >= 0);
    int wallet = g.run.scrap;
    if (byChoice) {
        assert(r.fork(g));
        assert(!r.fork(g));
    } else {
        g.dead = true;
        r.start(g);
    }
    const int steps = int(r.take.size()) - 1;
    assert(steps >= 430 && steps <= 435);
    finish(g, r);
    assert(g.echo.active && g.echo.age == 0 && g.echoUsed == byChoice);
    assert(g.run.lives == lives - !byChoice && (!byChoice || g.yb <= .5f));
    assert(!r.fork(g));
    int actual = 0;
    bool jumped = false;
    for (int j=0; j<steps; ++j) {
        Input i;
        i.jump = j == 17;
        i.hold = j >= 17;
        tick(g, r, i);
        assert(g.echo.active && !g.dead);
        assert(glm::distance(g.echo.p,position[samples-steps+j+1]) < .001f);
        if (g.echo.fired) {
            assert(actual < 2 && fire[actual++] == samples-steps+j);
            assert(!(g.flags & Fire));
        }
        if (!jumped && g.echo.stepped) {
            assert(g.velocity.y >= 11 && g.charged && (g.flags & Leap));
            jumped = true;
        }
    }
    assert(actual == 2);
    assert(jumped);
    tick(g,r);
    assert(!g.echo.active && !g.echo.fired && g.run.scrap == wallet);
    if (byChoice) {
        g.yb = 1;
        assert(!r.fork(g));
        r.start(g);
        finish(g,r);
        assert(g.echoUsed);
        for (int i=0; i<435; ++i) {
            tick(g,r);
            assert(!g.echo.fired); // a previous echo never writes onto a new reel
        }
    }
    printf("Route %d, %d ticks, %s: %d echo frames, 2 repeated shots, one live spring.\n", route,samples,
           byChoice ? "intentional" : "automatic",steps);
}

// A failed take, then a different jump off its shoulders to the second
// aircraft. A runner applying the very same controls alone misses both.
static void crossing() {
    auto g = leg();
    Rewind r;
    for (int j=0; j<293; ++j) {
        Input i;
        i.f = 1;
        i.jump = j == 59;
        tick(g,r,i);
    }
    assert(g.floor < 0 && !g.dead && g.last == 0 && r.fork(g));
    finish(g,r);
    auto alone = g;
    alone.echo = {};
    int spring = -1, landing = -1;
    for (int j=0; j<650; ++j) {
        Input i;
        i.f = j < 470;
        i.jump = j == 12;
        i.hold = j >= 12 && j < 400;
        tick(g,r,i);
        if (!alone.dead) alone.step(i);
        assert(!g.dead && g.floor != 1 && alone.last == 0);
        if (spring < 0 && g.echo.stepped) spring = j;
        if (landing < 0 && g.floor == 2) landing = j;
    }
    assert(alone.dead && spring > 170 && landing > spring && g.floor == 2);
    printf("Flight 6, seed 1: jumped off echo at %d, deck 2 at %d, still on deck at 649. No-echo control fell.\n",spring,landing);
}

int main() {
    crossing();
    for (int route=0; route<3; ++route) {
        live(route, 624, true);
        live(route, 933, false);
    }
    auto g = leg();
    Rewind r;
    for (int i=0; i<230; ++i) tick(g,r);
    g.started = true;
    g.yb = .49f;
    assert(!r.fork(g));
    g.yb = 1;
    for (int i=0; i<6; i++) {
        auto other = g;
        switch (i) {
        case 0: other.linked = true; break;
        case 1: other.racing = true; break;
        case 2: other.convoy.active = true; break;
        case 3: other.rules.peaceful = true; break;
        case 4: other.run.stage = 5; break;
        case 5: other.run.lives = 0; break;
        }
        assert(!r.fork(other));
    }
    g.rules.peaceful = true;
    r.start(g);
    finish(g,r);
    assert(!g.echo.active);
    g = leg();
    g.echo.active = true;
    g.echo.p = g.p + vec3(9,8,0);
    g.echo.age = .35f;
    auto *hornet = g.spawn(Hornet, 1, .7f);
    assert(hornet);
    g.step({});
    assert(hornet->locked && hornet->deck == -1);
    assert(abs(hornet->aim.x - g.echo.p.x) < .02f);
    auto *gun = g.spawn(Harrier, -1, 4.f);
    assert(gun);
    gun->age = 1.62f;
    g.step({});
    assert(gun->locked && abs(gun->aim.x - g.echo.p.x) < .02f);
    hornet->pos = g.echo.p + vec3(0,1.3f,-6);
    hornet->hp = 2;
    g.echo.fired = true;
    g.echo.end = g.echo.p + vec3(0,1.3f,-80);
    int kills = g.run.kills, scrap = g.run.scrap;
    g.echoTick(g.p, {});
    assert(hornet->hp == 1 && hornet->stagger > 0);
    g.echo.end = g.echo.p + vec3(0,1.3f,-80);
    g.echoTick(g.p, {});
    assert(hornet->hp == 1 && g.run.kills == kills && g.run.scrap == scrap);
    puts("Two diverted locks, nonlethal hits, loot isolation, protected modes and charge checks passed");
}
