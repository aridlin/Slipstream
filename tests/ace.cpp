// The same ticks drive attacks, rewind snapshots and spatial warnings.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

static Game leg(int kind, int side = 1) {
    Run run;
    run.begin(1, {});
    run.stage = 12;
    Game g;
    g.rules = FlightRules::preset(FlightRules::Expert);
    g.stage(run, 0);
    g.trigger = 99;
    auto *e = g.spawn(kind, side, 4.f);
    assert(e == &g.foes[0]);
    return g;
}

// Step off the fuselage onto a wing. All dodges use ordinary inputs.
static int run(int kind, int walk, bool jump, bool pulse = false) {
    auto g = leg(kind);
    auto &e = g.foes[0];
    Incoming bus;
    int lock = -1, wave = -1, lost = 0, shots = 0;
    for (int t = 0; t < 423; ++t) {
        Input i{};
        if (t < 53)
            i.f = 1;
        if (lock >= 0 && t <= lock + abs(walk)) {
            if (kind == Harrier)
                i.x = walk < 0 ? -1 : 1;
            else
                i.f = 1;
        }
        if (wave >= 0 && t == wave + 1) {
            i.jump = jump;
            i.pulse = pulse;
        }
        g.step(i);
        bus.step(g);
        if (lock < 0 && e.locked)
            lock = t;
        if (wave < 0 && e.pattern == Enemy::Pressure)
            wave = t;
        if (g.flags & Impact) {
            assert(!lost);
            lost = t;
        }
        if (g.flags & Volley)
            ++shots;
        assert(!g.dead);
    }
    printf("Kind %d, run %d, jump %d, EMP %d: lock %d, wave %d, shots %d, warnings %u, damage %d\n", kind,
           walk, jump, pulse, lock, wave, shots, bus.count, lost);
    if (walk)
        assert(bus.count == 2);
    if (kind == Harrier)
        assert(shots == (walk ? 2 : 1));
    else if (walk)
        assert(wave > lock && (!pulse || e.stagger > 0));
    return lost;
}

static void tick(Game &g) {
    g.p += wind * timestep;
    g.time += timestep;
    g.flags = 0;
    g.combat({});
}

static void altitudes() {
    // Capture a shot mid-air. Only runners at the marked altitude touch the wave.
    Game g = leg(Mortar);
    g.floor = -1;
    g.p.y += 26;
    auto &e = g.foes[0];
    for (int j = 0; j < 210 && !e.locked; ++j)
        tick(g);
    assert(e.pattern == Enemy::Fuse);
    g.p.x = e.aim.x + 6.5f;
    g.p.y = e.aim.y - .9f;
    for (int j = 0; j < 140 && e.locked; ++j)
        tick(g);
    assert(e.pattern == Enemy::Pressure);
    auto pass = [&](float y, bool dash) {
        Game replay = g;
        replay.p.y = e.aim.y + y;
        int lost = 0;
        for (int t = 1; t <= 140; ++t) {
            if (dash && t == 55)
                replay.dashLeft = .185f;
            tick(replay);
            if (replay.flags & Impact)
                lost = t;
        }
        return lost;
    };
    int hit = pass(-.9f, false);
    assert(hit > 42 && hit == pass(-.9f, false));
    assert(!pass(1.3f, false) && !pass(-3.4f, false) && !pass(-.9f, true));
    printf("Airborne lock: contact tick %d. Upper and lower clearance, dash and snapshot replay passed.\n",
           hit);
}

static void gates() {
    Game g = leg(Harrier);
    for (auto preset : {FlightRules::Standard, FlightRules::Assist, FlightRules::Peaceful}) {
        g.rules = FlightRules::preset(preset);
        for (int route : {0, 1, 2}) {
            g.difficulty = route;
            assert(!g.advancedAttacks());
        }
    }
    g.rules = FlightRules::preset(FlightRules::Expert);
    assert(g.advancedAttacks());
    for (bool *disabled : {&g.linked, &g.racing, &g.convoy.active, &g.shop}) {
        *disabled = true;
        assert(!g.advancedAttacks());
        *disabled = false;
    }
    g.rules.attackPct = 50;
    assert(g.advancedAttacks());
    g.rules.enemiesPct = 100;
    assert(!g.advancedAttacks());
}
int main() {
    gates();
    altitudes();
    assert(run(Harrier, 0, false));
    assert(!run(Harrier, -40, false));
    assert(run(Harrier, 40, false));
    assert(run(Mortar, 0, false));
    assert(run(Mortar, 50, false));
    assert(!run(Mortar, 50, true));
    assert(!run(Mortar, 50, false, true));
}
