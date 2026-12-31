#include "flight.hpp"

void Game::stage(Run campaign, int mode) {
    generate(campaign.nextSeed(), mode);
    run = campaign;
    weapon = run.stage >= 3 || run.gun > 1 ? run.gun : 0;
    extra = run.has(Booster);
}
void Game::explode(vec3 at, float scale) {
    sparks[shard++ % sparks.size()] = {at, 0, scale};
    flags |= Blast;
}
void Game::spawn(int type, float side, float seconds) {
    for (auto &e : foes)
        if (!e.hp) {
            e = {};
            e.kind = type;
            e.side = side;
            e.duration = seconds;
            e.hp = type == Hornet ? 2 : type == Kite ? 4 : type == Dart ? 2 : 5;
            e.start = e.pos = p + vec3(side * (type == Dart ? 10.f : 14.f),
                                       type == Kite       ? 3.5f
                                       : type == Splitter ? 8.f
                                                          : 6.f,
                                       -(type == Dart ? 59.f : 39.f));
            e.yaw = 3.14159f;
            return;
        }
}
bool Game::inReach(const Enemy &e) const {
    return e.hp > 0 && e.mountable() && ride < 0 && mantle < 0 && floor < 0 &&
           glm::distance(p, e.pos) < radius() && p.y > e.pos.y - .58f;
}
void Game::rideOn(int index) {
    ride = index;
    rideTime = 0;
    rideGoal = min(int(fleet.size()) - 1, last + 1);
    // Take the first intact aircraft still ahead, even after a late grab.
    while (rideGoal < int(fleet.size()) - 1 &&
           (fleet[rideGoal].wreck >= 0 || fleet[rideGoal].pose.p.z > p.z - 4))
        rideGoal++;
    Enemy &e = foes[ride];
    e.entry = e.pos;
    mountPoint = p;
    rideLength = clamp((p.z - fleet[rideGoal].pose.p.z) / (e.kind == Dart ? 44.f : 31.f), .63f, 1.65f);
    run.rides++;
    run.scrap += 3;
    flags |= Board;
    charged = extra = true;
    hang = buffer = 0;
    gliding = diving = false;
    dashLeft = 0;
    floor = mantle = -1;
    velocity = {};
    carry = {};
    kicked = false;
}
void Game::rideTick(Input i) {
    rideTime += timestep;
    auto &e = foes[ride];
    float u = sat(rideTime / rideLength);
    auto &deck = fleet[rideGoal];
    float h = e.kind == Kite ? .39f : .34f;
    vec3 end = deck.pose.world({0, 1.02f, deck.compact() ? .72f : 3.72f});
    vec3 start = e.entry + wind * rideTime;
    e.pos = glm::mix(start, end, u) + vec3(0, 3.8f * sinf(u * 3.141593f), 0);
    e.yaw = atan2f(start.x - end.x, start.z - end.z);
    e.pitch = .25f * cosf(u * 3.14159f);
    e.bank = e.side * .4f * sinf(6.28318f * u);
    p = glm::mix(mountPoint + wind * rideTime, e.pos + vec3(0, h, 0), ease(rideTime / .135f));
    speed = glm::distance(end, start) / rideLength;
    roll = e.bank * .23f;
    if ((i.jump && rideTime > .10f) || u >= 1) {
        bool jump = u < 1;
        velocity = jump ? vec3(-sinf(yaw) * 21.f, 10.8f, -cosf(yaw) * 21.f) : vec3(0, -5, -4);
        flags |= Leap;
        ride = -1;
        e.hp = 0;
        takeoffFX = .24f;
        roll = 0;
        if (jump) {
            dashFX = .2f;
            explode(e.pos, .41f);
        }
    }
}
void Game::strike(Enemy &e) {
    int id = e.deck;
    bool shield = run.has(Insulator) && dashLeft > 0;
    bool onDeck = id >= 0 && (floor == id || mantle == id);
    bool direct = glm::distance(p + vec3(0, .84f, 0), e.pos) < (e.kind == Dart ? 3.9f : 2.55f);
    if (!shield && onDeck && canWreck(e, id)) {
        fleet[id].wreck = 0;
        floor = mantle = -1;
        hang = .24f;
        grace = .22f;
        charged = true;
        velocity.y = max(velocity.y, 3.25f);
        carry = {};
        grip = 0;
        explode(fleet[id].pose.p, 2.4f);
    }
    if (!shield && damage <= 0 && direct && ride < 0) {
        flags |= Impact;
        if (run.shields > 0)
            run.shields--;
        else
            run.hearts -= e.kind == Dart ? 2 : 1;
        damage = 1.1f;
        chain = 0;
        bounce = .18f;
        if (run.hearts <= 0) {
            run.hearts = 0;
            dead = true;
        }
    }
    explode(e.pos, e.kind == Dart ? 1.5f : 1.f);
    e.hp = 0;
}
void Game::combat(Input i) {
    constexpr float dt = timestep;
    auto fade = [](float &f) { f = max(0.f, f - timestep); };
    fade(cool);
    fade(damage);
    fade(hitFX);
    fade(shotFX);
    fade(pulseFX);
    fade(pulseCD);
    fade(rideBuffer);
    if (i.board)
        rideBuffer = .19f;
    tracer += dt * wind;
    for (auto &b : sparks)
        if (b.age < 1.6f) {
            b.age += dt;
            b.p += wind * dt;
        }
    if (!weapon || dead || won)
        return;
    if (ride >= 0) {
        fade(dashFX);
        fade(padFX);
        fade(perfectFX);
        fade(landingFX);
        fade(takeoffFX);
        rideTick(i);
    }
    if (run.stage >= 3 && started && last >= trigger && last + 1 < int(fleet.size())) {
        float s = (seed + wave) % 2 ? 1.f : -1.f;
        int n = run.stage;
        int type = wave == 0 ? (n == 3   ? Hornet
                                : n == 4 ? Kite
                                : n == 5 ? Dart
                                         : Splitter)
                             : int((wave + seed) % min(4, n - 1));
        if (n == 3 && type > 1)
            type = Kite;
        if (n == 4 && type == Splitter)
            type = Dart;
        spawn(type, s, (type == Dart ? 2.36f : type == Splitter ? 3.9f : 3.05f) - .09f * difficulty);
        if (n == 6 && wave % 2)
            spawn(Hornet, -s, 3.45f);
        trigger = last + (n == 3 ? 3 : 2);
        wave++;
    }
    auto destroy = [&](Enemy &e) {
        run.kills++;
        run.scrap += run.has(Bloodhound) ? 3 : 1;
        e.hp = 0;
        hitFX = .19f;
        flags |= Kill;
        explode(e.pos, e.kind == Hornet ? .74f : 1.04f);
    };
    if (i.pulse && pulseCD == 0 && mantle < 0) {
        pulseFX = .40f;
        pulseCD = run.has(Capacitor) ? 3.f : 6.f;
        flags |= Pulse;
        for (int k = 0; k < int(foes.size()); k++) {
            auto &e = foes[k];
            if (e.hp && ride != k && glm::distance(p, e.pos) < 16)
                destroy(e);
        }
    }
    if (i.fire && cool <= 0 && mantle < 0) {
        flags |= Fire;
        shotFX = .16f;
        cool = (weapon == 2 ? .52f : weapon == 3 ? .65f : .128f) / (run.has(Overclock) ? 1.4f : 1);
        vec3 dir = sight(), eye = p + vec3(0, 1.59f, 0);
        float range = weapon == 2 ? 25.f : 102.f, nearest = range;
        int first = -1;
        tracer = eye + dir * range;
        for (int k = 0; k < int(foes.size()); k++) {
            auto &e = foes[k];
            if (!e.hp || ride == k)
                continue;
            vec3 delta = e.pos - eye;
            float depth = glm::dot(delta, dir);
            float radius = (e.kind == Hornet ? .82f
                            : e.kind == Dart ? .76f
                                             : 1.42f) +
                           depth * (weapon == 2   ? .245f
                                    : weapon == 3 ? .049f
                                                  : .056f);
            if (depth <= 0 || depth > range || glm::length(delta - dir * depth) > radius)
                continue;
            if (depth < nearest) {
                first = k;
                nearest = depth;
                tracer = e.pos;
            }
            if (weapon != 1) {
                hitFX = .12f;
                e.hit = .11f;
                e.hp -= weapon == 3 ? 6 : depth < 14 ? 5 : 3;
                if (e.hp <= 0)
                    destroy(e);
            }
        }
        if (weapon == 1 && first >= 0) {
            auto &e = foes[first];
            e.hit = .1f;
            hitFX = .12f;
            if (--e.hp <= 0)
                destroy(e);
        }
    }
    for (int k = 0; k < int(foes.size()); k++) {
        auto &e = foes[k];
        if (e.hp <= 0 || k == ride)
            continue;
        float old = e.remaining();
        e.age += dt;
        fade(e.hit);
        e.start += wind * dt;
        e.aim += wind * dt;
        float left = e.remaining(), u = sat(e.age / e.duration);
        if (!e.locked) {
            e.aim = p + vec3(0, .82f, 0);
            if (left < .72f) {
                e.locked = true;
                e.deck = floor >= 0 ? floor : mantle;
                e.aim += vec3(velocity.x, 0, velocity.z) * .18f;
            }
        }
        // Curving approach, then a short committed pass. A late move lets
        // the pilot evade. Jumping also decouples the deck from the strike.
        float arc = sinf(u * 3.14159265f);
        vec3 drift(e.side * arc * (e.kind == Dart ? 1.4f : 5.7f) * cosf(u * 6.28318f),
                   arc * (e.kind == Kite     ? -1.6f
                          : e.kind == Hornet ? 1.7f
                                             : 0.f),
                   0);
        vec3 next = glm::mix(e.start, e.aim, u) + drift;
        vec3 travel = next - e.pos - wind * dt;
        e.yaw = atan2f(-travel.x, -travel.z);
        e.bank = e.side * .48f * sinf(9 * u);
        e.pitch = clamp(atan2f(travel.y, glm::length(vec2(travel.x, travel.z))), -.6f, .6f);
        e.pos = next;
        if (e.kind == Splitter && old > 1.85f && left <= 1.85f) {
            for (float side : {1.f, -1.f}) {
                spawn(Hornet, side, 2.1f + side * .31f);
                for (auto &child : foes)
                    if (child.hp && child.kind == Hornet && child.age == 0 && child.side == side) {
                        child.start = child.pos = e.pos + vec3(side * .76f, -.35f, 0);
                        break;
                    }
            }
            e.hp = 0;
            explode(e.pos, .75f);
            continue;
        }
        if (rideBuffer > 0 && inReach(e)) {
            rideOn(k);
            rideBuffer = 0;
            continue;
        }
        if (left <= 0)
            strike(e);
        if (dead)
            break;
    }
}
void Game::step(Input i) {
    tick(i);
    rescueFX = max(0.f, rescueFX - timestep);
    if (!won && !dead)
        combat(i);
    if (dead && run.saves && run.hearts > 0) {
        run.saves--;
        dead = false;
        rescueFX = 1.25f;
        int j = last;
        while (j > 0 && fleet[j].wreck >= 0)
            j--;
        if (fleet[j].wreck >= 0)
            j = min(last + 1, int(fleet.size()) - 1);
        auto &plane = fleet[j];
        floor = j;
        mantle = ride = -1;
        grip = 0;
        land(j, 0);
        p = plane.pose.world({0, roof(plane.hull(), 0, 0), 0});
        velocity = carry = {};
        yaw = plane.pose.yaw;
        pitch = -.25f;
        damage = 1;
        charged = true;
        kicked = false;
        speed = hang = dashLeft = buffer = roll = 0;
        flags |= Saved;
    }
}
