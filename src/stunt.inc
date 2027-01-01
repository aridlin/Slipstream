#pragma once
#include "flight.hpp"

// A disposable lesson. The only assistance is staging the formation,
// stretching the input windows and buffering an early press. Every leap,
// catch, ride and landing is resolved by the normal fixed-step simulation.
struct Stunt {
    enum Phase { Off, Approach, Catch, Riding, Launch, Coast, Miss, Landed } phase = Off;
    bool queued = false;
    float age = 0;
    bool active() const { return phase != Off; }

    void reset(Game &g) {
        Run drill;
        drill.begin(41, {});
        drill.stage = 3;
        g = Game{};
        g.stage(drill, 0);
        // Keep the escorts in the distance and give the rider one wide
        // transport. Its roof crosses the unassisted dismount trajectory.
        g.trigger = int(g.fleet.size());
        g.boxCraft = -1;
        g.fleet[0] = g.fleet[1] = Craft{};
        g.fleet[1].style = 3;
        g.fleet[1].base = {0, -1, -42};
        for (size_t j = 2; j < g.fleet.size(); ++j)
            g.fleet[j].base.z -= 48.f;
        for (auto &deck : g.fleet)
            deck.pose = deck.old = deck.at(0);
        g.dist = -g.fleet.back().base.z;
        g.p = g.fleet[0].pose.world({0, 0, 4.85f});
        g.pitch = -.09f;
        auto &dart = *g.spawn(Dart, 1, 3);
        dart.pos = dart.start = g.p + vec3(3.1f, 3.8f, -23.f);
        change(Approach);
    }

    void change(Phase next) {
        phase = next;
        age = 0;
        queued = false;
    }
    float rate(const Game &g) const {
        if (phase == Approach && !queued)
            return .18f + .82f * ease((g.foes[0].remaining() - .56f) / .46f);
        if (phase == Catch && !queued)
            return .14f;
        if (phase == Launch && !queued)
            return .24f;
        return 1.f;
    }
    void tick(Game &g, Input controls) {
        g.flags = 0;
        if (!active() || phase == Landed)
            return;
        if (phase == Miss) {
            age += timestep;
            if (age >= .66f || controls.jump)
                reset(g);
            return;
        }

        // Hold the final safe frame for each action. Nothing is awarded
        // for waiting. Each of the two jumps needs a fresh input edge.
        Input i;
        if (phase == Approach) {
            queued |= controls.jump;
            if (g.foes[0].remaining() <= .56f) {
                if (!queued)
                    return;
                i.jump = true;
            }
        } else if (phase == Catch) {
            queued |= controls.board;
            if (age >= .16f && !queued)
                return;
            i.board = queued;
        } else if (phase == Riding || phase == Launch) {
            queued |= controls.jump;
            if (phase == Launch) {
                if (!queued && g.rideTime >= .58f * g.rideLength)
                    return;
                i.jump = queued;
            }
        } else {
            // The player can steer, glide, dash or catch a missed wing.
            i = controls;
        }
        g.step(i);
        age += timestep;
        if (g.dead || g.won || (phase <= Catch && !g.foes[0].hp)) {
            change(Miss);
        } else if (phase == Approach && (g.flags & Leap)) {
            change(Catch);
        } else if (phase == Catch && g.onMissile()) {
            change(Riding);
        } else if (phase == Riding && g.rideTime >= .43f * g.rideLength) {
            phase = Launch; // Preserve a second jump pressed during the bank.
        } else if (phase == Launch && !g.onMissile()) {
            change((g.flags & Leap) ? Coast : Miss);
        } else if (phase == Coast) {
            if (g.floor == 1)
                change(Landed);
            else if (g.floor >= 0 || age > 2.8f || g.p.y < -6.f)
                change(Miss);
        }
    }
};
