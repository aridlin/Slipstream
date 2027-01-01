#include "flight.hpp"
#include "rewind.hpp"
#include <cassert>
#include <cstdio>

static Game leg(int route = 1) {
    Run run;
    run.begin(1, {});
    run.stage = 3;
    Game g;
    g.stage(run, route);
    return g;
}

static void aim(Game &g, vec3 point) {
    const vec3 delta = point - (g.p + vec3(0, g.eyeHeight(), 0));
    g.yaw = atan2f(-delta.x, -delta.z);
    g.pitch = atan2f(delta.y, glm::length(vec2(delta.x, delta.z)));
}

// From the real flight 3 spawn, with live enemies, no pose edits, extra
// boosts, synthetic speed, weapon grants or suppressed collisions.
static void sprint(int route, int side) {
    auto g = leg(route);
    const int first = side < 0 ? 34 : 0;
    const int wait = side > 0 && route == 0 ? 8 : 14;
    int armed = -1, cut = -1, landed = -1, jump = -1, hits = 0;
    float peak = 0, touch = 0;
    Rewind history;
    for (int t = 0; t < 680; ++t) {
        history.record(g);
        auto &d = g.fleet[1];
        Input i;
        i.f = 1;
        if (t < first) {
            g.yaw = g.fleet[0].pose.yaw;
            g.pitch = -.19f;
        } else if (armed < 0) {
            aim(g, d.bolt(side));
            i.fire = true;
        } else if (landed < 0) {
            const float speed = max(g.speed, 15.5f);
            float eta = clamp((g.p.z - d.pose.p.z) / speed, .1f, 1.3f);
            vec3 target = d.at(g.time + eta).world({side * 7.35f, -.94f, 1.1f}) - wind * eta;
            for (auto &s : g.sections)
                if (s.landable() && s.owner == 1)
                    target = s.pose.p + (s.pose.v - wind) * eta;
            vec3 delta = target - g.p;
            float steer = delta.x / max(.15f, eta) - g.carry.x;
            g.yaw = -asinf(clamp(steer / speed, -.78f, .78f));
            g.pitch = -.34f;
            i.dive = t > 114 && -delta.z < 5 && delta.y < -.3f;
        } else if (t - landed < wait)
            i.f = 0;
        else {
            vec3 delta = g.fleet[2].pose.p + vec3(0, 0, 6.8f) - g.p;
            g.yaw = atan2f(-delta.x, -delta.z);
            g.pitch = -.29f;
            i.jump = t == landed + wait;
            i.dive = t > landed + wait + 40 && -delta.z < 1.f && delta.y < -.12f;
        }
        i.jump |= t == 114;
        i.dash = t == 156;
        i.hold = t >= 114;
        g.step(i);
        assert(!g.dead && !g.fallGrace && d.wreck < 0);
        peak = max(peak, g.speed);
        hits += (g.flags & Fire) && (g.flags & Contact);
        if (d.stress && armed < 0) {
            armed = t;
            assert(hits == 2 && d.mounting == side);
        }
        if (d.sheared && cut < 0) {
            cut = t;
            assert(d.sheared == side && armed >= 0 && (g.flags & Detonation));
            assert(abs((cut - armed) * timestep - Craft::failureTime) < timestep);
            assert(roof(d.hull(), side * 7.f, 0) < -50 && roof(d.hull(), -side * 7.f, 0) > -2);
            assert(roof(d.hull(), 0, 0) > -.1f);
            assert(!profile(d.hull(), side * 5.28f, -3).n);
        }
        if (g.section >= 0 && landed < 0) {
            landed = t;
            touch = g.speed;
            assert(g.sections[g.section].glide.z < 0 && g.floor == 1 && !Rewind::safe(g));
        }
        if (landed >= 0 && (g.flags & Spring) && jump < 0) {
            jump = t;
            assert(g.velocity.y > 10 && g.carry.z < 0);
        }
        if (g.floor == 2) {
            assert(peak >= 30 && touch > 15 && landed > cut && jump == landed + wait);
            printf("route %d side %+d, armed %d cut %d landing %d at %.1f m/s jump %d transfer %d\n",
                   route, side, armed, cut, landed, touch, jump, t);
            int lives = g.run.lives;
            history.start(g);
            for (int n = 0; n < 180 && history.active; ++n)
                history.advance(g, .03f);
            assert(!history.active && g.run.lives == lives - 1 && g.floor == 0 && !g.dead);
            assert(!g.fleet[1].sheared && !g.sections[0].live());
            g.retry();
            assert(!g.fleet[1].mounting && !g.fleet[1].stress && !g.fleet[1].sheared);
            return;
        }
    }
    assert(false);
}

static void guards() {
    auto g = leg();
    assert(g.canRelease(1) && !g.canRelease(0) && !g.canRelease(2));
    for (auto *gate : {&g.linked, &g.racing, &g.convoy.active, &g.rules.peaceful}) {
        *gate = true;
        assert(!g.canRelease(1));
        *gate = false;
    }
    for (int stage : {1, 2, 5, 10, 15, 20, 25, 30}) {
        g.run.stage = stage;
        assert(!g.canRelease(1));
    }
    g.run.stage = 3;
    auto &d = g.fleet[1];
    d.supply = Shotgun;
    assert(!g.canRelease(1));
    d.supply = 0;
    g.boxCraft = 1;
    assert(!g.canRelease(1));
    g.boxCraft = -1;
    aim(g, d.bolt(1));
    for (int gun : {Shotgun, Flak, ArcCaster, Harpoon}) {
        g.primaryFire(gun, false, false);
        assert(!d.mounting);
    }
    g.primaryFire(Riveter, false, false);
    assert(d.mounting == 1 && !d.stress);
    for (int n = 0; n < 350; ++n)
        g.tick({});
    assert(!d.mounting && !d.sheared && !d.stress);
}

// Test the aft hub, the whole ride to the automatic bailout, and an RPG
// after release. The second blast must not mint another copy of this wing.
static void ride() {
    auto g = leg();
    auto &d = g.fleet[1];
    g.p = d.hub(-1) + d.pose.rot * vec3(0, 0, 9.f) - vec3(0, g.eyeHeight(), 0);
    g.floor = -1;
    aim(g, d.hub(-1));
    g.primaryFire(RailLance, false, false);
    assert(d.mounting == -1 && d.stress);
    g.floor = g.last = 1;
    g.p = d.pose.world({-8.5f, roof(d.hull(), -8.5f, 0), 0});
    for (int n = 0; n < 190; ++n)
        g.tick({});
    assert(g.section >= 0 && !g.dead);
    auto &s = g.sections[g.section];
    vec3 start = s.pose.p - g.time * wind;
    for (int n = 0; n < 302 && g.section >= 0; ++n)
        g.tick({});
    assert(!g.dead && g.section < 0 && g.charged && g.hang > 0 && g.velocity.y > 9);
    assert((s.pose.p - g.time * wind).z < start.z - 15);
    g.rocket.pos = d.pose.p;
    g.detonate();
    int wings = 0;
    for (const auto &part : g.sections)
        wings += part.live() && part.kind == Section::Wing;
    assert(d.wreck >= 0 && wings == 1);
}

int main() {
    guards();
    ride();
    for (int route : {0, 1, 2})
        for (int side : {-1, 1})
            sprint(route, side);
    puts("PASS engine release, transfer, bailout, mode guards and rewind.");
}
