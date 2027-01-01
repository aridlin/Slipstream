#include "flight.hpp"
#include <cassert>
#include <cstdio>

namespace {
// Play the normal first wave. Approaching, jumping, grabbing and holding
// all run through gameplay inputs rather than injecting a mounted enemy.
Game intercept(bool underslung = false, int stage = 5) {
    Run run;
    run.begin(1, {});
    run.stage = stage;
    Game g;
    g.stage(run, 0);
    Input i;
    i.jump = true;
    g.step(i);
    const auto &foe = g.foes[0];
    assert(foe.kind == (stage == 5 ? Dart : Kite));
    for (int j = 0; j < 1450 && foe.remaining() > .56f; ++j)
        g.step({});
    i.grab = underslung;
    i.board = !underslung;
    g.step(i);
    i.jump = false;
    for (int j = 0; j < 100 && g.ride < 0; ++j) {
        float clock = g.elapsed;
        g.step(i);
        assert(abs(g.elapsed - clock - timestep) < .00001f);
    }
    assert(g.ride == 0 && g.clinging == underslung && !g.dead);
    assert(!g.run.airburst && !g.moduleFX && !g.panelOpen());
    return g;
}

void extract(bool underslung) {
    auto g = intercept(underslung);
    const float clock = g.elapsed;
    int snaps = 0, installs = 0;
    for (int j = 0; j < 320 && g.onMissile(); ++j) {
        Input i;
        i.grab = underslung && j < 24;
        i.board = j >= 24; // Give the rider time to read the prompt and switch hands.
        const bool installed = g.run.airburst;
        g.step(i);
        if (g.flags & Snap) {
            assert(g.panelOpen() && !g.run.airburst);
            ++snaps;
        }
        if (!installed && g.run.airburst) {
            assert(snaps == 1 && g.onMissile() && g.panelProgress == 1.f && g.moduleFX > 1.79f);
            assert(g.rideTime < g.rideLength && (g.flags & Contact));
            ++installs;
        }
        if (g.onMissile())
            assert(glm::distance(g.missilePanel(), g.foes[g.ride].pos) < 1.f);
    }
    assert(snaps == 1 && installs == 1 && !g.onMissile() && !g.panelOpen() && !g.panelProgress);
    assert(g.elapsed > clock + 1.7f && g.moduleFX > 0 && g.moduleFX < 1.8f);
    assert(g.run.rides == 1 && !g.run.kills && !g.run.scrap && g.run.cash == g.run.bounty(Run::Mission));
    for (int j = 0; j < 90 && g.floor < 0; ++j)
        g.step({});
    assert(g.floor == 1 && !g.dead && g.run.airburst);
    auto run = g.run;
    ++run.stage;
    g.stage(run, 0);
    assert(g.run.airburst && !g.panelProgress && !g.moduleFX);
}
} // namespace

int main() {
    extract(false);
    extract(true);
    Input pry;
    pry.board = true;

    auto g = intercept();
    for (int j = 0; j < 65; ++j)
        g.step(pry);
    float before = g.panelProgress;
    assert(before > 0 && !g.panelOpen());
    for (int j = 0; j < 8; ++j)
        g.step({});
    assert(g.panelProgress < before);
    for (int j = 0; !g.panelOpen() && j < 130; ++j)
        g.step(pry);
    assert(g.panelOpen());
    for (int j = 0; j < 8; ++j)
        g.step({});
    assert(g.panelOpen() && g.panelProgress == Game::panelLatchPoint && !g.run.airburst);
    auto early = g;
    Input eject;
    eject.jump = true;
    early.step(eject);
    assert(!early.onMissile() && !early.run.airburst && !early.panelProgress && early.velocity.y > 10);
    for (int j = 0; j < 95 && !g.run.airburst; ++j)
        g.step(pry);
    assert(g.run.airburst); // Continuing the original timeline is still possible.

    auto late = intercept();
    while (late.onMissile() && late.rideTime < late.rideLength - .95f)
        late.step({});
    bool opened = false;
    for (int j = 0; j < 160 && late.onMissile(); ++j) {
        late.step(pry);
        opened |= late.panelOpen();
    }
    assert(opened && !late.onMissile() && !late.run.airburst && !late.moduleFX);

    auto kite = intercept(false, 4);
    for (int j = 0; j < 320 && kite.ride >= 0; ++j)
        kite.step(pry);
    assert(!kite.run.airburst && !kite.panelProgress && !kite.moduleFX);
    std::puts("Missile boarding, underslung handoff, panel latch, module, timeout, jump and Kite isolation passed");
}
