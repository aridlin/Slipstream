#include "flight.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game stage(bool module) {
    Run run;
    run.begin(1, {});
    run.airburst = module;
    Game g;
    g.stage(run, 0);
    g.yaw = g.pitch = 0;
    return g;
}

Input press() {
    Input i;
    i.rocket = true;
    return i;
}

void launch(Game &g) {
    g.step(press());
    assert(g.run.loaded && !g.rocket.active && g.summon > 0);
    for (int n = 0; g.summon && n < 65; ++n)
        g.step({});
    assert(g.rocket.active && g.rocket.age <= timestep);
}

// The initial launcher still works by impact. Neither a drawing press nor
// a second tap with a replacement round may silently spend two rockets.
void impactOnly() {
    Game g = stage(false);
    g.run.scrap = 3;
    g.step(press());
    g.step(press());
    assert(!g.airburstQueued && g.summon > .3f);
    while (g.summon)
        g.step({});
    assert(g.run.loaded && !g.run.scrap && g.rocket.active);
    for (int i = 0; i < 38; ++i)
        g.step({});
    g.step(press());
    assert(g.rocket.active && !g.airburstFX && !g.summon && g.run.loaded);
    auto &e = *g.spawn(Hornet, 1, 2);
    e.pos = g.rocket.pos + wind * timestep + vec3(1, 0, -.2f);
    g.step({});
    assert(!g.rocket.active && !e.hp && g.run.kills == 1 && !g.airburstFX);
}

void proximity() {
    Game base = stage(false);
    launch(base);
    // A group of targets crosses the rocket path. A direct-hit fuse would
    // miss them all. Keep one outside the sphere to test both cutoffs.
    for (float x : {7.f, -8.f, 8.7f})
        base.spawn(Hornet, 1, 2)->pos = base.rocket.pos + wind * timestep + vec3(x, 0, -.3f);
    auto armed = base;
    armed.run.airburst = true;
    base.step({});
    armed.step({});
    assert(base.rocket.active && !base.run.kills);
    assert(!armed.rocket.active && (armed.flags & Detonation) && !armed.airburstFX);
    assert(armed.run.kills == 2 && armed.foes[2].hp && !armed.foes[0].hp && !armed.foes[1].hp);

    // Both endpoints of this path lie outside the sphere.
    Game skim = stage(true);
    launch(skim);
    auto &e = *skim.spawn(Hornet, 1, 2);
    e.pos = skim.rocket.pos + wind * timestep + vec3(Game::blastRadius - .002f, 0, -38 * timestep);
    skim.step({});
    assert(!e.hp && (skim.flags & Detonation));
}

void timedBurst() {
    Game g = stage(true);
    g.run.scrap = 3;
    g.pitch = .08f;
    launch(g);
    for (int n = 0; n < 30; ++n)
        g.step({});
    vec3 expected = g.rocket.pos + wind * timestep;
    g.step(press());
    assert(g.airburstFX > .37f && g.rocketFX > 0 && !g.rocket.active && !g.summon);
    assert(glm::distance(expected, g.blastPoint) < .001f);
    assert(g.run.loaded && !g.run.scrap && !g.recoveryFX);
    assert((g.flags & Detonation) && !(g.flags & Boost));
    for (int n = 0; n < 65; ++n)
        g.step({});
    assert(!g.airburstFX && !g.recoveryFX && g.run.loaded && !g.airburstQueued);
}

Game falling(bool module, float speed) {
    auto g = stage(module);
    g.floor = -1;
    g.charged = false;
    g.p = g.fleet[0].pose.p + vec3(45, -9.97f, 0);
    g.velocity = {0, -25, -speed};
    return g;
}

void lastChance() {
    // Drop unarmed through the ordinary failure line. The grace period is
    // usable without the module, but cannot be refreshed by simply waiting.
    auto missed = falling(false, 0);
    missed.step({});
    assert(!missed.dead && missed.fallGrace > .45f);
    auto rescue = missed;
    for (int i = 0; i < 75; ++i)
        missed.step({});
    assert(missed.dead);
    Input dash;
    dash.dash = true;
    rescue.charged = true;
    rescue.step(dash);
    assert(!rescue.dead && (rescue.flags & Burst));

    // A late second press arrives well inside the portal animation. Aim
    // back at the wreck and release all movement keys. Keep moving forward.
    Game g = falling(true, 36);
    g.yaw = 3.14159265f;
    for (int k = 0; k < 37; ++k)
        g.step({});
    assert(g.fallGrace > 0 && g.fallGrace < .24f);
    g.step(press());
    for (int k = 0; k < 9; ++k)
        g.step({});
    g.step(press());
    assert(g.airburstQueued && g.run.loaded);
    for (int k = 0; k < 9 && g.summon; ++k)
        g.step({});
    assert(!g.airburstQueued && !g.rocket.active && !g.run.loaded && !g.dead);
    assert(g.airburstFX > 0 && g.recoveryFX > 0 && g.charged && (g.flags & Leap) && (g.flags & Boost));
    assert(g.velocity.z < -40 && g.velocity.y > 30 && g.rocketCarry > 0);
    const float speed = g.speed;
    g.yaw = 0;
    g.step(dash);
    assert(g.speed > speed - .01f && (g.flags & Burst));
    for (int k = 0; k < 188; ++k)
        g.step({});
    assert(!g.dead && !g.fallGrace && !g.recoveryFX && g.p.y > g.fleet[0].pose.p.y);
}

void steer() {
    Game g = stage(true);
    g.floor = -1;
    g.p += vec3(50, 5, 0);
    g.velocity = {0, 0, -22};
    launch(g);
    const float speed = g.speed;
    Input input = press();
    input.x = -1;
    g.step(input);
    assert(g.recoveryFX > 0 && g.velocity.x < -speed - 9 && abs(g.velocity.z) < .01f);
    assert(g.velocity.y > 15 && !g.rocket.active);
    auto draw = stage(true);
    draw.step(press());
    draw.step(press());
    draw.attach(0, {2, -1, 4}, {1, 0, 4}, {1.91f, -1, 4});
    Input grip;
    grip.grab = true;
    draw.step(grip);
    assert(draw.run.loaded && !draw.airburstQueued && !draw.rocket.active && !draw.summon);
}
Game armed(int gun, int second = 0) {
    Run run;
    run.begin(7, {});
    run.stage = 5;
    run.gun = gun;
    run.second = second;
    run.handsOut = second ? 3 : 1;
    Game g;
    g.stage(run, 0);
    g.trigger = 99;
    g.pitch = g.yaw = 0;
    return g;
}

Enemy &place(Game &g, int kind, float distance, float offset = 0) {
    auto &e = *g.spawn(kind, 1, 3);
    e.start = e.pos = g.p + vec3(offset, g.eyeHeight(), -distance);
    return e;
}

void weapons() {
    Input shoot;
    shoot.fire = true;
    auto shotgun = armed(Shotgun);
    shotgun.pitch = -1.47f;
    shotgun.step(shoot);
    assert(shotgun.floor < 0 && shotgun.velocity.y > 9.f && shotgun.shotgunFX > 0);
    assert(shotgun.charged && shotgun.run.loaded && !(shotgun.flags & Detonation));
    auto boost = armed(Shotgun);
    boost.floor = -1;
    boost.p += vec3(0, 3, 0);
    boost.velocity.z = -21;
    boost.yaw = 3.14159265f;
    boost.step(shoot);
    assert(boost.speed > 36 && boost.velocity.z < -36);
    for (int j = 0; j < 20; ++j)
        boost.step({});
    assert(boost.speed > 36);

    auto arc = armed(ArcCaster);
    // Hit the first by sight. The second and third are reached only by
    // chaining. The fourth is a reachable extra target beyond the limit.
    auto &first = place(arc, Kite, 19);
    auto &second = place(arc, Kite, 19, 9);
    auto &third = place(arc, Kite, 19, 18);
    auto &extra = place(arc, Kite, 19, 25);
    arc.step(shoot);
    assert(arc.arcCount == 3 && arc.arcFX && first.hp == 5 && second.hp == 6 && third.hp == 6);
    assert(first.stagger && second.stagger && third.stagger && extra.hp == 8 && !extra.stagger);

    auto line = armed(Harpoon);
    auto &target = place(line, Gunship, 34);
    line.step(shoot);
    assert(target.hp == 12 && line.harpoonFX && line.floor < 0 && line.velocity.z < -14);
    auto loot = armed(Harpoon);
    loot.run.loaded = false;
    place(loot, Hornet, 41);
    loot.step(shoot);
    assert(loot.run.kills == 1 && loot.run.scrap == 1 && loot.parts[0].age >= 3);
    assert(loot.lootFX && !loot.run.cash && loot.floor == 0);

    auto cloud = armed(Flak);
    cloud.step(shoot); // Deliberately miss and leave a cloud on the approach.
    assert(cloud.flakFX > .25f && !(cloud.flags & Kill));
    auto &dart = place(cloud, Dart, 22, 4.8f);
    auto &armor = place(cloud, Gunship, 22);
    cloud.step({});
    assert(!dart.hp && armor.hp == 15 && cloud.run.kills == 1);
    cloud.step({});
    assert(armor.hp == 15);
}

void bothHands() {
    Input both;
    both.fire = both.altFire = true;
    auto g = armed(Riveter, RailLance);
    auto &e = place(g, Gunship, 14);
    g.step(both);
    assert(e.hp == 9 && g.cool && g.altCool > .64f && g.shotFX && g.altShotFX);
    assert(glm::distance(g.tracer, g.altTracer) < .001f);
    for (int j = 0; j < 19; ++j)
        g.step({});
    g.step(both);
    assert(g.cool && g.altCool < .6f && g.altCool > .4f);
    // Holstering the riveter must not grant a free second rail shot.
    g.run.handsOut = 2;
    g.syncHands();
    assert(g.weapon == RailLance);
    g.step(both);
    assert(!(g.flags & Fire));
    for (int j = 0; j < 90; ++j)
        g.step({});
    both.altFire = false;
    g.step(both);
    assert((g.flags & Fire) && g.altCool > .64f);
    auto hidden = armed(Riveter, Harpoon);
    hidden.run.handsOut = 0;
    hidden.syncHands();
    hidden.trigger = 0;
    Input start;
    start.jump = true;
    hidden.step(start);
    assert(!hidden.weapon && hidden.wave > 0 && hidden.foes[0].hp);
}

// Real route, no translated player or artificial velocity. Run off the
// first nose, let the fleet climb away, then recover onto the next aircraft.
void saveTransfer() {
    Game g = stage(true);
    int elapsed = -1;
    bool caught = false;
    for (int tick = 0; tick < 560 && !g.dead && !g.last; ++tick) {
        if (elapsed < 0 && g.fallGrace > 0)
            elapsed = 0;
        Input input;
        input.f = 1;
        if (elapsed >= 0) {
            input.rocket = elapsed == 37 || elapsed == 47;
            if (elapsed >= 37) {
                input.x = sinf(.2617995f);
                input.f = cosf(.2617995f);
            }
            if (elapsed > 71) {
                vec3 toward = g.fleet[1].pose.p - g.p;
                vec3 aim = glm::normalize(vec3(toward.x, 0, toward.z));
                input.x = aim.x;
                input.f = -aim.z;
                input.dash = elapsed == 130;
                input.dive = elapsed > 130;
            }
            ++elapsed;
        }
        g.step(input);
        caught |= g.recoveryFX > 0 && g.p.y < g.fleet[0].pose.p.y - 17.f;
    }
    assert(caught && g.floor == 1 && g.last == 1 && !g.dead && !g.run.loaded && !g.fallGrace);
}

void styleScore() {
    Game g = stage(true);
    g.flags = Slide;
    g.style.tick(g, 0, 0);
    const int first = g.style.points;
    assert(first && g.style.chain == 1);
    g.style.tick(g, 0, 0);
    assert(g.style.points == first && g.style.chain == 1);
    g.flags = Perfect;
    for (int i = 0; i < 10; ++i) {
        g.last++;
        g.style.tick(g, g.last - 1, 0);
        g.flags = g.flags == Perfect ? Slide : Perfect;
    }
    assert(g.style.rank() > 2 && !g.run.cash && !g.run.scrap && !g.run.kills);
    auto saved = g;
    g.flags = Impact;
    g.style.tick(g, g.last, 0);
    assert(!g.style.chain && !g.style.points);
    g = saved;
    g.flags = 0;
    for (int t = 0; t < 560; ++t)
        g.style.tick(g, g.last, 0);
    assert(!g.style.chain && !g.style.remaining && !g.style.points);
}
} // namespace

int main() {
    impactOnly();
    proximity();
    timedBurst();
    lastChance();
    steer();
    weapons();
    bothHands();
    saveTransfer();
    styleScore();
    puts("Impact-only RPG, proximity, manual airburst, recovery, new weapons and dual fire passed");
}
