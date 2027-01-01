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
    // Save a small runner-only frame on every 144 Hz simulation tick.
    // The full world stays at 72 Hz. Saving fire edges separately this way
    // also preserves a shot that happened between two world snapshots.
    struct Pose {
        vec3 p, velocity;
        float yaw, pitch, wings, gait, speed, range;
        int floor;
        explicit Pose(const Game &g) : p(g.p), velocity(g.velocity), yaw(g.yaw), pitch(g.pitch),
            wings(g.wingPose), gait(g.gait), speed(g.speed), range(g.echoRange), floor(g.floor) {}
        Pose() = default;
    };
    static constexpr int limit = capacity * 2;
    std::vector<Pose> path = std::vector<Pose>(limit), take;
    int next = 0, cursor = 0;
    bool intentional = false, spent = false;
    float charge = 0;
    void play(Game &g) {
        auto &e = g.echo;
        if (!e.active)
            return;
        if (!g.echoAllowed() || cursor >= int(take.size())) {
            e = {};
            return;
        }
        const Pose &s = take[cursor];
        e.p = s.p;
        e.velocity = s.velocity;
        e.yaw = s.yaw;
        e.pitch = s.pitch;
        e.aim = mat3(Y(s.yaw) * X(s.pitch)) * vec3(0,0,-1);
        e.floor = s.floor;
        e.wingPose = s.wings;
        e.gait = s.gait;
        e.speed = s.speed;
        e.age = cursor * timestep;
        e.remaining = (int(take.size()) - cursor) * timestep;
        e.flash = max(0.f, e.flash - timestep);
        e.stepFX = max(0.f, e.stepFX - timestep);
        e.fired = cursor > 0 && s.range > 0;
        if (e.fired) {
            e.end = e.p + vec3(0,1.3f,0) + e.aim * s.range;
            e.flash = .14f;
        } else if (e.flash > 0)
            e.end += wind * timestep;
        ++cursor;
    }
    void cut(const Game &g) {
        take.clear();
        cursor = 0;
        if (fallback || !g.echoAllowed() || seconds < .35f)
            return;
        // The current tick hasn't been recorded yet. skip advances on both
        // samples and intervening ticks, even when the ring has wrapped.
        const int ticks = 2 * target + (skip % 2 ? 1 : 2);
        if (ticks > limit || ticks > skip)
            return;
        take.reserve(ticks + 1);
        for (int i = ticks; i > 0; --i)
            take.push_back(path[(next + limit - i) % limit]);
        take.emplace_back(g);
    }
    bool canFork(const Game &g) const {
        if (active || !g.echoAllowed() || g.echoUsed || g.echo.active || g.dead ||
            g.run.stage <= interval || !g.run.lives || g.yb < .5f || !g.started || g.ride >= 0 ||
            count < hz)
            return false;
        // Do not pay for a branch if there is no useful recorded runway.
        bool available = false;
        for (int i = hz - 1; i < count; ++i)
            if (safe(ago(i))) {
                available = true;
                break;
            }
        return available;
    }
    bool fork(Game &g) {
        if (!canFork(g))
            return false;
        start(g, true);
        return true;
    }
    void reset() {
        next = cursor = 0;
        take.clear();
        intentional = spent = false;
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
        if (!g.rules.peaceful && !g.run.lives && !g.convoy.infinite()) {
            // A disabled interval breaks the recording. Keep the independent
            // take playing, but never splice an older route onto a new one.
            head = count = skip = next = 0;
            return;
        }
        if (!g.time && !g.convoy.active && !g.echo.active)
            reset();
        path[next] = Pose(g);
        next = (next + 1) % limit;
        if (skip++ % 2)
            return;
        if (safe(g))
            lastSafe = g;
        else if (!count) {
            lastSafe = g;
            // Re-enabling in midair has no safe pre-change snapshots.
            lastSafe.rescue();
        }
        ring[head] = g;
        head = (head + 1) % capacity;
        count = min(capacity, count + 1);
    }
    void start(Game &g, bool byChoice = false) {
        intentional = byChoice;
        spent = g.echoUsed || intentional;
        charge = max(0.f, g.yb - .5f);
        fatal = g.run.hearts ? HurtCue{} : g.hitCue;
        remaining = g.run.lives - int(!g.rules.peaceful && !g.convoy.infinite() && !intentional);
        keepRotary = g.run.rotary;
        keepAirburst = g.run.airburst;
        active = true;
        phase = 0;
        target = count - 1;
        fallback = true;
        // A slightly earlier or later secure foothold beats rewinding to
        // mid-fall. For exceptionally long glides retain the last launch.
        int best = capacity * 4;
        for (int i = intentional ? hz - 1 : 0; i < count; i++)
            if (safe(ago(i))) {
                int rank = abs(i - 3 * hz) + (i < hz && count > hz ? hz : 0);
                if (rank < best) {
                    best = rank;
                    target = i;
                    fallback = false;
                }
            }
        seconds = max(0.f, g.weatherClock() - (fallback ? lastSafe : ago(target)).weatherClock());
        cut(g);
        g.echo = {};
        g.run.lives = remaining;
        g.dead = false;
    }
    void advance(Game &g, float dt) {
        phase = min(1.f, phase + dt / (.87f + .22f * min(4.f, seconds)));
        int back = int(ease(phase) * target + .5f);
        const auto rules = g.rules;
        // The live allowance was debited at start(). A pause-menu change
        // during playback may already have rebased it to a different limit.
        const int lives = g.run.lives, allowance = g.run.rewindLimit, excess = g.run.excessSpent;
        g = ago(back);
        g.echo = {};
        g.echoRange = 0;
        g.echoUsed = spent;
        // Keep the cause of this rewind on screen, never a prior impact
        // pulled out of history. Falling off with health left has no cue.
        fatal.remaining = max(0.f, fatal.remaining - dt);
        g.hitCue = fatal;
        if (phase >= 1) {
            if (fallback)
                g = lastSafe;
            g.echo = {};
            g.echoUsed = spent;
            g.echoRange = 0;
            if (intentional) {
                g.yb = min(g.yb, charge);
                g.slowed = false;
            }
            if (!take.empty() && g.echoAllowed() && !rules.peaceful) {
                g.echo.active = true;
                play(g);
            }
            g.hitCue = {};
            g.damage = max(g.damage, .55f);
            g.flags = 0;
            // Do not play snapshots from a discarded timeline on a second fall.
            active = false;
            head = count = skip = next = 0;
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
        }
        g.run.rewindLimit = allowance;
        g.run.excessSpent = excess;
        g.run.lives = lives;
    }
};
