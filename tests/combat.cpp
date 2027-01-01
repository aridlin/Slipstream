#include "flight.hpp"
#include <cassert>
#include <cstdio>
#include <string_view>

namespace {
Game stage(int s) {
    Run run;
    run.begin(1, {});
    run.stage = s;
    Game g;
    g.stage(run, 0);
    return g;
}
void checkCrash(int kind, int idx, bool wreck) {
    Game g = stage(5);
    int hearts = g.run.hearts;
    g.floor = idx;
    g.p = g.fleet[idx].pose.p;
    Enemy e;
    e.pos = g.p;
    e.kind = kind;
    e.deck = idx;
    e.hp = 2;
    g.strike(e);
    assert(g.run.hearts == hearts - (kind == Dart ? 2 : 1));
    assert(wreck == (g.fleet[idx].wreck >= 0));
    if (wreck) {
        assert(g.floor < 0 && g.hang > 0);
        Input jump;
        jump.jump = true;
        g.step(jump);
        assert(g.velocity.y > 9 && g.floor < 0);
    }
    Game left = stage(5);
    left.floor = -1;
    e.pos = left.p + vec3(0, 0, 9);
    left.strike(e);
    assert(left.fleet[idx].wreck < 0 && left.run.hearts == 3);
}
// Use the attached state from a real wave. Test another input on the
// very next tick, and a simultaneous rip/launch after the grip settles.
void drawCut(Game g, bool rip = false) {
    const int target = g.ride, shard = g.shard, parts = g.nextPart;
    const int hearts = g.run.hearts, kills = g.run.kills, drones = g.run.drones;
    const int chain = g.style.chain;
    const int payout = 3 + int(g.run.kit == Run::Leech) + int(g.run.has(Bloodhound));
    const int balance = g.run.scrap + payout - (g.run.loaded ? 0 : 3);
    Input jump;
    jump.jump = true;
    jump.grab = jump.fire = rip;
    g.step(jump);
    constexpr int events = Kill | Board | Katana | Leap | Blast;
    assert((g.flags & events) == events && !(g.flags & Impact));
    assert(g.katanaFX == Game::katanaTime && g.velocity.y > 10);
    assert(g.ride < 0 && !g.clinging && !g.tearing && !g.foes[target].hp);
    assert(g.shard == shard + 1 && g.nextPart == parts && g.run.hearts == hearts);
    assert(g.run.kills == kills + 1 && g.run.drones == drones + 1);
    assert(g.lootPoint == g.foes[target].pos && g.lootAmount == payout);
    assert(g.run.loaded && g.run.scrap == balance);
    assert(g.style.chain == chain + 1 && std::string_view(g.style.feed[0].name) == "DRAW CUT");
    Input reach;
    reach.grab = true;
    for (int i = 0; i < 72; ++i) {
        g.step(reach);
        assert(!(g.flags & Katana));
    }
    assert(g.katanaFX == 0 && g.run.kills == kills + 1 && g.run.scrap == balance);
    assert(g.nextPart == parts);
}

void boarding(int s, bool jump) {
    // Trigger the normal first wave at rest, then jump on its committed
    // final pass. Use only inputs from the playable simulation.
    Game g = stage(s);
    Input i;
    i.jump = true;
    g.step(i);
    assert(g.foes[0].kind == (s == 4 ? Kite : Dart));
    for (int j = 0; j < 1450 && g.foes[0].remaining() > .56f; j++)
        g.step({});
    i.board = true;
    g.step(i);
    i.jump = false;
    for (int j = 0; j < 90 && g.ride < 0; j++)
        g.step(i);
    assert(g.ride >= 0 && g.run.rides == 1 && g.extra);
    if (s == 4 && jump)
        drawCut(g);
    for (int j = 0; j < 41; j++)
        g.step({});
    if (jump) {
        i.jump = true;
        g.step(i);
        assert(g.ride == -1 && g.velocity.y > 10);
        if (s == 4)
            assert((g.flags & Katana) && g.lootAmount == 3 && g.run.scrap == 3);
        else
            assert(!(g.flags & Katana) && !g.katanaFX && !g.run.scrap && !g.run.kills);
    } else {
        for (int j = 0; j < 350 && !g.dead && g.floor < 0; j++)
            g.step({});
        assert(g.floor == 1 && g.last == 1 && !g.dead);
        assert(!g.run.kills && !g.run.scrap && !g.katanaFX);
    }
}

// Fly a real wave with only the player's keyboard and mouse controls.
// All three attack types must be catchable on a committed approach.
void snatch(int which) {
    Game g = stage(which);
    g.run.loaded = false;
    Input input;
    input.jump = true;
    g.step(input);
    for (int j = 0; j < 1450 && g.foes[0].remaining() > .56f; ++j)
        g.step({});
    input.grab = true;
    g.step(input);
    input.jump = false;
    for (int j = 0; j < 96 && g.ride < 0; ++j)
        g.step(input);
    assert(g.clinging && g.ride == 0 && !g.dead);
    if (which == 3 || which == 4)
        drawCut(g);
    for (int j = 0; j < 24; j++)
        g.step(input);
    assert(g.clinging && g.ride == 0 && g.p.y < g.foes[0].pos.y);
    int hearts = g.run.hearts;
    if (which == 3 || which == 4) {
        Game bonuses = g;
        bonuses.run.kit = Run::Leech;
        bonuses.run.upgrades |= 1 << Bloodhound;
        drawCut(bonuses, which == 3);
    }
    if (which == 3) {
        input.fire = true;
        g.step(input);
        assert(g.run.loaded && !g.run.scrap && g.reloadFX > 0 && g.lootAmount == 3);
        assert(g.run.kills == 1 && g.run.drones == 1 && g.run.cash == 0);
        assert(g.flags & Kill);
    } else {
        input.grab = which == 5;
        input.jump = which == 5;
        g.step(input);
        assert(g.run.rides == 1 && !g.run.loaded && !g.run.scrap);
    }
    assert(!g.clinging && g.ride < 0 && !g.foes[0].hp);
    assert(!g.katanaFX && !(g.flags & Katana));
    assert(g.run.hearts == hearts && g.velocity.y > 10 && (g.flags & Leap));
}

void rockets() {
    Input f;
    f.rocket = true;
    auto launch = [&](Game &v) {
        v.step(f);
        assert(v.summon > 0 && !v.rocket.active && v.run.loaded);
        for (int tick = 0; tick < 66 && v.summon > 0; tick++)
            v.step({});
        assert(!v.summon);
    };
    // The launcher is usable before the starting gun arrives.
    auto g = stage(1);
    g.pitch = -1.38f;
    launch(g);
    for (int j = 0; j < 8 && g.rocket.active; ++j)
        g.step({});
    assert(!g.run.loaded && !g.rocket.active && g.blastFX > 0 && !g.weapon);
    assert(g.started && g.floor < 0 && g.velocity.y > 12 && (g.flags & Leap));
    assert(g.fleet[0].wreck >= 0 && (g.flags & Detonation));
    auto deck = stage(1);
    auto &craft = deck.fleet[0];
    deck.rocket.pos = deck.p + craft.pose.rot[1] * 4.8f;
    deck.detonate();
    assert(craft.wreck < 0 && deck.floor == 0);
    deck.rocket.pos = deck.p + craft.pose.rot[1] * 1.6f;
    deck.detonate();
    assert(craft.wreck >= 0 && deck.floor == -1 && deck.hang > 0);
    deck.rocket.pos = deck.fleet.back().pose.p;
    deck.detonate();
    assert(deck.fleet.back().wreck < 0);
    auto weak = stage(1);
    auto &small = weak.fleet[2];
    small.style = 4;
    small.climb = 0;
    weak.rocket.pos = small.pose.world({0, roof(small.hull(), 0, 0) + 3.35f, 0});
    weak.detonate();
    assert(small.wreck >= 0 && weak.floor == 0);
    auto air = stage(1);
    air.run.airburst = true;
    air.pitch = .15f;
    air.run.scrap = 4;
    launch(air);
    assert(air.run.loaded && air.run.scrap == 1 && air.reloadFX > 0 && air.rocket.active);
    for (int j = 0; j < 17; ++j)
        air.step({});
    assert(air.rocket.count > 12);
    air.step(f);
    assert(!air.rocket.active && air.blastFX > 0 && air.run.loaded && air.run.scrap == 1);
    // Two targets in the blast settle a single contract and leave two cores.
    Game blast = stage(3);
    blast.trigger = 8;
    blast.yaw = 0;
    blast.pitch = .17f;
    for (float side : {-1.f, 1.f}) {
        blast.spawn(Hornet, side, 2.4f);
        auto &e = blast.foes[side < 0 ? 0 : 1];
        e.pos = e.start = blast.p + vec3(side, 5.3f, -26.f);
    }
    launch(blast);
    assert(blast.rocket.active && blast.rocket.target >= 0 && !blast.run.loaded);
    for (int j = 0; j < 90 && blast.rocket.active; ++j)
        blast.step({});
    assert(!blast.rocket.active && blast.run.kills == 2 && blast.run.drones == 2);
    assert(blast.run.scrap == 0 && blast.nextPart == 2);
    assert(blast.run.cash == blast.run.bounty(Run::Mission));
    for (int j = 0; j < 460; ++j)
        blast.step({});
    assert(blast.parts[0].age >= 3.f && !blast.run.scrap);
    assert(blast.run.cash == blast.run.bounty(Run::Mission));
}

void boardingAndRecoil() {
    Game g = stage(12);
    g.trigger = 99;
    auto &e = *g.spawn(Gunship, 1.f, 4);
    g.p.y += 7;
    g.floor = -1;
    g.started = true;
    e.pos = g.p + vec3(1.7f, 1.52f, -3.6f);
    Input hand;
    hand.grab = true;
    g.step(hand);
    assert(g.inCabin() && e.boarded);
    for (int k = 0; k < 69; ++k)
        g.step({});
    assert(!g.clinging && g.run.rides == 1);
    auto stay = g;
    while (stay.rideTime < 1.39f)
        stay.step({});
    assert(stay.run.hearts == 2 && !stay.dead);
    Input jump;
    jump.jump = true;
    stay.step(jump);
    assert(!stay.inCabin() && !stay.foes[0].boarded && stay.foes[0].pilot == 3);
    assert(!stay.katanaFX && !stay.run.kills && !stay.run.scrap);
    Input fire;
    fire.fire = true;
    for (int k = 0; k < 55 && e.pilot; ++k)
        g.step(fire);
    assert(e.pilot == 0 && e.fall > 0);
    stay = g;
    for (int k = 0; k < 300 && !stay.dead; k++)
        stay.step({});
    assert(stay.dead && stay.run.kills == 1);
    Input rip;
    rip.board = true;
    for (int k = 0; k < 64; ++k)
        g.step(rip);
    assert(g.run.rotary && e.stolen && g.run.scrap == 1);
    g.step(jump);
    assert(!g.inCabin() && g.velocity.y > 8 && !g.dead);
    for (int k = 0; k < 245; ++k)
        g.step({});
    assert(g.run.kills == 1 && e.hp == 0);
    g = stage(12);
    g.trigger = 99;
    g.floor = -1;
    g.p.y += 13;
    g.run.rotary = true;
    g.run.scrap = 1;
    g.pitch = -1.569f;
    for (int k = 0; k < 72; k++)
        g.step(rip);
    assert(!g.run.scrap && g.run.belt == 72 && g.spinning && g.velocity.y > -.6f && g.velocity.y < 0);
    for (int k = 0; k < 22; k++)
        g.step({});
    assert(g.run.belt == 72);
    g.pitch = 0;
    g.yaw = 3.14159f;
    for (int k = 0; k < 72; k++)
        g.step(rip);
    assert(g.velocity.z < -27 && g.velocity.z > -28 && g.run.belt == 0 && g.spinning);
    g.step(rip);
    assert(!g.spinning && !g.run.scrap);

    auto armed = stage(12);
    armed.trigger = 99;
    armed.run.rotary = true;
    armed.run.scrap = 1;
    armed.yaw = armed.pitch = 0;
    // A single real round moves the boots before traction catches.
    auto deck = armed;
    const auto start = deck.fleet[0].pose.local(deck.p);
    deck.step(rip);
    assert((deck.flags & Volley) && deck.velocity.z > 3 && deck.run.belt == 143);
    for (int k = 0; k < 12; ++k)
        deck.step({});
    assert(deck.floor == 0 && deck.fleet[0].pose.local(deck.p).z > start.z + .04f);
    assert(deck.speed < .01f && deck.run.belt == 143);
    // Repeated taps pay the same fuel, cadence and damage as a burst.
    auto taps = armed;
    auto &target = *taps.spawn(Gunship, 1, 4.f);
    target.pos = taps.p + vec3(0, taps.eyeHeight(), -10);
    int rounds = 0, contacts = 0, health = target.hp;
    for (int k = 0; k < 144; ++k) {
        taps.flags = 0;
        taps.rotaryTick(rip);
        rounds += bool(taps.flags & Volley);
        contacts += bool(taps.flags & Contact);
        taps.rotaryTick({});
    }
    assert(!taps.run.scrap && !taps.run.belt && rounds == 18 && contacts == 6 && health - target.hp == 6);
    armed.floor = -1;
    armed.p.y += 24;
    auto fall = armed;
    fall.velocity.y = -12;
    fall.pitch = -1.47f;
    rip.hold = true;
    for (int k = 0; k < 72; ++k)
        fall.step(rip);
    assert(!fall.gliding && fall.velocity.y > -5 && fall.velocity.y < -3);
    auto strafe = armed;
    strafe.yaw = 1.570796f;
    for (int k = 0; k < 144; ++k) {
        strafe.step(rip);
        assert(strafe.speed <= 48.01f);
    }
    assert(strafe.velocity.x > 47.9f && abs(strafe.velocity.z) < .02f);
    puts("Gunship entry, bailout, directional recoil, descent braking and 144-tick split belt passed");
}

void rocketJumps() {
    // All timing is relative to the real catch and release, without seeding
    // a launch velocity, faking a hit or skipping any stages of the draw.
    enum Timing { NoJump, Early, AtSnap, AtRelease };
    auto shoot = [](Timing when, float pitch = -1.47f, float run = 0, bool slide = false) {
        Game g = stage(1);
        g.pitch = pitch;
        for (int tick = 0; tick < 90; ++tick) {
            Input input;
            input.rocket = tick == 0;
            input.jump = (when == Early && tick == 0) || (when == AtSnap && (g.flags & Snap)) ||
                         (when == AtRelease && g.summon > 0 && g.summon <= timestep);
            input.f = run;
            input.dive = slide && tick >= 34;
            g.step(input);
            if (g.flags & Detonation)
                break;
        }
        assert((g.flags & Detonation) && (g.flags & Leap) && (g.flags & Boost));
        assert(!g.run.loaded && !g.rocket.active && g.fleet[0].wreck >= 0);
        assert(!g.dead && g.floor < 0 && !g.hang && !g.buffer && !g.slideTime && g.charged);
        return g;
    };
    const Game basic = shoot(NoJump);
    const Game snap = shoot(AtSnap);
    const Game peak = shoot(AtRelease);
    assert(basic.velocity.y > 14 && snap.velocity.y > basic.velocity.y + 3);
    assert(peak.velocity.y > 21 && peak.velocity.y > snap.velocity.y);
    assert(shoot(Early).velocity.y < snap.velocity.y && peak.rocketJumpWindow == 0);
    assert(glm::length(vec2(basic.velocity.x, basic.velocity.z)) < .1f);
    assert(glm::length(basic.carry) < 2);

    // Check ascent and the actual ballistic apex over a moving, shattered deck.
    auto height = [](Game g) {
        float y = g.p.y;
        for (int tick = 0; g.velocity.y > 0 && tick < 170; ++tick) {
            g.step({});
            assert(!g.dead && g.floor < 0 && !(g.flags & (Touch | Leap)));
        }
        assert(g.velocity.y <= 0);
        return g.p.y - y;
    };
    assert(height(peak) > 2 * height(basic));

    Game late = basic;
    assert(late.rocketJumpWindow > 0);
    for (int tick = 0; tick < 4; ++tick)
        late.step({});
    Input jump;
    jump.jump = true;
    late.step(jump);
    assert(late.velocity.y > 18 && late.velocity.y < peak.velocity.y && late.rocketJumpWindow == 0);
    assert(!late.buffer && (late.flags & Boost));
    const float speed = late.velocity.y;
    late.step({});
    late.step(jump);
    assert(late.velocity.y < speed && !(late.flags & Boost));
    late = basic;
    for (int tick = 0; tick < 16; ++tick)
        late.step({});
    late.step(jump);
    assert(late.rocketJumpWindow == 0 && late.velocity.y < basic.velocity.y && !(late.flags & Boost));

    // Keep an existing sprint or slide, and let an angled shot add speed
    // in the opposite direction. A straight shot leaves the air dash usable.
    auto runner = shoot(AtRelease, -1.47f, 1);
    auto sliding = shoot(AtRelease, -1.47f, 1, true);
    auto backward = shoot(AtRelease, -.94f, -1);
    assert(runner.velocity.z < -15 && sliding.velocity.z < runner.velocity.z - 2);
    assert(sliding.velocity.y > 20 && backward.velocity.z > 21);
    Input dash;
    dash.dash = true;
    dash.f = 1;
    runner.step(dash);
    assert((runner.flags & Burst) && runner.velocity.z < -30 && runner.velocity.y > 20);
}

void recover() {
    auto g = stage(4);
    g.trigger = 8;
    g.run.loaded = false;
    g.spawn(Kite, 1.f, 2.f);
    g.foes[0].hp = 3; // A previously damaged airframe.
    g.foes[0].pos = g.p + vec3(0, 1.6f, -3.f);
    Input i;
    i.pulse = true;
    g.step(i);
    assert(!g.run.scrap && !g.run.cash && g.nextPart == 1);
    // Standing over a wreck or merely jumping past should not pay anything.
    i.pulse = false;
    i.grab = true;
    g.step(i);
    assert(!g.run.scrap);
    i.grab = false;
    i.jump = true;
    g.step(i);
    assert(!g.run.scrap && g.recoverable(g.parts[0]));
    Game bonus = g;
    i.grab = true;
    i.jump = false;
    g.step(i);
    assert(g.run.scrap == 2 && !g.run.loaded && !g.run.cash);
    for (int j = 0; j < 48; ++j)
        g.step(i);
    assert(g.run.scrap == 2 && !g.run.loaded);
    bonus.run.upgrades |= 1 << Bloodhound;
    bonus.step(i);
    assert(!bonus.run.scrap && bonus.run.loaded && bonus.reloadFX > 0);
    assert(bonus.lootAmount == 3 && !bonus.run.cash);

    Game cluster = stage(5);
    cluster.trigger = 99;
    cluster.floor = -1;
    cluster.p.y += 15;
    cluster.run.kit = Run::Leech;
    cluster.run.loaded = false;
    cluster.run.upgrades |= 1 << Bloodhound;
    cluster.spawn(Hornet, 1.f, 2.f);
    auto point = cluster.p + vec3(0, 1.4f, -2);
    cluster.foes[0].pos = point;
    cluster.destroy(cluster.foes[0], false);
    assert(cluster.lootAmount == 1 && cluster.run.scrap == 1);
    cluster.parts[1] = {point + vec3(0,0,-1), {}, 0, Gunship};
    cluster.parts[2] = {point, {}, 3, Kite};
    cluster.step(i);
    // Leech + a Hornet and a Gunship with Bloodhound, minus one reload.
    assert(cluster.run.loaded && cluster.run.scrap == 4 && cluster.lootAmount == 7);
    assert(cluster.reloadFX > 0 && cluster.lootPoint == cluster.parts[0].pos);
    cluster.step(i);
    assert(cluster.run.scrap == 4);
    for (int hands = 0; hands < 4; ++hands) {
        Game fly = stage(5);
        fly.trigger = 99;
        fly.run.gun = Riveter;
        fly.run.second = Shotgun;
        fly.run.handsOut = hands;
        fly.syncHands();
        fly.floor = -1;
        fly.p.y += 20;
        fly.parts[0] = {fly.p + vec3(0,1.4f,-1), vec3(0,0,180), 0, Kite};
        Input grip;
        fly.handInput(grip, hands != 1, hands == 1);
        fly.step({});
        fly.step({});
        assert(!fly.run.scrap);
        fly.step(grip);
        assert(fly.run.scrap == (hands == 3 ? 0 : 2));
        if (hands != 3) assert(fly.leftReach() == (hands != 1));
        fly.parts[1] = {fly.p + vec3(0,1.4f,-1), vec3(0,0,180), 0, Kite};
        for (int j = 0; j < 20; ++j) fly.step({});
        assert(!fly.recoverable(fly.parts[1]));
        fly.step(grip);
        assert(fly.run.scrap == (hands == 3 ? 0 : 2));
    }
}

// Armour changes the time to kill, without changing the riveter's damage.
void heavyThreats() {
    Game g = stage(4);
    g.trigger = 99;
    g.spawn(Kite, 1, 1.5f);
    assert(g.foes[0].duration >= 4.f && g.foes[0].hp == 8);
    g.foes[0].pos = g.foes[0].start = g.p + vec3(3, 3, -8);
    Input i;
    i.pulse = true;
    g.step(i);
    assert(g.foes[0].hp == 4 && g.foes[0].stagger > 1.48f && !g.run.kills);

    Game missile = stage(5);
    missile.trigger = 99;
    missile.spawn(Dart, 1, 1.5f);
    auto &m = missile.foes[0];
    for (int tick = 0; tick < 640; ++tick)
        missile.step({});
    assert(!missile.dead && m.hp > 0 && m.age > 4.f);
    // Dodge across the old line, then wait. The same projectile must turn,
    // reacquire the deck and hit the runner on the new course.
    missile.p = missile.fleet[0].pose.world({-8, roof(0, -8, 0), 0});
    for (int tick = 0; tick < 600 && m.hp > 0; ++tick)
        missile.step({});
    assert(!m.hp && missile.run.hearts == 1 && missile.fleet[0].wreck >= 0);

    auto flight = stage(4);
    flight.trigger = 99;
    flight.spawn(Gunship, 1, 2);
    auto &heli = flight.foes[0];
    bool fired = false, warning = false, miss = false;
    for (int tick = 0; tick < 380; ++tick) {
        flight.step({});
        if (heli.locked && !heli.volley)
            warning = true;
        if (!heli.muzzle)
            continue;
        fired = true;
        miss |= glm::distance(heli.shot, flight.p + vec3(0, .89f, 0)) > 2;
    }
    assert(warning && fired && miss && heli.hp == 16 && flight.run.hearts == 2);
    // A single well-aimed round must bring a full strength gunship down.
    auto intercept = stage(4);
    intercept.trigger = 99;
    intercept.spawn(Gunship, -1, 2);
    auto &e = intercept.foes[0];
    for (int tick = 0; tick < 210 && e.hp; ++tick) {
        auto delta = e.pos - intercept.p - vec3(0, 1.59f, 0);
        intercept.yaw = atan2f(-delta.x, -delta.z);
        intercept.pitch = atan2f(delta.y, glm::length(vec2(delta.x, delta.z)));
        Input launch;
        launch.rocket = tick == 20;
        intercept.step(launch);
    }
    assert(!e.hp && intercept.run.kills == 1 && !intercept.run.drones && !intercept.run.loaded &&
           !intercept.rocket.active && intercept.run.hearts == 3);
    auto abort = stage(4);
    Input draw;
    draw.rocket = true;
    abort.step(draw);
    assert(abort.summon > 0);
    abort.attach(0, {2, -1, 4}, {1, 0, 4}, {1.91f, -1, 4});
    Input grip;
    grip.grab = true;
    abort.step(grip);
    assert(!abort.summon && abort.run.loaded && !abort.rocket.active);
}
void gunCounter() {
    Run late;
    late.begin(7, {});
    late.stage = 21;
    late.upgrades = (1 << PulseLens) - 1;
    late.second = RailLance;
    late.cash = 1000;
    late.restock();
    for (int id : late.offers) assert(id >= PulseLens && !late.rank(id));
    for (int id = PulseLens; id < FirstRig; ++id) {
        int base = late.cost(id);
        for (int level = 1; level <= 7; ++level) {
            late.offers[0] = id;
            assert(late.cost(id) == base + 2 * (level - 1));
            assert(late.buy(0) && late.rank(id) == level);
        }
        late.offers[0] = id;
        assert(!late.buy(0));
    }
    for (int id = PulseLens; id < FirstRig; ++id) assert(late.rank(id) == 7);
    unsigned seen = 0;
    for (unsigned seed = 0; seed < 96; ++seed) {
        for (int stop = 1; stop < stages; stop += 2) {
            Run r;
            r.begin(seed, {});
            r.hearts = 2;
            r.cash = 100;
            r.stage = stop;
            r.restock();
            if (stop == 1)
                assert(r.offers[0] == Rail);
            if (stop == 3)
                assert(r.offers[0] == Scatter && r.cost(Scatter) == 9);
            if (stop == 29) {
                assert(!r.canReroll() && !r.buy(3) && r.cash == 100);
                for (int slot = 0; slot < 3; ++slot)
                    assert(r.offers[slot] == -1 && !r.buy(slot));
                continue;
            }
            for (int shuffle = 0; shuffle <= 2; ++shuffle) {
                for (int id : r.offers) {
                    assert(id >= 0 && id < Count && r.canOrder(id));
                    assert(std::count(r.offers.begin(), r.offers.end(), id) == 1);
                    if (r.floormart())
                        assert(Run::model(id) > 0);
                    else
                        assert(Run::model(id) < 0 || id == Rail);
                    seen |= 1u << id;
                }
                // Restored offers and keyboard shortcuts must follow the
                // same eligibility rules as newly displayed inventory.
                auto wrong = r;
                wrong.offers[0] = r.floormart() ? Overclock : Scatter;
                assert(!wrong.buy(0) && wrong.cash == r.cash && !wrong.pendingGun && !wrong.second);
                if (r.floormart()) {
                    auto sale = r;
                    int gun = sale.marketGun(0);
                    sale.cash = sale.cost(sale.offers[0]) - 1;
                    assert(!sale.buy(0));
                    ++sale.cash;
                    assert(sale.buy(0) && !sale.cash && sale.pendingGun == gun && !sale.second);
                    sale.cash = 100;
                    assert(!sale.buy(3) && !sale.buy(0) && sale.cash == 100);
                    sale.stage = std::min(stop + 4, 29);
                    sale.pickup();
                    sale.restock();
                    assert(sale.gun == gun && sale.second == Riveter && !sale.pendingGun);
                    assert(!sale.buy(0) && !sale.buy(3) && sale.cash == 100);
                    assert(sale.sell(2) && sale.gun == gun && sale.cash == 102);
                    assert(sale.buy(0) == (sale.stage < 29));
                }
                assert(r.buy(3) == (shuffle < 2));
            }
        }
    }
    assert(seen == (1u << Count) - 1);
    puts("Gun counter and salvage stock, price, rerolls, blocked purchases, pickup and resale passed");
}
void flightRules() {
    static_assert(FlightRules{}.mode() == FlightRules::Standard);
    auto assist = FlightRules::preset(FlightRules::Assist);
    auto expert = FlightRules::preset(FlightRules::Expert);
    Game g;
    g.rules = assist;
    for (int n = 1; n <= stages; ++n) {
        auto reference = stage(n);
        g.stage(reference.run, 0);
        assert(g.rules == assist && reference.fleet.size() == g.fleet.size());
        for (size_t j = 0; j < g.fleet.size(); ++j)
            assert(g.fleet[j].base == reference.fleet[j].base && g.fleet[j].style == reference.fleet[j].style);
    }
    g.retry();
    assert(g.rules == assist);

    // Vary threat timing without altering the aircraft's world drift.
    auto firstAttack = [](int kind, int interval) {
        Game g = stage(4);
        g.rules.attackPct = interval;
        g.trigger = 99;
        g.spawn(kind, 1, 2);
        for (int t = 1; t <= 900; ++t) {
            g.combat({});
            if (g.flags & (Volley | Blast))
                return t;
        }
        return -1;
    };
    for (int kind : {Hornet, Gunship, Harrier, Mortar}) {
        int quick = firstAttack(kind, 50), base = firstAttack(kind, 100), late = firstAttack(kind, 200);
        assert(quick > 0 && abs(quick * 2 - base) <= 2 && abs(late - base * 2) <= 2);
    }
    for (int ms : {0, 1100, 3000}) {
        auto vulnerable = stage(4);
        vulnerable.rules.immunityMs = ms;
        Enemy attacker;
        attacker.pos = vulnerable.p + vec3(3, 0, 0);
        vulnerable.hitRunner(attacker);
        assert(vulnerable.damage == ms / 1000.f && vulnerable.run.hearts == 2);
        vulnerable.hitRunner(attacker);
        assert(vulnerable.run.hearts == (ms ? 2 : 1));
    }
    for (int multiplier : {50, 100, 200}) {
        auto slow = stage(4);
        slow.floor = -1;
        slow.rules.timeSlipPct = multiplier;
        float duration = multiplier / 50.f;
        assert(slow.timeSlipDuration() == duration);
        assert(abs(slow.timeStep(duration / 2, true) - duration * .175f) < .0001f && slow.yb == .5f);
        assert(abs(slow.timeStep(duration, true) - duration * .675f) < .0001f && !slow.yb);
        slow.run.kit = Run::Cryostat;
        assert(slow.timeSlipDuration() == 2 * duration);
    }

    // Independent fractional damage follows each target through a replay
    // and is cleared when that slot is reused.
    g = stage(3);
    g.rules = expert;
    auto &a = *g.spawn(Hornet, 1, 3);
    auto &b = *g.spawn(Hornet, -1, 3);
    assert(!g.primaryHit(a, 1) && a.hp == 2);
    Game snapshot = g;
    assert(!g.primaryHit(b, 1) && b.hp == 2);
    assert(!g.primaryHit(a, 1) && a.hp == 1);
    assert(!snapshot.primaryHit(snapshot.foes[0], 1) && snapshot.foes[0].hp == a.hp);
    assert(g.primaryHit(a, 1));
    assert(g.spawn(Hornet, 1, 3) == &a && !a.hullFraction);
    g.rules.damagePct = 200;
    assert(g.primaryHit(a, 1));

    g = stage(4);
    g.floor = -1;
    g.pitch = g.yaw = 0;
    auto &kite = *g.spawn(Kite, 1, 3);
    kite.pos = g.p + vec3(0, 0, -4.5f);
    auto &part = g.parts.front();
    part.age = 0;
    part.pos = g.p + vec3(0, 1.41f, -6);
    assert(!g.inReach(kite) && !g.grabbable(kite) && !g.recoverable(part));
    g.rules = assist;
    assert(g.inReach(kite) && g.grabbable(kite) && g.recoverable(part));

    auto waves = [](int percent) {
        Game g = stage(3);
        g.rules.enemiesPct = percent;
        g.started = true;
        int contacts = 0;
        for (int i = 0; i < 4; ++i) {
            g.foes = {};
            g.trigger = 0;
            g.combat({});
            for (auto &e : g.foes)
                contacts += e.hp > 0;
            if (g.foes[1].hp)
                assert(g.foes[1].arrival > 0 && g.foes[1].pos != g.foes[0].pos);
        }
        return contacts;
    };
    assert(waves(0) == 0 && waves(50) == 2 && waves(100) == 4 && waves(150) == 6 && waves(200) == 8);
    // Turning off ordinary arrivals cannot remove the required finale.
    auto finale = stage(stages);
    finale.rules.enemiesPct = 0;
    finale.started = true;
    finale.combat({});
    assert(finale.flagship && finale.bossShielded() && finale.foes[0].kind == Cathedral);
    finale.foes[0].pistol = 0;
    finale.combat({});
    assert(!finale.foes[3].hp);
}
} // namespace
int main() {
    flightRules();
    gunCounter();
    {
        auto g = stage(12);
        g.trigger = 99;
        g.pitch = -1.47f;
        g.yaw = -.73f;
        auto &e = *g.spawn(Gunship, 1.f, 4);
        for (int j = 0; j < 250; ++j)
            g.step({});
        for (int j = 0; j < 300 && !g.inCabin(); ++j) {
            Input i{};
            i.f = 1;
            i.rocket = j == 0;
            i.jump = g.summon > 0 && g.summon <= timestep;
            if (g.rocketCarry > 0) {
                i.grab = true;
                vec3 d = e.pos - g.p - vec3(0, 1.4f, 0);
                g.yaw = atan2f(-d.x, -d.z);
                g.pitch = asinf(d.y / glm::length(d));
            }
            g.step(i);
        }
        assert(g.inCabin());
    }
    for (int kind = Harrier; kind <= Scythe; ++kind) {
        for (int evade = 0; evade < 2; ++evade) {
            Game g = stage(10);
            g.trigger = 99;
            auto &e = *g.spawn(kind, 1.f, 3);
            int hearts = g.run.hearts;
            for (int j = 0; j < 395; ++j) {
                g.p+=wind*timestep; // Step the test target in the convoy frame.
                if (evade && e.locked) {
                    if (kind == Scythe)
                        g.slidePose = 1;
                    if (kind == Winch)
                        g.dashLeft = .1f;
                    if (kind == Harrier && g.p.x < 4)
                        g.p.x += 8;
                }
                g.combat({});
            }
            if (kind == Winch) {
                if (evade)
                    assert(!e.volley && e.pistol > 0);
                else
                    assert(e.volley && g.velocity.x > 5);
            } else
                assert(g.run.hearts == hearts - 1 + evade);
        }
    }
    heavyThreats();
    for (float side : {-1.f, 1.f}) {
        for (int kind = Hornet; kind <= Scythe; ++kind) {
            auto g = stage(5);
            g.trigger = 99;
            auto &foe = *g.spawn(kind, side, 3, true);
            assert(foe.arrival > 0 && !foe.locked);
            if (kind == Hornet)
                assert(foe.pos.y < g.p.y - 20);
            if (kind == Kite)
                assert(foe.pos.z < g.p.z - 150);
            if (kind == Dart)
                assert(foe.mounted() && glm::distance(foe.pos, foe.fighter) < 5);
            int booms = 0;
            for (int j = 0; j < 440; ++j) {
                vec3 from = foe.pos;
                g.step({});
                booms += bool(g.flags & Flyby);
                if (foe.arrival > 0)
                    assert(glm::distance(from, foe.pos) < 2.5f && !foe.locked && !foe.volley);
            }
            assert(foe.arrival == 0 && !foe.mounted() && booms == (kind == Dart));
        }
    }
    {
        auto g = stage(6);
        assert(g.timeStep(.10f, true) == .10f && !g.slowed);
        g.floor = -1;
        g.p.y += 4;
        assert(abs(g.timeStep(.1f, true) - .035f) < .001f && g.slowed);
        g.charged = g.extra = false;
        Input dash;
        dash.dash = true;
        g.step(dash);
        assert(g.flags & Burst);
        assert(abs(g.yb - .70f) < .001f && !g.echoReady && g.run.lives == 2);
        g.dashLeft = 0;
        g.step(dash);
        assert(!(g.flags & Burst));
        g.timeStep(1.7f, true);
        assert(g.yb == 0 && g.timeStep(.1f, true) == .1f && !g.slowed);
        g.land(1, 0);
        assert(g.yb == .25f && g.echoReady);
    }
    snatch(3);
    snatch(4);
    snatch(5);
    rockets();
    rocketJumps();
    boardingAndRecoil();
    recover();
    checkCrash(Hornet, 0, false);
    checkCrash(Hornet, 2, true);
    checkCrash(Kite, 3, true);
    checkCrash(Kite, 0, false);
    checkCrash(Dart, 0, true);
    checkCrash(Dart, 5, true);
    checkCrash(Dart, 9, false);
    boarding(4, false);
    boarding(5, false);
    boarding(4, true);
    boarding(5, true);
    for (int i = 1; i <= 2; i++) {
        auto g = stage(i);
        for (int j = 0; j < 500; j++) {
            Input input;
            input.jump = j == 0;
            g.step(input);
        }
        assert(g.wave == 0 && !g.dead);
    }
    for (int gun = 1; gun <= 3; gun++) {
        auto g = stage(4);
        g.weapon = gun;
        g.spawn(Kite, 1, 2.4f);
        g.foes[0].pos = g.p + vec3(0, 1.59f, 0) + g.sight() * 9.f;
        Input fire;
        fire.fire = true;
        g.step(fire);
        assert((g.flags & Fire) && g.cool > 0 && g.shotFX > 0);
        assert(g.run.kills == int(gun == RailLance) && g.foes[0].hp == (gun == RailLance ? 0 : gun == Shotgun ? 3 : 7));
    }
    auto g = stage(4);
    g.spawn(Hornet, 1, 2.4f);
    g.foes[0].pos = g.p + vec3(0, 0, -12);
    Input emp;
    emp.pulse = true;
    g.step(emp);
    assert(g.run.kills == 1 && g.pulseCD > 0);
    g.step(emp);
    assert(!(g.flags & Pulse));
    g.run.saves = 1;
    g.p.y = -50;
    g.floor = -1;
    g.step({});
    assert(!g.dead && g.run.saves == 0 && g.floor == 0);
    g.p.y = -50;
    g.floor = -1;
    g.step({});
    assert(g.dead);
    auto j = stage(1);
    j.run.upgrades |= 1 << JumpJets;
    Input leap;
    leap.jump = true;
    j.step(leap);
    for (int k = 0; k < 69; k++)
        j.step({});
    j.step(leap);
    assert(j.velocity.y > 8 && j.kicked);
    j.step(leap);
    assert(!(j.flags & Spring));
    auto end = stage(1);
    end.floor = end.last = 9;
    end.p = end.fleet.back().pose.world({0, 0, 4});
    end.step({});
    assert(!end.won);
    end.p = end.fleet.back().pose.world({0, 0, 1.43f});
    end.step({});
    assert(end.won);
    for (int n = 0; n < 128; n++) {
        Run r;
        r.begin(n, {});
        for (int k = 1; k <= stages; k++) {
            r.stage = k;
            r.deliver(10, 11, 3);
            r.cash = 100;
            for (int j = 0; j < 3; j++) {
                int id = r.offers[j];
                if (id < 0)
                    continue;
                assert(id < Count);
                bool available=r.canOrder(id);
                assert(r.buy(j)==available);
                if(available && !r.pendingGun) assert(!r.buy(j));
            }
            if (r.floormart() && !r.takingOrders())
                assert(!r.buy(3));
            else
                assert(r.buy(3) && r.buy(3) && !r.buy(3));
        }
        assert(r.book.convoys == 1 && r.book.bestStage == stages);
    }
    Run profile;
    profile.begin(7, {24, 1, 6});
    assert(profile.saves == 1 && profile.capacity == 4 && profile.scrap == 2);
    puts("Grabbing, RPG, rocket jumps, salvage, boarding, damage, gear, shop and extraction passed");
}
