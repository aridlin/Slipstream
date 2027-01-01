#include "flight.hpp"
#include "rewind.hpp"
#include <string_view>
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

void localFalls() {
    // Both descending routes drop more than ten metres from the high
    // sling to the sixth deck. Approach from above without touching 4 or 5.
    for (int leg : {13, 21}) {
        Game g = stage(false);
        auto run = g.run;
        run.stage = leg;
        g.stage(run, 0);
        g.trigger = 99;
        g.last = 3;
        g.floor = -1;
        g.p = g.fleet[6].pose.p + vec3(0, .3f, 0);
        g.velocity.y = -1;
        g.fallGrace = timestep;
        assert(g.fleet[3].pose.p.y - g.p.y > 10.f);
        g.step({});
        assert(!g.dead && !g.fallGrace && g.last == 3 && g.floor < 0);
        for (int i = 0; i < 50 && g.floor < 0; ++i)
            g.step({});
        assert(g.floor == 6 && !g.dead);
    }

    // Clear the carrier nose still rising, then really fall out of reach.
    Game g = stage(false);
    g.floor = -1;
    g.p = g.fleet.back().pose.world({0, 5, -36});
    g.velocity.y = 5;
    g.step({});
    assert(!g.dead && !g.won && !g.fallGrace);
    for (int i = 0; i < 400 && !g.dead; ++i)
        g.step({});
    assert(g.dead && g.run.hearts > 0);

    // An ordinary glide below the line still uses exactly one grace window.
    auto drop = falling(false, 0);
    Input glide;
    glide.hold = true;
    drop.p.y -= 2;
    drop.step(glide);
    assert(drop.fallGrace == Game::fallWindow);
    for (int i = 1; i * timestep < Game::fallWindow; ++i)
        drop.step(glide);
    assert(!drop.dead);
    drop.step(glide);
    assert(drop.dead);
}

void lastTickRescue() {
    // An uncommitted single tap cannot stall the clock. The second tap on
    // its last tick must finish even as the draw takes us below 22 m.
    Game burst = falling(true, 0);
    burst.p.y -= 11.6f;
    burst.fallGrace = 1.5f * timestep;
    burst.step(press());
    auto single = burst;
    single.step({});
    assert(single.dead && single.run.loaded);
    burst.step(press());
    assert(!burst.dead && burst.airburstQueued);
    for (int i = 0; i < 10 && burst.airburstQueued; ++i)
        burst.step({});
    assert(!burst.dead && burst.recoveryFX && !burst.run.loaded && burst.velocity.y > 30);
    assert(burst.localDeckY() - burst.p.y > 22);
    for (int i = 0; i < 120; ++i)
        burst.step({});
    assert(!burst.dead && !burst.fallGrace);

    Game hook = armed(Harpoon);
    hook.floor = -1;
    hook.p += vec3(24, -16, 0);
    hook.fallGrace = timestep;
    auto &target = place(hook, Hornet, 24);
    target.start.y = target.pos.y += 15;
    hook.pitch = atan2f(15, 24);
    Input fire;
    fire.fire = true;
    hook.step(fire);
    // A harpoon is no longer a fall rescue, even on a lethal hit.
    assert(hook.dead && hook.harpoonTarget < 0 && hook.run.scrap == 1);

    // A buffered board wins on the last tick. Without it, a direct hit
    // still breaches the suit and may not consume a fall rescue.
    Game board = armed(Riveter);
    board.floor = -1;
    board.p += vec3(24, -14, 0);
    board.run.hearts = board.run.saves = 1;
    board.fallGrace = timestep;
    board.spawn(Dart, 1, 2)->pos = board.p + vec3(0, .8f, -.8f);
    auto hit = board;
    Input use;
    use.board = true;
    board.step(use);
    assert(board.onMissile() && !board.dead && !board.fallGrace && board.run.saves == 1);
    hit.step({});
    assert(hit.dead && !hit.run.hearts && hit.run.saves == 1);
}

void wreckRescue() {
    for (bool carrier : {false, true}) {
        Game g = stage(false);
        const int next = carrier ? int(g.fleet.size()) - 1 : 3;
        for (int i = 0; i < next; ++i)
            g.wreckCraft(i);
        g.run.saves = 1;
        g.floor = -1;
        g.p.y = -50;
        g.velocity = {};
        g.step({});
        assert(!g.dead && !g.run.saves && g.floor == next && g.fleet[next].wreck < 0);
        g.step({});
        assert(!g.won && !g.dead && g.floor == next);
    }
}

void reviveOnDeck() {
    // A co-op revive can follow a fatal hit while climbing or riding.
    // The old grip must not animate the runner on the rescue deck.
    Game g = stage(false);
    g.attach(3, {0, -4.f, 4.5f}, {0, .025f, 2.53f}, {0, -2.84f, 4.06f});
    g.rung = 2;
    g.stepHand = 1;
    g.stepQueue = 2;
    g.shiftTime = .12f;
    g.dead = true;
    g.rescue();
    assert(!g.dead && g.floor == 0 && g.mantle < 0 && !g.hands);
    assert(!g.rung && !g.stepHand && !g.stepQueue && !g.shiftTime && !g.stepUp);

    // A gunship must not take its former occupant down with it later.
    auto &ship = *g.spawn(Gunship, 1, 3);
    g.rideOn(int(&ship - g.foes.data()));
    assert(g.inCabin() && ship.boarded);
    g.dead = true;
    g.rescue();
    assert(g.ride < 0 && !ship.boarded && !g.clinging && g.floor == 0);
    ship.pilot = 0;
    ship.fall = 1.94f;
    g.crashTick(ship);
    assert(!g.dead && g.run.hearts && g.floor == 0);
}

void weapons() {
    Input shoot;
    shoot.fire = true;
    auto shotgun = armed(Shotgun);
    // Either hand fires on the same tick it is drawn.
    assert(shotgun.toggleHand(1) && !shotgun.weapon);
    assert(shotgun.toggleHand(1) && shotgun.weapon == Shotgun);
    shotgun.pitch = -1.47f;
    shotgun.step(shoot);
    assert(shotgun.floor < 0 && shotgun.velocity.y > 9.f && shotgun.shotgunFX > 0);
    assert(shotgun.charged && shotgun.run.loaded && !(shotgun.flags & Detonation));
    assert(shotgun.cool == 1.8f && shotgun.primaryDuration(Shotgun) == shotgun.cool);
    // Even the fastest reload with the slowest descent loses altitude.
    for (bool upgraded : {false, true}) {
        auto flight = armed(Shotgun);
        flight.floor = -1;
        flight.p += vec3(50, 40, 0);
        if (upgraded) flight.run.upgrades |= (1 << Overclock) | (1 << Sails);
        flight.pitch = -1.47f;
        Input repeat = shoot;
        repeat.hold = true;
        float lastHeight = flight.p.y;
        int shots = 0;
        for (int n = 0; n < 1100 && shots < 4; ++n) {
            flight.step(repeat);
            if (!(flight.flags & Fire)) continue;
            if (shots) assert(flight.p.y < lastHeight);
            lastHeight = flight.p.y;
            ++shots;
        }
        assert(shots == 4 && !flight.dead && flight.floor < 0);
    }
    // Firing with just the right hand must still use that hand's timer.
    auto right = armed(Riveter, Shotgun);
    right.run.upgrades |= 1 << Overclock;
    assert(right.toggleHand(1) && right.rightOnly());
    assert(right.toggleHand(2) && !right.weapon);
    assert(right.toggleHand(2) && right.rightOnly());
    right.step(shoot);
    assert(right.altCool == 1.8f / 1.4f && right.altCool == right.primaryDuration(Shotgun) && !right.cool);
    right.run.handsOut = 3;
    right.syncHands();
    Input both;
    both.fire = both.altFire = true;
    right.step(both);
    assert(right.cool == right.primaryDuration(Riveter) && right.altCool < 1.8f / 1.4f && !right.altShotFX);
    auto spread = armed(Shotgun);
    auto &close = place(spread, Kite, 6);
    auto &far = place(spread, Kite, 17);
    close.hp = far.hp = 8;
    spread.step(shoot);
    assert(close.hp == 0 && far.hp == 5 && spread.run.kills == 1);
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
    assert(target.hp == 12 && line.harpoonFX && line.floor == 0 && line.harpoonTarget == 0);
    auto loot = armed(Harpoon);
    loot.run.loaded = false;
    place(loot, Hornet, 41);
    loot.step(shoot);
    assert(loot.run.kills == 1 && loot.run.scrap == 1 && loot.parts[0].age >= 3);
    assert(loot.lootFX && !loot.run.cash && loot.floor == 0 && loot.harpoonTarget < 0);

    auto rail = armed(RailLance);
    auto &single = place(rail, Kite, 74);
    rail.step(shoot);
    assert(!single.hp && rail.run.kills == 1);
    auto pierce = armed(RailLance);
    auto &direct = place(pierce, Gunship, 25);
    auto &graze = place(pierce, Kite, 49, 2);
    pierce.step(shoot);
    assert(direct.hp == 8 && graze.hp == 2);

    auto cloud = armed(Flak);
    cloud.step(shoot); // Deliberately miss and leave a cloud on the approach.
    assert(cloud.flakFX == Game::flakLifetime && !(cloud.flags & Kill));
    auto &dart = place(cloud, Dart, 22, 4.8f);
    auto &armor = place(cloud, Gunship, 22);
    cloud.step({});
    assert(!dart.hp && armor.hp == 12 && cloud.run.kills == 1);
    cloud.step({});
    assert(armor.hp == 12);
    for (int n = 0; n < 39; ++n) cloud.step({});
    auto &late = place(cloud, Dart, 22, 6);
    assert(&late == &dart);
    cloud.step({});
    assert(!late.hp && cloud.run.kills == 2 && armor.hp == 12);

    auto fuse = armed(Flak);
    auto &edge = place(fuse, Gunship, 15, 5);
    auto &center = place(fuse, Gunship, 41);
    auto &wing = place(fuse, Kite, 41, 6);
    auto &outside = place(fuse, Kite, 41, 7);
    fuse.step(shoot);
    assert(edge.hp == 16 && center.hp == 12 && wing.hp == 6 && outside.hp == 8);
    fuse.step({});
    assert(center.hp == 12 && wing.hp == 6 && center.stagger && wing.stagger && !outside.stagger);
}

void harpoon() {
    auto aim = [](Game &g, int kind, vec3 delta) -> Enemy & {
        auto &e = place(g, kind, 0);
        e.pos = e.start = g.p + vec3(0, g.eyeHeight(), 0) + delta;
        g.yaw = atan2f(-delta.x, -delta.z);
        g.pitch = asinf(delta.y / glm::length(delta));
        return e;
    };
    Input fire;
    fire.fire = true;

    // Follow the moving chassis through a real approach. A single buffered
    // board press at launch should still work when the line draws tight.
    for (int kind : {Kite, Dart}) {
        for (auto delta : {vec3(30, 0, -42), vec3(-15, -12, -30), vec3(0, 15, -2)}) {
            auto g = armed(Harpoon);
            g.floor = -1;
            g.p += vec3(40, 18, 0);
            auto &target = aim(g, kind, delta);
            Input hook = fire;
            hook.board = true;
            g.step(hook);
            assert(g.harpoonTarget == 0 && target.hp && g.charged);
            if (delta.y < 0)
                assert(g.velocity.y < 0);
            for (int i = 0; i < 220 && g.ride < 0; ++i) {
                assert(g.harpoonTip() == target.pos);
                g.step({});
            }
            assert(g.ride == 0 && g.run.rides == 1 && !g.damage && !g.dead);
            g.step({});
            assert(g.harpoonTarget < 0 && g.harpoonFX <= Game::harpoonTail);
        }
    }

    // Hold on deck to bring a gunship close without leaving the deck.
    auto grounded = armed(Harpoon);
    auto &ship = aim(grounded, Gunship, {22, 3, -28});
    for (int i = 0; i < 115; ++i) {
        grounded.step(fire);
        assert(grounded.floor == 0 && !(grounded.flags & Leap));
    }
    assert(glm::distance(grounded.p, ship.pos) < 6.f);

    // Right-hand launches have their own overclock timer. A free hand
    // can still grab the gunship while the cable is extended.
    auto cabin = armed(Riveter, Harpoon);
    cabin.run.handsOut = 2;
    cabin.run.upgrades |= 1 << Overclock;
    cabin.syncHands();
    cabin.floor = -1;
    cabin.p += vec3(40, 18, 0);
    aim(cabin, Gunship, {22, 0, -28});
    cabin.step(fire);
    assert(cabin.harpoonRight && !cabin.cool && cabin.altCool == .86f / 1.4f);
    Input grip;
    grip.grab = true;
    for (int i = 0; i < 200 && cabin.ride < 0; ++i)
        cabin.step(grip);
    assert(cabin.inCabin() && cabin.clinging && cabin.leftReach());

    // A lethal hit salvages once and drops the line immediately.
    auto kill = armed(Harpoon);
    kill.run.loaded = false;
    auto &victim = aim(kill, Hornet, {22, 0, -28});
    kill.step(fire);
    assert(kill.harpoonTarget < 0 && kill.floor == 0 && kill.run.scrap == 1);
    auto &other = aim(kill, Hornet, {-35, 2, -15});
    assert(&victim == &other);
    for (int n = 0; n < 30; ++n) kill.step({});
    assert(kill.run.scrap == 1 && kill.run.kills == 1 && kill.floor == 0);

    // Another weapon can finish a surviving target while the line is out.
    // Reusing its slot for the very same model must not retarget the reel.
    auto live = armed(Harpoon);
    auto &kite = aim(live, Kite, {12, 3, -38});
    live.step(fire);
    live.step(fire);
    assert(live.harpoonTarget == 0);
    live.destroy(kite);
    assert(&place(live, Kite, 17, -34) == &kite && live.harpoonTarget < 0);
    live.step({});
    assert(live.floor == 0 && live.harpoonFX <= Game::harpoonTail);

    // Reeling and releasing either trigger leave the jump arc unchanged.
    for (int layout = 0; layout < 3; ++layout) {
        auto swing = layout ? armed(Riveter, Harpoon) : armed(Harpoon);
        if (layout == 1) assert(swing.toggleHand(1));
        swing.floor = -1;
        swing.p += vec3(55, 24, 0);
        auto &pulled = aim(swing, Kite, {16, 5, -45});
        auto control = swing;
        const float initial = glm::distance(pulled.pos, swing.p);
        Input hold;
        swing.handInput(hold, layout == 0, layout != 0);
        for (int n=0; n<24; ++n) { swing.step(hold); control.step({}); }
        assert(glm::distance(pulled.pos, swing.p) < initial - 6.f);
        assert(swing.harpoonTarget == 0 && swing.p == control.p);
        Input cut;
        cut.fire = layout == 2;  // Firing the other gun must not keep reeling.
        swing.step(cut);
        assert(swing.harpoonTarget < 0 && swing.harpoonFX <= Game::harpoonTail);
        control.step({});
        assert(swing.velocity == control.velocity && swing.p == control.p);
    }

    // A cable cannot stop the fall timer even with a surviving target.
    auto falling = armed(Harpoon);
    falling.floor = -1;
    falling.p += vec3(40, -16, 0);
    falling.fallGrace = timestep;
    aim(falling, Kite, {0, 3, -18});
    falling.step(fire);
    assert(falling.dead && falling.foes[0].hp > 0 && falling.harpoonTarget == 0);

    // A target beneath the launch deck never pulls the boots through it.
    auto deck = armed(Harpoon);
    auto &below = aim(deck, Kite, {.2f, -9, -.8f});
    deck.step(fire);
    assert(deck.harpoonTarget < 0 && below.hp == below.plating());
    for (int i = 0; i < 270; ++i) {
        deck.step({});
        auto local = deck.fleet[0].pose.local(deck.p);
        assert(local.y >= roof(deck.fleet[0].hull(), local.x, local.z) - .01f);
    }
    assert(!deck.harpoonFX && !deck.dead && deck.floor == 0);
}

void bothHands() {
    Input both;
    both.fire = both.altFire = true;
    auto g = armed(Riveter, RailLance);
    auto &e = place(g, Gunship, 14);
    g.step(both);
    assert(e.hp == 7 && g.cool && g.altCool > .64f && g.shotFX && g.altShotFX);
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

void styleMeter() {
    Game g = stage(true);
    for (int i = 0; i < int(Game::Style::thresholds.size()); ++i) {
        g.style.remaining = Game::Style::window;
        g.style.points = Game::Style::thresholds[i];
        assert(g.style.rank() == i && g.style.progress() == (i == 7 ? 1.f : 0.f));
    }
    g.style = {};
    auto takedown = [](Game state, int floor, float speed) {
        state.floor = floor;
        state.speed = speed;
        ++state.run.kills;
        state.style.tick(state, 0, state.run.kills - 1);
        return state.style;
    };
    auto walk = takedown(g, 0, 0);
    auto sprint = takedown(g, 0, 22);
    auto air = takedown(g, -1, 22);
    assert(walk.tenths == 10 && sprint.tenths > walk.tenths && air.tenths > sprint.tenths);

    // Independent awards from one frame keep separate labels and scores.
    g.floor = -1;
    g.speed = 22;
    g.flags = Spring | Burst | Boost | Detonation;
    g.run.kills = 1;
    g.style.tick(g, 0, 0);
    auto &s = g.style;
    assert(s.chain == 4 && s.tenths == 30 && s.flash && s.pulse);
    assert(std::string_view(s.feed[0].name) == "AIRBORNE KILL");
    assert(std::string_view(s.feed[1].name) == "ROCKET JUMP");
    assert(std::string_view(s.feed[2].name) == "AIR DASH");
    assert(std::string_view(s.feed[3].name) == "SPRINGBOARD");
    int total = 0;
    for (auto a : s.feed)
        total += a.points;
    assert(total == s.score() && !g.run.scrap && !g.run.cash && g.run.kills == 1);
    g.flags = 0;
    auto repeat = takedown(g, -1, 22);
    assert(repeat.tenths < s.tenths && repeat.feed[1].type == s.feed[0].type);

    Rewind tape;
    tape.record(g);
    for (int i = 0; i < 180; ++i)
        s.tick(g, 0, 1);
    assert(s.score() == total && !s.flash && !s.pulse);
    for (int i = 0; i < 215; ++i)
        s.tick(g, 0, 1);
    assert(s.score() < total && s.score() > 0 && !s.feed[0].life);
    g = tape.ago(0);
    assert(s.score() == total && s.flash && s.feed[3].life == Game::Style::notice);
    g.flags = Saved;
    s.tick(g, 0, 1);
    assert(!s.chain && !s.points && !s.feed[0].life && s.tenths == 10);
    g.flags = Burst;
    s.tick(g, 0, 1);
    assert(!s.chain); // same air dash still spent
    g.last = 1;
    s.tick(g, 0, 1);
    assert(s.chain == 1);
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
    localFalls();
    lastTickRescue();
    wreckRescue();
    reviveOnDeck();
    steer();
    weapons();
    harpoon();
    bothHands();
    saveTransfer();
    styleScore();
    styleMeter();
    puts("RPG, local fall checks, last-tick recovery, wreck rescue, weapons, dual fire and style meter passed");
}
