#include "flight.hpp"
#include <cassert>
#include <cstdio>

int main() {
    int positions = 0, jets = 0, wingTips = 0;
    for (uint32_t seed = 0; seed < 512; ++seed) {
        Run campaign;
        campaign.begin(seed, {});
        assert(campaign.tender == seed);
        unsigned jobs = 0;
        for (int n = 1; n <= stages; ++n) {
            campaign.stage = n;
            auto job = campaign.sideJob();
            jobs |= 1U << job;
            Game g;
            g.stage(campaign, seed % 3);
            auto &r = g.run;
            assert(job == r.sideJob());
            assert(!r.completed && !r.earned && !r.cash);
            if (job != Run::Rewire) {
                assert(g.boxCraft == -1 && !g.nearBox());
                int *counter = nullptr;
                switch (job) {
                case Run::ClimbCargo:
                    counter = &g.climbed;
                    break;
                case Run::LaunchDeck:
                    counter = &g.springs;
                    break;
                case Run::CatchLedge:
                    counter = &g.grabs;
                    break;
                case Run::BurstRun:
                    counter = &g.dashes;
                    break;
                case Run::Reserve:
                    counter = &g.reserves;
                    break;
                case Run::Rewire:
                    assert(false);
                }
                assert(counter);
                *counter = r.sideTarget() - 1;
                g.step({});
                assert(!r.completed && !r.cash);
                ++*counter;
                g.step({});
                assert(r.completed == Run::Power && r.cash == r.bounty(Run::Power));
                g.step({});
                assert(r.earned == r.cash && r.cash == 5);
                continue;
            }

            const auto id = g.boxCraft;
            assert(id > 0 && id + 1 < int(g.fleet.size()));
            positions |= 1 << id;
            const auto &d = g.fleet[id];
            if (d.style == 3) {
                for (int j = 1; j + 1 < int(g.fleet.size()); ++j)
                    assert(!g.fleet[j].finned());
                wingTips++;
            } else {
                assert(d.finned());
                jets++;
            }
            vec3 location = g.boxBase;
            g.placeBox();
            assert(id == g.boxCraft && location == g.boxBase);
            assert(!g.nearBox());
            vec3 q = location + vec3(1.13f, 0, 0);
            q.y = roof(d.hull(), q.x, q.z);
            assert(q.y > -2);
            g.floor = g.last = id;
            g.p = d.pose.world({-q.x, q.y, q.z});
            assert(!g.nearBox());
            g.p = d.pose.world(q);
            assert(g.nearBox());
            Input hand;
            hand.grab = true;
            g.tick(hand);
            assert(g.atBox && g.mantle == id && !g.pulling);
            for (int i = 0; i < 60; i++)
                g.tick(hand);
            const auto hanging = d.pose.local(g.p);
            assert(hanging.x > location.x + 2.2f);
            assert(!profile(d.hull(), hanging.x, hanging.z).n);
            assert(!r.completed && !r.cash);
            r.settle(Run::Power);
            r.settle(Run::Power);
            assert(r.completed == Run::Power && r.cash == 5);
        }
        assert(jobs == (1U << Run::jobs) - 1);
    }
    assert(jets && wingTips && __builtin_popcount(positions) > 3);
    std::printf("Contracts: 512 runs, %d jet panels, %d wingtip panels\n", jets, wingTips);
}
