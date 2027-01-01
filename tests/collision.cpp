#include "flight.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game approach(int style, vec3 position) {
    Game g;
    auto &d = g.fleet.emplace_back();
    d.style = style;
    d.old = d.pose = d.at(0);
    g.p = d.pose.world(position);
    g.floor = -1;
    return g;
}

// The glove marker and the catch itself must agree, even with both hands
// free at the outermost edge of a wing.
void wingReach() {
    for (float side : {-1.f, 1.f})
        for (int reach : {100, 175}) {
            auto g = approach(3, {0, 0, 0});
            g.run.upgrades |= 1 << LongReach;
            g.rules.reachPct = reach;
            const auto &d = g.fleet.front();
            g.yaw = side * 1.57079633f;
            g.velocity = {-side * 3, -1, 0};
            float r = g.rules.reach(g.holdRadius());
            g.p = d.pose.world({side * (14 + r + .1f), -2.f, 6.f});
            assert(!g.nextHold().ready);
            g.p = d.pose.world({side * (14 + r - .3f), -2.f, 6.f});
            auto marker = g.nextHold();
            assert(marker.ready && marker.craft == 0);
            Input grip;
            grip.grab = true;
            g.tick(grip);
            assert(g.mantle == marker.craft && (g.flags & Catch));
        }
}

// Reprojecting onto a pitched surface at large world coordinates can move
// the boots a fraction of a millimetre past a sharp edge.
void deckPrecision() {
    auto g = approach(4, {});
    auto &d = g.fleet.front();
    d.side = 2;
    d.heave = .9f;
    int supported = 0;
    for (float time : {20.5f, 21.f, 60.f, 90.f}) {
        d.old = d.at(time - timestep);
        d.pose = d.at(time);
        for (int i = -10; i < 10; ++i) {
            g.floor = 0;
            g.velocity = {0, 0, 14};
            g.p = d.pose.world({0, i * .001f, 3.899995f});
            bool overDeck = d.pose.local(g.p).z <= 3.9f;
            g.contacts(d.old.world({0, 0, 3.8f}));
            if (overDeck)
                assert(g.floor == 0);
            if (g.floor == 0) {
                ++supported;
                auto q = d.pose.local(g.p);
                assert(abs(roof(d.hull(), q.x, q.z) - q.y) < .002f);
            }
        }
    }
    assert(supported);
}

// The fin rises from the fuselage. Crossing above its low leading edge
// should preserve a dash. The same move into its tall end should stop it.
void finClearance() {
    for (float side : {-1.f, 1.f})
        for (float z : {7.9f, 11.6f}) {
            auto g = approach(0, {side * .49f, 2.f, z});
            g.velocity = {-31 * side, 0, 0};
            g.dashLeft = .1f;
            g.tick({});
            auto q = g.fleet.front().pose.local(g.p);
            if (z < 8) {
                assert(!(g.flags & Bump) && g.dashLeft > 0 && side * q.x < .30f);
            } else {
                assert((g.flags & Bump) && !g.dashLeft && side * q.x >= .39f);
            }
        }
}
} // namespace

int main() {
    wingReach();
    deckPrecision();
    finClearance();
    puts("Moving hull collision checks passed");
}
