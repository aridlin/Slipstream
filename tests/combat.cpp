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
} // namespace
int main() {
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
            r.scrap = 100;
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
    assert(profile.saves == 1 && profile.capacity == 4 && profile.scrap == 3);
    puts("Mounting, deck damage, combat, gear, shop and extraction passed");
}
