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

static void arm(Game &g, vec3 point) {
    g.trigger = 99;
    g.echo.active = true;
    g.echo.p = point;
    g.echo.age = .63f;
    g.echo.remaining = 1.34f;
}

static void pulseChoice() {
    const Input chord{.pulse = true, .ignite = true};
    for (int kind : {Kite, Hornet, Winch, Mortar, Harrier, Dart, Gunship, Scythe, Relay, Splitter}) {
        auto g = leg();
        arm(g, g.p + vec3(0, 0, -29));
        auto *e = g.spawn(kind, 1, 3.f);
        assert(e);
        e->start = e->pos = g.echo.p + vec3(0, 1.15f, -3);
        e->locked = true;
        auto &local = *g.spawn(Kite, 1, 3.f);
        local.pos = g.p + vec3(0, 0, -13); // in both spheres
        auto stock = g;
        stock.combat({.pulse = true});
        assert(stock.echo.active && stock.pulseCD > 0 && !stock.foes[0].stagger);
        auto wallet = g.run;
        g.echo.fired = true;
        g.echo.end = g.echo.p + vec3(0, 1.3f, -50);
        g.echoTick(g.p, chord);
        g.combat(chord);
        assert(g.pulseCD == stock.pulseCD && !g.echo.active && g.echo.pulsed && !g.echo.fired);
        assert(local.hp == stock.foes[1].hp && local.hp == local.plating() - 4);
        assert(e->hp == e->plating() && e->stagger > 1.f && !e->locked && !e->muzzle);
        assert(wallet.scrap == g.run.scrap && wallet.kills == g.run.kills && wallet.cash == g.run.cash);
        for (int t = 0; t < 80; ++t) {
            g.step(chord);
            assert(!(g.flags & Pulse) && !g.echo.active);
        }
        assert(!g.echo.pulsed && g.pulseCD > 4);
    }
    // Stacked gear still uses the local one-shot cooldown and lens.
    auto g = leg();
    g.run.upgrades |= 1 << Capacitor;
    g.run.upgrades |= 1 << Run::rankShift(PulseLens);
    g.run.perks |= 1 << bko::Relay;
    g.run.kit = Run::BroadPulse;
    arm(g, g.p + vec3(0, 0, -39));
    for (float offset : {45.f, 47.f}) {
        auto &e = *g.spawn(Hornet, 1, 3);
        e.pos = e.start = g.echo.p + vec3(0, 1.15f, -offset);
    }
    g.combat(chord);
    assert(g.pulseCD == 2 && g.foes[0].stagger > 1 && g.foes[1].stagger == 0);
    puts("EMP: same local hit and cooldown, 10 nonlethal disruptions, one debit, no loot, upgraded range.");
}

static void pulseGates() {
    auto g = leg();
    arm(g, g.p + vec3(0, 0, -29));
    assert(g.canPulseEcho());
    for (int j = 0; j < 16; ++j) {
        auto w = g;
        switch (j) {
        case 0: w.rules.peaceful = true; break;
        case 1: w.racing = true; break;
        case 2: w.linked = true; break;
        case 3: w.convoy.active = true; break;
        case 4: w.run.fixedLoadout = true; break;
        case 5: w.run.stage = 5; break;
        case 6: w.mantle = 1; break;
        case 7: w.echo.age = .05f; break;
        case 8: w.echo.remaining = .1f; break;
        case 9: w.echo.p = w.p + vec3(0, 0, 5.9f); break;
        case 10: w.echo.p = w.p + vec3(0, 0, 43); break;
        case 11: w.echo.stepped = true; break;
        case 12: w.pulseCD = .5f; break;
        case 13: w.dead = true; break;
        case 14: w.echo.active = false; break;
        case 15: w.shop = true; break;
        }
        assert(!w.canPulseEcho());
        w.combat({.pulse = true, .ignite = true});
        assert(!w.echo.pulsed);
        if (j == 9)
            assert(w.echo.active && (w.flags & Pulse));
    }
    auto &boss = *g.spawn(Cathedral, 1, 3);
    auto &shield = *g.spawn(Relay, 1, 3);
    auto &wreck = *g.spawn(Gunship, 1, 3);
    auto &hijacked = *g.spawn(Gunship, 1, 3);
    auto &approach = *g.spawn(Dart, 1, 3);
    boss.pos = shield.pos = wreck.pos = hijacked.pos = approach.pos = g.echo.p;
    shield.boarded = true;
    wreck.pilot = 0;
    hijacked.stolen = true;
    approach.arrival = 1;
    g.pulseEcho();
    for (auto *e : {&boss, &shield, &wreck, &hijacked, &approach})
        assert(!e->stagger);
    assert(!g.bossDown && !g.run.kills);
    puts("EMP: no use on overlapping runners, expired or spent jumps, protected modes, cooldown or early "
         "legs.");
}

static void counters() {
    const Input chord{.pulse = true, .ignite = true};
    auto g = leg(12);
    g.rules = FlightRules::preset(FlightRules::Expert);
    arm(g, g.p + vec3(0, 0, -28));
    auto &ace = *g.spawn(Harrier, 1, 3.48f);
    ace.pos = ace.start = g.echo.p + vec3(0, 1, 0);
    ace.age = 3.46f;
    ace.pattern = Enemy::FollowUp;
    ace.locked = true;
    ace.aim = g.p + vec3(0, .97f, 0);
    auto alone = g;
    int shots = 0, interrupted = 0;
    for (int j = 0; j < 340; ++j) {
        if (j < 15) {
            alone.step({.pulse = j == 0});
            shots += bool(alone.flags & Volley);
        }
        g.step(j ? Input{} : chord);
        interrupted += bool(g.flags & Volley);
    }
    assert(shots == 1 && !interrupted && !g.run.kills && !g.run.scrap && !g.dead);
    g = leg(12);
    arm(g, g.p + vec3(0, 0, -28));
    auto &m = *g.spawn(Mortar, 1, 5);
    m.pos = m.shot = m.start = g.p + vec3(0, 12, -60);
    m.aim = g.p + vec3(0, .9f, 0);
    m.locked = true;
    m.age = 3.f;
    m.pattern = Enemy::Fuse;
    m.volley = .52f;
    alone = g;
    for (int j = 0; j < 90; ++j) {
        alone.step({.pulse = j == 0});
        g.step(j ? Input{} : chord);
    }
    assert(g.run.hearts > alone.run.hearts && !m.stagger && !m.locked && m.hp == m.plating());
    assert(!g.run.kills && !g.run.scrap && m.pattern == Enemy::Ordinary);
    g = leg(12);
    arm(g, g.p + vec3(0, 0, -28));
    auto &wave = *g.spawn(Mortar, 1, 5);
    wave.pos = wave.shot = wave.start = g.p + vec3(0, 12, -60);
    wave.aim = g.echo.p;
    wave.pattern = Enemy::Pressure;
    g.combat(chord);
    assert(wave.pattern == Enemy::Ordinary && !wave.stagger);
    puts("EMP: one committed Harrier follow-up canceled, actual inbound mortar intercepted away from its "
         "hull.");
}

static void pulseTape() {
    auto g = leg();
    Rewind r;
    for (int t = 0; t < 636; ++t)
        tick(g, r, {.f = t >= 346 ? 1.f : 0.f, .jump = t == 452, .hold = t >= 452});
    assert(r.fork(g));
    finish(g, r);
    for (int t = 0; t < 289; ++t)
        tick(g, r, {.f = t < 8 ? 1.f : 0.f});
    assert(g.canPulseEcho() && g.echoUsed);
    // Stock seed 1 puts an approaching Brood outside the local pulse.
    // Replaying the same tick with the chord catches it by the old wing.
    const auto &brood = g.foes[0];
    assert(brood.kind == Splitter && brood.hp > 0 && !brood.stagger);
    assert(glm::distance(brood.pos, g.p) > g.pulseRange());
    auto stock = g;
    auto tape = r;
    tick(stock, tape, {.pulse = true});
    assert(stock.echo.active && !stock.foes[0].stagger);
    const auto path = g.echo.p;
    const auto wallet = g.run;
    tick(g, r, {.pulse = true, .ignite = true});
    assert(g.echo.pulsed && !g.echo.active && !r.canFork(g));
    assert(glm::distance(path, g.echo.p) < 2);
    assert(brood.stagger > 1 && brood.hp == stock.foes[0].hp && g.pulseCD == stock.pulseCD);
    for (int t = 0; t < 162; ++t) {
        tick(g, r);
        assert(!g.echo.active && !g.echo.fired && !(g.flags & Pulse));
    }
    assert(g.run.lives == wallet.lives && g.run.scrap == wallet.scrap && !g.echo.pulsed);
    g.dead = true;
    r.start(g);
    finish(g, r);
    assert(g.echoUsed && !g.echo.pulsed && !r.canFork(g));
    for (int j = 0; j < 250; ++j) {
        tick(g, r);
        assert(!g.echo.pulsed && !g.echo.fired && !(g.flags & Pulse));
    }
    puts("EMP: real campaign rewind can spend the runner, never replay a discharge or duplicate loot.");
}

// Pause and change the rewind allowance while the take is still playing.
static void changeAllowance() {
    for (bool voluntary : {false, true}) {
        auto g = leg();
        Rewind r;
        g.rules.rewinds = 5;
        g.run.setRewinds(5);
        --g.run.lives; // already used one earlier this sector
        g.started = true;
        g.trigger = 99;
        for (int j = 0; j < 570; ++j)
            tick(g,r);
        if (voluntary)
            assert(r.fork(g));
        else
            r.start(g);
        r.advance(g, .1f);
        const int spent = voluntary ? 1 : 2;
        for (int allowance : {1, 0, 3, 5, 0}) {
            g.rules.rewinds = allowance;
            g.run.setRewinds(allowance);
            r.advance(g, .06f);
            assert(r.active && g.run.rewindLimit == allowance);
            assert(g.run.lives == max(0, allowance - spent));
            assert(g.run.excessSpent == max(0, spent - allowance));
        }
        finish(g,r);
        assert(!g.run.lives && g.run.excessSpent == spent);
        g.run.setRewinds(5);
        assert(g.run.lives == 5 - spent && g.echoUsed == voluntary);
    }
    puts("PASS pause-menu rewind changes preserve every spent life across both echo paths.");
}

static void interruptedTape() {
    auto g = leg();
    Rewind r;
    g.started = true;
    g.trigger = 99;
    for (int j = 0; j < 570; ++j)
        tick(g,r);
    assert(r.canFork(g));
    g.rules.rewinds = 0;
    g.run.setRewinds(0);
    for (int j = 0; j < 1152; ++j)
        tick(g,r);
    g.rules.rewinds = 2;
    g.run.setRewinds(2);
    // Eight seconds without recording. No take from the old timeline
    // can still count as a recent foothold, even on the first input.
    assert(!r.fork(g));
    const auto enabledAt = g.time;
    for (int j = 0; j < 180; ++j)
        tick(g,r);
    assert(r.fork(g));
    finish(g,r);
    assert(g.time >= enabledAt && g.echo.active);
    g.rules.rewinds = 0;
    g.run.setRewinds(0);
    for (int j = 0; j < 20; ++j)
        tick(g,r);
    assert(g.echo.active && g.echo.age > 0);
    // Re-enabling in mid-fall must not put every remaining life back
    // into the same fatal state.
    g.rules.rewinds = 2;
    g.run.setRewinds(2);
    g.floor = -1;
    g.p.y -= 50;
    tick(g,r);
    assert(g.dead);
    r.start(g);
    finish(g,r);
    assert(!g.dead && !g.echo.active && g.run.lives == 1 && Rewind::safe(g));
    puts("PASS no old footing after a recording gap, active replay unaffected, safe midair restart.");
}

int main() {
    interruptedTape();
    changeAllowance();
    pulseChoice();
    pulseGates();
    counters();
    pulseTape();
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
