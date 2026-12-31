#include "flight.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game stage(int s) {
    Run run;
    run.begin(1, {});
    run.stage = s;
    Game g;
    g.stage(run, 0);
    return g;
}
void checkCrash(int kind, int idx, bool wreck) {
    Game g = stage(5);
    int hearts = g.run.hearts;
    g.floor = idx;
    g.p = g.fleet[idx].pose.p;
    Enemy e;
    e.pos = g.p;
    e.kind = kind;
    e.deck = idx;
    e.hp = 2;
    g.strike(e);
    assert(g.run.hearts == hearts - (kind == Dart ? 2 : 1));
    assert(wreck == (g.fleet[idx].wreck >= 0));
    if (wreck) {
        assert(g.floor < 0 && g.hang > 0);
        Input jump;
        jump.jump = true;
        g.step(jump);
        assert(g.velocity.y > 9 && g.floor < 0);
    }
    Game left = stage(5);
    left.floor = -1;
    e.pos = left.p + vec3(0, 0, 9);
    left.strike(e);
    assert(left.fleet[idx].wreck < 0 && left.run.hearts == 3);
}
void boarding(int s, bool jump) {
    // Trigger the normal first wave at rest, then jump on its committed
    // final pass. Use only inputs from the playable simulation.
    Game g = stage(s);
    Input i;
    i.jump = true;
    g.step(i);
    assert(g.foes[0].kind == (s == 4 ? Kite : Dart));
    for (int j = 0; j < 600 && g.foes[0].remaining() > .56f; j++)
        g.step({});
    i.board = true;
    g.step(i);
    i.jump = false;
    for (int j = 0; j < 90 && g.ride < 0; j++)
        g.step(i);
    assert(g.ride >= 0 && g.run.rides == 1 && g.extra);
    for (int j = 0; j < 41; j++)
        g.step({});
    if (jump) {
        i.jump = true;
        g.step(i);
        assert(g.ride == -1 && g.velocity.y > 10);
    } else {
        for (int j = 0; j < 350 && !g.dead && g.floor < 0; j++)
            g.step({});
        assert(g.floor == 1 && g.last == 1 && !g.dead);
    }
}

// Fly a real wave with only the player's keyboard and mouse controls.
// All three attack types must be catchable on a committed approach.
void snatch(int which) {
    Game g = stage(which);
    g.run.loaded = false;
    Input input;
    input.jump = true;
    g.step(input);
    for (int j = 0; j < 600 && g.foes[0].remaining() > .56f; ++j)
        g.step({});
    input.grab = true;
    g.step(input);
    input.jump = false;
    for (int j = 0; j < 96 && g.ride < 0; ++j)
        g.step(input);
    assert(g.clinging && g.ride == 0 && !g.dead);
    for (int j = 0; j < 24; j++)
        g.step(input);
    assert(g.clinging && g.ride == 0 && g.p.y < g.foes[0].pos.y);
    int hearts = g.run.hearts;
    if (which == 3) {
        input.fire = true;
        g.step(input);
        assert(g.run.loaded && !g.run.scrap && g.reloadFX > 0 && g.lootAmount == 3);
        assert(g.run.kills == 1 && g.run.drones == 1 && g.run.cash == 0);
        assert(g.flags & Kill);
    } else {
        input.grab = which == 5;
        input.jump = which == 5;
        g.step(input);
        assert(g.run.rides == 1 && !g.run.loaded && !g.run.scrap);
    }
    assert(!g.clinging && g.ride < 0 && !g.foes[0].hp);
    assert(g.run.hearts == hearts && g.velocity.y > 10 && (g.flags & Leap));
}

void rockets() {
    Input f;
    f.rocket = true;
    // The launcher is usable before the starting gun arrives.
    auto g = stage(1);
    g.pitch = -1.38f;
    g.step(f);
    for (int j = 0; j < 8 && g.rocket.active; ++j)
        g.step({});
    assert(!g.run.loaded && !g.rocket.active && g.blastFX > 0 && !g.weapon);
    assert(g.started && g.floor < 0 && g.velocity.y > 12 && (g.flags & Leap));
    auto air = stage(1);
    air.pitch = .15f;
    air.run.scrap = 4;
    air.step(f);
    assert(air.run.loaded && air.run.scrap == 1 && air.reloadFX > 0 && air.rocket.active);
    for (int j = 0; j < 17; ++j)
        air.step({});
    assert(air.rocket.count > 12);
    air.step(f);
    assert(!air.rocket.active && air.blastFX > 0 && air.run.loaded && air.run.scrap == 1);
    // Two targets in the blast settle a single contract and leave two cores.
    Game blast = stage(3);
    blast.trigger = 8;
    blast.yaw = blast.pitch = 0;
    for (float side : {-1.f, 1.f}) {
        blast.spawn(Hornet, side, 2.4f);
        auto &e = blast.foes[side < 0 ? 0 : 1];
        e.pos = e.start = blast.p + vec3(side, .99f, -19.f);
    }
    blast.step(f);
    assert(blast.rocket.active && blast.rocket.target >= 0 && !blast.run.loaded);
    for (int j = 0; j < 90 && blast.rocket.active; ++j)
        blast.step({});
    assert(!blast.rocket.active && blast.run.kills == 2 && blast.run.drones == 2);
    assert(blast.run.scrap == 0 && blast.nextPart == 2);
    assert(blast.run.cash == blast.run.bounty(Run::Mission));
    for (int j = 0; j < 460; ++j)
        blast.step({});
    assert(blast.parts[0].age >= 3.f && !blast.run.scrap);
    assert(blast.run.cash == blast.run.bounty(Run::Mission));
}

void recover() {
    auto g = stage(4);
    g.trigger = 8;
    g.run.loaded = false;
    g.spawn(Kite, 1.f, 2.f);
    g.foes[0].pos = g.p + vec3(0, 1.6f, -3.f);
    Input i;
    i.pulse = true;
    g.step(i);
    assert(!g.run.scrap && !g.run.cash && g.nextPart == 1);
    // Standing over a wreck or merely jumping past should not pay anything.
    i.pulse = false;
    i.grab = true;
    g.step(i);
    assert(!g.run.scrap);
    i.grab = false;
    i.jump = true;
    g.step(i);
    assert(!g.run.scrap && g.recoverable(g.parts[0]));
    Game bonus = g;
    i.grab = true;
    i.jump = false;
    g.step(i);
    assert(g.run.scrap == 2 && !g.run.loaded && !g.run.cash);
    for (int j = 0; j < 48; ++j)
        g.step(i);
    assert(g.run.scrap == 2 && !g.run.loaded);
    bonus.run.upgrades |= 1 << Bloodhound;
    bonus.step(i);
    assert(!bonus.run.scrap && bonus.run.loaded && bonus.reloadFX > 0);
    assert(bonus.lootAmount == 3 && !bonus.run.cash);
}
} // namespace
int main() {
    snatch(3);
    snatch(4);
    snatch(5);
    rockets();
    recover();
    checkCrash(Hornet, 0, false);
    checkCrash(Hornet, 2, true);
    checkCrash(Kite, 3, true);
    checkCrash(Kite, 0, false);
    checkCrash(Dart, 0, true);
    checkCrash(Dart, 5, true);
    checkCrash(Dart, 9, false);
    boarding(4, false);
    boarding(5, false);
    boarding(4, true);
    boarding(5, true);
    for (int i = 1; i <= 2; i++) {
        auto g = stage(i);
        for (int j = 0; j < 500; j++) {
            Input input;
            input.jump = j == 0;
            g.step(input);
        }
        assert(g.wave == 0 && !g.dead);
    }
    for (int gun = 1; gun <= 3; gun++) {
        auto g = stage(4);
        g.weapon = gun;
        g.spawn(Kite, 1, 2.4f);
        g.foes[0].pos = g.p + vec3(0, 1.59f, 0) + g.sight() * 9.f;
        Input fire;
        fire.fire = true;
        g.step(fire);
        assert((g.flags & Fire) && g.cool > 0 && g.shotFX > 0);
        if (gun > 1)
            assert(g.run.kills == 1);
        else
            assert(g.foes[0].hp == 3);
    }
    auto g = stage(4);
    g.spawn(Hornet, 1, 2.4f);
    g.foes[0].pos = g.p + vec3(0, 0, -12);
    Input emp;
    emp.pulse = true;
    g.step(emp);
    assert(g.run.kills == 1 && g.pulseCD > 0);
    g.step(emp);
    assert(!(g.flags & Pulse));
    g.run.saves = 1;
    g.p.y = -50;
    g.floor = -1;
    g.step({});
    assert(!g.dead && g.run.saves == 0 && g.floor == 0);
    g.p.y = -50;
    g.floor = -1;
    g.step({});
    assert(g.dead);
    auto j = stage(1);
    j.run.upgrades |= 1 << JumpJets;
    Input leap;
    leap.jump = true;
    j.step(leap);
    for (int k = 0; k < 69; k++)
        j.step({});
    j.step(leap);
    assert(j.velocity.y > 8 && j.kicked);
    j.step(leap);
    assert(!(j.flags & Spring));
    auto end = stage(1);
    end.floor = end.last = 9;
    end.p = end.fleet.back().pose.world({0, 0, 4});
    end.step({});
    assert(!end.won);
    end.p = end.fleet.back().pose.world({0, 0, 1.43f});
    end.step({});
    assert(end.won);
    for (int n = 0; n < 128; n++) {
        Run r;
        r.begin(n, {});
        for (int k = 1; k <= stages; k++) {
            r.stage = k;
            r.deliver(10, 11, 3);
            r.cash = 100;
            for (int j = 0; j < 3; j++) {
                int id = r.offers[j];
                if (id < 0)
                    continue;
                assert(id < Count);
                assert(r.buy(j) && !r.buy(j));
            }
            assert(r.buy(3) && r.buy(3) && !r.buy(3));
        }
        assert(r.book.convoys == 1 && r.book.bestStage == 6);
    }
    Run profile;
    profile.begin(7, {24, 1, 6});
    assert(profile.saves == 1 && profile.capacity == 4 && profile.scrap == 2);
    puts("Grabbing, RPG, salvage, boarding, damage, gear, shop and extraction passed");
}
