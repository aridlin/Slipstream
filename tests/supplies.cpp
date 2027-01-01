#include "flight.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

static void stockTest() {
    std::set<int> seen;
    std::set<std::array<int, 3>> hands;
    for (unsigned seed = 0; seed < 256; ++seed) {
        std::set<std::string> holds;
        for (int stop = 2; stop < stages; stop += 2) {
            for (int condition = 0; condition < 16; condition++) {
                Run r;
                r.begin(seed, {});
                r.stage = stop;
                r.cash = 14;
                r.hearts = condition % 3 + 1;
                r.saves = condition & 1;
                r.lives = (condition / 3) % 3;
                r.loaded = condition & 8;
                if (!condition)
                    assert(holds.emplace(r.holdName()).second);
                auto ids = r.supplyChoices();
                hands.insert(ids);
                assert(ids[0] != ids[1] && ids[1] != ids[2] && ids[0] != ids[2]);
                assert(!r.takeSupply(-1) && !r.takeSupply(3));
                assert(r.suggestSupply() >= 0 && r.suggestSupply() < 3);
                assert(ids[r.suggestSupply()] != Run::BloodPrice);
                for (int k = 0; k < 3; k++) {
                    auto id = ids[k];
                    assert(id > 0 && id < Run::KitCount);
                    assert(Run::kits[id].icon >= 0 && Run::kits[id].icon < Count + 4);
                    seen.insert(id);
                    auto next = r;
                    next.tender += 9;
                    next.cash += 1;
                    assert(next.supplyChoices() == ids);
                    assert(next.takeSupply(k) && next.cash == 15);
                    assert(next.hearts > 0 && next.hearts <= next.capacity && next.lives <= 2 &&
                           next.saves <= 1);
                    if (id >= Run::FirstTrial)
                        assert(next.kit == id);
                    else
                        assert(r.hearts != next.hearts || r.lives != next.lives || r.saves != next.saves ||
                               r.shields != next.shields || r.scrap != next.scrap || r.loaded != next.loaded);
                    next.stage++;
                    assert(!next.takeSupply(k));
                    next.deliver(45, 30, 0);
                    assert(!next.kit);
                }
            }
        }
        assert(holds.size() == 14);
    }
    assert(seen.size() == Run::KitCount - 1 && hands.size() > 100);
    std::printf("Supply holds: 256 routes, 14 distinct shipments each, %zu loadouts, %zu rewards\n",
                hands.size(), seen.size());
}

static void tapeLimit() {
    int offered = 0;
    for (unsigned seed = 0; seed < 64; ++seed) {
        for (int spent = 1; spent <= 5; ++spent) {
            Run r;
            r.begin(seed, {});
            r.stage = 2;
            r.setRewinds(5);
            r.lives -= spent;
            r.setRewinds(1);
            auto ids = r.supplyChoices();
            int slot = r.suggestSupply();
            bool tape = ids[slot] == Run::SpareTape;
            offered += tape;
            assert(r.takeSupply(slot));
            r.setRewinds(5);
            assert(r.lives == 5 - spent + int(tape));
        }
    }
    assert(offered > 0);
    puts("PASS lowering the cap cannot turn one spool into multiple rewinds.");
}

int main() {
    tapeLimit();
    stockTest();
    auto trial = [](int kit) {
        Game g;
        Run r;
        r.begin(13, {});
        r.stage = 7;
        r.kit = kit;
        g.stage(r, 0);
        g.trigger = 99;
        return g;
    };
    auto g = trial(Run::Cryostat);
    g.floor = -1;
    g.timeStep(1, true);
    assert(g.yb == .75f && g.slowed);
    g = trial(Run::Empty);
    auto *missile = g.spawn(Dart, 1, 3);
    auto *heavy = g.spawn(Gunship, 1, 3);
    auto *outside = g.spawn(Kite, 1, 3);
    missile->pos = g.p + vec3(0, 21, 0);
    heavy->pos = g.p + vec3(0, 0, 20);
    outside->pos = g.p + vec3(17, 17, 0);
    g.combat({.pulse = true});
    assert(!missile->hp && heavy->hp == 12 && heavy->stagger > 1.48f);
    assert(outside->hp == 8 && g.pulseCD == 5.f && g.pulseRange() == 22.f);
    g = trial(Run::BroadPulse);
    assert(g.pulseRange() == 44.f);
    auto *fpv = g.spawn(Hornet, 1, 3);
    fpv->pos = g.p + vec3(23, 0, 0);
    g.combat({.pulse = true});
    assert(!fpv->hp && g.pulseCD > 0);
    g = trial(Run::Afterburner);
    g.floor = -1;
    g.land(1, 0);
    assert(g.extra && g.reserves == 1);
    g = trial(Run::Leech);
    g.run.loaded = false;
    g.run.scrap = 2;
    g.destroy(*g.spawn(Hornet, 1, 3));
    assert(g.run.loaded && !g.run.scrap && g.lootAmount == 1 && !g.run.cash);
    g = trial(Run::SplitTip);
    fpv = g.spawn(Hornet, 1, 3);
    fpv->pos = g.p + vec3(0, g.eyeHeight(), 0) + g.sight() * 10.f;
    g.combat({.fire = true});
    assert(!fpv->hp && g.run.kills == 1);
    g = trial(Run::Dynamo);
    g.floor = -1;
    g.speed = 17;
    g.velocity.y = -3;
    g.run.hearts = 1;
    g.land(1, 0);
    assert(g.run.hearts == 2 && g.perfects == 1);
    g = trial(Run::JumpCoil);
    g.rocket.pos = g.p;
    g.detonate();
    assert(g.velocity.y > 18 && g.fleet[0].wreck >= 0);
    g = trial(Run::BlackBox);
    g.pulseCD = 4;
    g.destroy(*g.spawn(Kite, 1, 3));
    assert(!g.pulseCD);
    puts("All eight flight kits passed");
}
