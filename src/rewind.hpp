#pragma once
#include "flight.hpp"

// Store one formation every other simulation tick. The entire take belongs
// to one leg. No permanent progress or bank state can be rolled back.
struct Rewind {
    static constexpr int hz = 72, capacity = hz * 6;
    std::vector<Game> ring = std::vector<Game>(capacity);
    Game lastSafe;
    HurtCue fatal;
    int head = 0, count = 0, skip = 0, target = 0, remaining = 0;
    float phase = 0, seconds = 0;
    bool active = false, fallback = false;
    bool keepRotary = false, keepAirburst = false;
    void reset() {
        head = count = skip = 0;
        active = false;
        seconds = phase = 0;
    }
    static bool safe(const Game &g) {
        if (g.floor < 0 || g.section >= 0 || g.dead || g.mantle >= 0 || g.ride >= 0 || !g.run.hearts)
            return false;
        const auto &d = g.fleet[g.floor];
        if (d.wreck >= 0 || d.stress > 0 || g.dashLeft > 0 || g.bounce > .06f)
            return false;
        for (auto &e : g.foes)
            if (e.hp && e.locked && e.deck == g.floor && e.remaining() < .45f)
                return false;
        auto at = d.pose.local(g.p);
        // Favour a foothold with some headroom for the next step.
        auto forward = glm::transpose(d.pose.rot) * g.velocity;
        auto ahead = at + forward * .085f;
        return abs(roof(d.hull(), ahead.x, ahead.z) - at.y) < .64f;
    }
    const Game &ago(int n) const { return ring[(head - 1 - n + capacity) % capacity]; }
    void record(const Game &g) {
        if (!g.rules.peaceful && !g.run.lives)
            return;
        if (!g.time && !g.convoy.active)
            reset();
        if (skip++ % 2)
            return;
        if (safe(g))
            lastSafe = g;
        else if (!count) {
            lastSafe = g;
            // A preset change in midair has no safe pre-change snapshots.
            if (g.rules.peaceful)
                lastSafe.rescue();
        }
        ring[head] = g;
        head = (head + 1) % capacity;
        count = min(capacity, count + 1);
    }
    void start(Game &g) {
        fatal = g.run.hearts ? HurtCue{} : g.hitCue;
        remaining = g.run.lives - int(!g.rules.peaceful);
        keepRotary = g.run.rotary;
        keepAirburst = g.run.airburst;
        active = true;
        phase = 0;
        target = count - 1;
        fallback = true;
        // A slightly earlier or later secure foothold beats rewinding to
        // mid-fall. For exceptionally long glides retain the last launch.
        int best = capacity * 4;
        for (int i = 0; i < count; i++)
            if (safe(ago(i))) {
                int rank = abs(i - 3 * hz) + (i < hz && count > hz ? hz : 0);
                if (rank < best) {
                    best = rank;
                    target = i;
                    fallback = false;
                }
            }
        seconds = max(0.f, g.weatherClock() - (fallback ? lastSafe : ago(target)).weatherClock());
        g.run.lives = remaining;
        g.dead = false;
    }
    void advance(Game &g, float dt) {
        phase = min(1.f, phase + dt / (.87f + .22f * min(4.f, seconds)));
        int back = int(ease(phase) * target + .5f);
        const auto rules = g.rules;
        g = ago(back);
        // Keep the cause of this rewind on screen, never a prior impact
        // pulled out of history. Falling off with health left has no cue.
        fatal.remaining = max(0.f, fatal.remaining - dt);
        g.hitCue = fatal;
        if (phase >= 1) {
            if (fallback)
                g = lastSafe;
            g.hitCue = {};
            g.damage = max(g.damage, .55f);
            g.flags = 0;
            // Do not play snapshots from a discarded timeline on a second fall.
            active = false;
            head = count = skip = 0;
        }
        // Rewinding restores a flight snapshot, never the settings menu.
        g.rules = rules;
        g.run.quietFlight = rules.enemiesPct < 50;
        g.run.peaceful = rules.peaceful;
        if (rules.peaceful) {
            // A pause-menu purchase belongs to this run. If it lies
            // beyond the restored frame, charge it against that frame
            // once, without returning a belt or its spent ammunition.
            auto retain = [&](bool owned, bool &equipped, Run::Module m) {
                if (owned && !equipped) {
                    equipped = true;
                    g.run.scrap = max(0, g.run.scrap - Run::moduleCost(m));
                }
            };
            retain(keepAirburst, g.run.airburst, Run::Airburst);
            retain(keepRotary, g.run.rotary, Run::Minigun);
        } else {
            g.run.rewindLimit = rules.rewinds;
            g.run.excessSpent = 0;
        }
        g.run.lives = remaining;
    }
};
