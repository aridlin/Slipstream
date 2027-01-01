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
    // A direct drop onto the narrow crown must slide off it. Previously
    // gravity kept accumulating while the runner stayed fixed in midair.
    auto drop = approach(0, {.04f, 4.12f, 12.6f});
    drop.velocity.y = -10;
    for (int j = 0; j < 20; ++j)
        drop.tick({});
    vec3 q = drop.fleet.front().pose.local(drop.p);
    assert(q.x > .39f && q.y < 3.f && drop.floor < 0);
}

void checkOutside(const Game &g) {
    const auto &d = g.fleet.front();
    vec3 q = d.pose.local(g.p);
    auto c = profile(d.hull(), q.x, q.z);
    for (int k = 0; k < c.n; ++k)
        assert(q.y >= c.parts[k].hi - .004f || q.y + 1.79f <= c.parts[k].lo + .004f);
}

void lastReach() {
    auto g = approach(-1, {0, -2.47f, 4.2f});
    g.velocity = {0, -9, 0};
    auto marker = g.nextHold();
    assert(marker.ready);
    auto late = g;
    Input grip;
    grip.grab = true;
    g.tick(grip);
    assert(g.mantle == 0 && (g.flags & Catch));
    assert(glm::distance(marker.edge, g.lip) < .001f);
    checkOutside(g);
    // This is a response to the visible marker, not extra reach on a
    // subsequent tick when the runner is already out of range.
    late.tick({});
    assert(!late.nextHold().ready);
    late.tick(grip);
    assert(late.mantle < 0 && !(late.flags & Catch));
}

void slopingVault() {
    // A long diagonal catch at the pointed end of a wing. The landing
    // spot is a few centimetres below the edge, enough to snag the toes.
    for (float side : {-1.f, 1.f}) {
        vec3 start(side * 15.47f, -2.02f, 3.90f);
        auto g = approach(0, start);
        vec3 lip(side * 13.388f, 0, 3.484f), top(side * 12.385f, 0, 3.285f);
        lip.y = roof(0, lip.x, lip.z);
        top.y = roof(0, top.x, top.z);
        assert(lip.y > top.y);
        g.speed = 21;
        g.attach(0, start, top, lip);
        Input input;
        input.grab = input.jump = true;
        for (int j = 0; j < 60 && g.mantle >= 0; ++j) {
            g.tick(input);
            checkOutside(g);
            input.jump = false;
        }
        assert(g.floor == 0 && g.mantle < 0);
        assert(glm::distance(g.fleet.front().pose.local(g.p), top) < .003f);
    }
}

void lowerLedge() {
    // At this bank a deck-to-world conversion rounds a resting boot
    // just inside the non-walkable ledge below the handhold.
    auto g = approach(6, {});
    auto &d = g.fleet.front();
    d.side = -1.02054775f;
    d.heave = 1.3f;
    d.surge = 1.6f;
    g.time = 36.9385452f;
    d.old = d.pose = d.at(g.time);
    g.p = d.pose.world({1.60470867f, -.191065073f, 3.97272015f});
    g.velocity = {-.251022696f, -10.4702778f, -.84967941f};
    g.speed = .885983884f;
    g.yaw = .28726095f;
    Input grip;
    grip.grab = true;
    for (int tick = 0; tick < 60; ++tick) {
        g.tick(grip);
        assert(g.mantle == 0);
        checkOutside(g);
    }
}

void traverseCorner() {
    for (float side : {-1.f, 1.f}) {
        auto g = approach(-1, {0, -1.45f, 4.f});
        g.velocity = {-side * 10, -2, -10};
        g.yaw = side * .7854f;
        g.speed = 14;
        Input grip;
        grip.grab = true;
        grip.x = side;
        // The hands can keep sliding diagonally across a flat roof
        // long after the hanging body would have gone through the load.
        for (int tick = 0; tick < 60; ++tick) {
            g.tick(grip);
            assert(g.mantle == 0 && !g.pulling);
            checkOutside(g);
        }
        auto drop = g;
        auto foot = drop.fleet.front().pose.local(drop.p);
        drop.tick({});
        assert(drop.mantle < 0 && drop.floor < 0);
        assert(glm::distance(foot, drop.fleet.front().pose.local(drop.p)) < .01f);
        checkOutside(drop);

        grip.fire = true;
        for (int tick = 0; tick < 60 && g.floor < 0; ++tick) {
            g.tick(grip);
            checkOutside(g);
        }
        assert(g.floor == 0 && g.mantle < 0);
    }
}

void traverseTail() {
    // Neither hand may carry a legal catch sideways into the fin.
    for (float side : {-1.f, 1.f}) {
        float x = side * .8f;
        vec3 lip{x, roof(0, x, 11.94f), 11.94f};
        vec3 haul{x, roof(0, x, 11.24f), 11.24f};
        vec3 hook = lip + vec3(0, -1.54f, .43f);
        auto g = approach(0, hook);
        g.attach(0, hook, haul, lip);
        Input grip;
        grip.grab = true;
        grip.x = -side;
        for (int tick = 0; tick < 50; ++tick) {
            g.tick(grip);
            assert(g.mantle == 0 && side * g.haul.x >= .39f);
            checkOutside(g);
        }
        assert(side * g.haul.x < .72f);
        grip.fire = true;
        for (int tick = 0; tick < 60 && g.floor < 0; ++tick) {
            g.tick(grip);
            checkOutside(g);
        }
        assert(g.floor == 0 && g.mantle < 0);
    }
}

void blockedHold() {
    // Both endpoints are clear. A diagonal reach can still cross the
    // fin on the way to the lip, or a door post on the way over it.
    for (float side : {-1.f, 1.f})
        for (int style : {0, 5}) {
            vec3 dir = style == 5 ? vec3(-.64f * side, 0, -.768375f) : vec3(.577f * side, 0, -.8167f);
            vec3 start = style == 5 ? vec3(4.46f * side, -.84f, 4.8f) - dir * 1.975f
                                    : vec3(-.42f * side, -1.19f, 14.2f);
            auto g = approach(style, start);
            g.speed = 20;
            g.velocity = dir * g.speed;
            g.yaw = atan2f(-dir.x, -dir.z);
            assert(!g.nextHold().ready);
        }
}

void cargoDoor() {
    // At the mouth the painted ramp extends under the door posts. Walking
    // into a post must stop the runner on the ramp without dropping a frame
    // of support or bouncing them into the bay.
    for (float side : {-1.f, 1.f})
        for (float phase : {0.f, 1.6f, 4.8f})
            for (float offset : {3.65f, 3.90f, 4.12f, 4.34f}) {
                auto g = approach(5, {});
                auto &d = g.fleet.front();
                d.side = 3;
                d.heave = .9f;
                d.surge = 1.6f;
                d.phase = phase;
                g.time = 19;
                d.old = d.pose = d.at(g.time);
                g.floor = 0;
                g.p = d.pose.world({side * offset, 0, 5.17f});
                g.velocity = d.pose.rot * vec3(0, 0, -18);
                g.velocity.y = 0;
                g.yaw = d.pose.yaw;
                Input move;
                move.f = 1;
                bool blocked = false;
                for (int tick = 0; tick < 48 && !g.won; ++tick) {
                    g.tick(move);
                    auto q = d.pose.local(g.p);
                    assert(g.floor == 0 && abs(q.y) < .002f && !(g.flags & Touch));
                    assert(abs(q.x) <= 3.846f || q.z >= 4.46f);
                    blocked |= (g.flags & Bump) != 0;
                }
                if (offset > 3.85f) {
                    assert(blocked && !g.won);
                    move.x = -side;
                    for (int tick = 0; tick < 80 && !g.won; ++tick) {
                        g.tick(move);
                        assert(g.floor == 0);
                    }
                }
                assert(g.won);
            }
}

Game shot(int style, vec3 start, vec3 heading) {
    auto g = approach(style, {15, 5, 0});
    const auto &d = g.fleet.front();
    g.rocket.active = true;
    g.rocket.pos = d.pose.world(start);
    g.rocketHeading = d.pose.rot * glm::normalize(heading);
    return g;
}

void rocketContacts() {
    // At arm's length the muzzle can already be through the fin before
    // the first flight step. The blast belongs on the shooter's side.
    for (float side : {-1.f, 1.f}) {
        auto g = approach(0, {side * .43f, 0, 11.f});
        g.yaw = side * 1.5707963f;
        g.pitch = 0;
        g.summon = timestep;
        g.missileTick({});
        assert(!g.rocket.active && g.blastFX > 0);
        float x = side * g.fleet.front().pose.local(g.blastPoint).x;
        assert(abs(x - .15f) < .002f);
    }

    // Both the half-step and the endpoint miss the tip of the fin.
    // The round crosses its aft corner in the first half of the step.
    for (float side : {-1.f, 1.f}) {
        auto g = shot(0, {side * .19f, 2, 13.45f}, {-side, 0, 1});
        g.missileTick({});
        auto q = g.fleet.front().pose.local(g.blastPoint);
        assert(!g.rocket.active && (g.flags & Detonation));
        assert(abs(q.x - side * .15f) < .002f && q.z < 13.55f);
        auto miss = shot(0, {side * .31f, 2, 13.45f}, {-side, 0, 1});
        miss.missileTick({});
        assert(miss.rocket.active && !(miss.flags & Detonation));
    }

    // The transport nose extends far beyond the other craft. No damage
    // to the extraction vehicle, but a round must still stop at the skin.
    auto nose = shot(5, {0, 7.9f, -23}, {0, -1, 0});
    nose.missileTick({});
    assert(!nose.rocket.active && nose.fleet.front().wreck < 0);
    assert(abs(nose.fleet.front().pose.local(nose.blastPoint).y - 7.69f) < .002f);

    // The same rocket should detonate at the same place whichever enemy
    // happened to be allocated the first slot.
    for (bool reverse : {false, true}) {
        auto g = shot(0, {0, 10, 0}, {0, 0, -1});
        for (int i = 0; i < 2; ++i) {
            auto &enemy = g.foes[i];
            enemy.hp = 1;
            enemy.pos = g.rocket.pos + g.rocketHeading * ((i == reverse) ? .45f : .07f);
        }
        vec3 start = g.rocket.pos;
        g.missileTick({});
        assert(!g.rocket.active && g.run.kills == 2);
        assert(abs(glm::distance(start, g.blastPoint) - .07f) < .002f);
    }
}

void mountedApproach() {
    for (int kind : {Kite, Dart})
        for (bool hanging : {true, false})
            for (int style : {0, 3, 5}) {
                auto g = approach(style, {});
                auto &d = g.fleet.front();
                g.started = true;
                g.clinging = hanging;
                g.tether = {0, 2.06f, -.74f};
                // Dive in below the edge of the flying wing, or come in
                // high enough to hit the fin or the carrier's lintel.
                g.p = d.pose.world({0, style == 3 ? -2.5f : 2.1f, 14.f});
                auto &e = g.foes.front();
                e.hp = 5;
                e.kind = kind;
                e.pos = g.p + (hanging ? g.tether : vec3(0, -.4f, 0));
                g.rideOn(0);
                Input hold;
                hold.grab = hanging;
                for (int j = 0; j < 340 && g.ride >= 0; ++j) {
                    float before = g.elapsed;
                    auto prev = d.pose.local(g.p);
                    g.step(hold);
                    assert(abs((g.elapsed - before) - timestep) < .00001f);
                    checkOutside(g);
                    assert(glm::distance(prev, d.pose.local(g.p)) < .65f);
                }
                assert(!g.dead && g.ride < 0);
                for (int j = 0; j < 120 && g.floor < 0 && !g.won; ++j)
                    g.step({});
                assert(g.floor == 0 || g.won);
            }
}

void gunshipContact() {
    // Board a gunship passing close to a cargo load. The side hatch
    // points towards the load, so even an early exit must stop short.
    for (float side : {-1.f, 1.f})
        for (int leave : {36, 76, 135}) {
            auto g = approach(-1, {side * 5.2f, -1.6f, 4.f});
            auto &d = g.fleet.front();
            auto &e = g.foes.front();
            e.kind = Gunship;
            e.hp = 16;
            e.side = side;
            e.pos = d.pose.world({side * 4.f, -.2f, 4.f});
            g.clinging = true;
            g.rideOn(0);
            for (int j = 0; j <= leave; ++j) {
                Input input;
                input.jump = j == leave;
                g.step(input);
                checkOutside(g);
                assert(!g.dead && (g.inCabin() == (j < leave)));
                if (j >= 64 && j < leave) {
                    mat3 rot(Y(e.yaw) * X(e.pitch) * Z(e.bank));
                    assert(glm::distance(g.p, e.pos + rot * vec3(0, -1.19f, .82f)) < .002f);
                }
            }
            assert((g.flags & Leap) && !e.boarded);
        }
}

void reachThroughFin() {
    // At close range distance alone allows both a board and a scrap
    // catch through the tail. Each must still work on the near side.
    for (float side : {-1.f, 1.f}) {
        auto g = approach(0, {side * 1.65f, .05f, 11.6f});
        g.yaw = side * 1.5707963f;
        auto &d = g.fleet.front();
        auto &e = g.foes.front();
        e.kind = Kite;
        e.hp = 5;
        auto &part = g.parts.front();
        part.age = 0;
        for (bool behind : {false, true}) {
            float x = side * (behind ? -.55f : .45f);
            e.pos = d.pose.world({x, .50f, 11.6f});
            part.pos = d.pose.world({x, 1.46f, 11.6f});
            assert(g.inReach(e) == !behind);
            assert(g.grabbable(e) == !behind);
            assert(g.recoverable(part) == !behind);
        }
        d.wreck = 0;
        assert(g.inReach(e) && g.grabbable(e) && g.recoverable(part));
    }
}
} // namespace

int main() {
    for (float side : {-1.f, 1.f}) {
        Game g, partner;
        g.p.x = side * 37;
        partner.p.x = side * 56;
        auto &d = g.fleet.emplace_back();
        d.base.x = side * 65;
        d.side = 6;
        assert(side * trafficLane(g, &partner, side) - 6 >= 71 + 36);
        g.p.x = side * 128;
        assert(side * trafficLane(g, &partner, side) - 6 >= 128 + 36);
        auto &jet = *g.spawn(Dart, side, 5, true);
        int passes = 0;
        for (int n = 0; n < 370; ++n) {
            g.p += wind * timestep;
            g.flybyTick(jet);
            if (abs(jet.fighter.z - g.p.z) < 14) {
                ++passes;
                assert(jet.fighter.y >= g.p.y + 17.99f);
            }
        }
        assert(passes > 0);
    }
    wingReach();
    deckPrecision();
    finClearance();
    lastReach();
    slopingVault();
    lowerLedge();
    traverseCorner();
    traverseTail();
    blockedHold();
    cargoDoor();
    rocketContacts();
    mountedApproach();
    gunshipContact();
    reachThroughFin();
    puts("Moving hull collision checks passed");
}
