// A captured gunship leaves the hostile slot pool. The pilot controls one
// centre of mass in formation space. A gunner attaches to that pilot, never
// a local wave index (pilots can trigger the same wave seconds apart).
bool Game::captureReady() const {
    return linked && team.dual && peerLive && !dead && !won && inCabin() &&
           !foes[ride].pilot && !foes[ride].stolen && team.other.role != Team::Pilot &&
           foes[ride].encounter >= 0;
}
bool Game::canJoinLift() const {
    if (!linked || !team.dual || !peerLive || team.other.role != Team::Pilot ||
        team.other.fuel <= .65f || aboard() || dead || won || mantle >= 0 || ride >= 0 ||
        unhook > 0 || reel.latched || summon > 0 || harpoonTarget >= 0)
        return false;
    const auto hand = peerPos + team.other.rail() + vec3(0, 1.15f, 0);
    return glm::distance(p, hand) <= 21.f && clearReach(*this, hand);
}
void Game::takeControls(Enemy &e) {
    auto &l = team.seat;
    l = {Team::Pilot, e.encounter, int(e.side), Team::fuelTime, vec3(-e.side * 1.8f, 4.f, -8.f)};
    // Retire this encounter exactly once without spawning salvage or
    // awarding a second kill when the partner catches up with the wave.
    inflicted[e.encounter] = e.plating();
    e.hp = 0;
    e.boarded = false;
    ride = -1;
    team.evaded = false;
    team.launched = team.shots = 0;
    team.mount = team.struck = 0;
    team.pull = 0;
    roll = 0;
    clinging = false;
    flags |= Couple | Snap;
}
void Game::leaveLift() {
    auto &l = team.seat;
    velocity = l.v + vec3(-6.f * l.side - 8.f * sinf(yaw), 10.f, -8.f * cosf(yaw));
    if (team.drill) {
        team.released = true;
        team.other = {};
        peerLive = false;
    }
    l = {};
    team.bridge = false;
    team.mount = team.pull = roll = rideBuffer = rotorHeat = 0;
    spinning = false;
    charged = true;
    unhook = .68f;
    takeoffFX = dashFX = .27f;
    flags |= Leap | Uncouple;
}
void Game::liftTick(Input i) {
    auto &l = team.seat;
    const auto &other = team.other;
    const bool drive = l.role == Team::Pilot;
    // At simultaneous grabs the host wins. Stale/left peers can never
    // pin a gunner in midair or teleport one to a later helicopter.
    bool separated = drive ? (other.role == Team::Pilot && team.guest)
                           : (other.role != Team::Pilot || l.id != other.id || glm::distance(p, peerPos) > 31.f);
    if ((!peerLive && !team.bridge) || separated || i.jump || i.dash || (l.fuel -= timestep) <= 0) {
        p += wind * timestep;
        leaveLift();
        return;
    }
    vec3 destination;
    if (drive) {
        yaw = clamp(std::remainder(yaw, 6.283185f), -1.46f, 1.46f);
        pitch = clamp(pitch, -.87f, .63f);
        // The rotor has inertia. Braking buys a partner time to board.
        vec3 desire(14.f * i.x, clamp(pitch * 16.f, -7.f, 8.f), -9.f - 11.f * i.f);
        // Follow the convoy height envelope, looking ahead for fins and
        // rising decks. Keep the rig clear even when the pilot looks down.
        float low = -1000.f;
        for (const auto &d : fleet) {
            vec3 gap = p - d.pose.p;
            if (d.wreck >= 0 || abs(gap.x) > 24 || gap.z < -18 || gap.z > 32)
                continue;
            low = max(low, d.pose.p.y + (d.heli() ? 14.f : d.finned() ? 6.8f : 4.1f));
        }
        float ceiling = max(fleet[last].pose.p.y + 24.f, low + 9.f);
        desire.y = clamp(desire.y, clamp((low - p.y) * 4.f, -7.f, 10.f),
                         clamp((ceiling - p.y) * 3.f, -7.f, 10.f));
        if (p.z - fleet.back().pose.p.z < 9.f) desire.z = max(0.f, desire.z);
        for (int j = 0; j < 3; ++j)
            l.v[j] = moveTo(l.v[j], desire[j], timestep * (j == 1 ? 30.f : 39.f));
        destination = p + (wind + l.v) * timestep;
    } else {
        // The pintle stops at the hull. The nose and the outboard
        // hemisphere stay in its firing arc, the cockpit stays clear.
        yaw = l.side * clamp(l.side * std::remainder(yaw, 6.283185f), -.09f, 3.03f);
        l.fuel = min(l.fuel, other.fuel);
        l.v = other.v;
        // The cable retracts before the mounted weapon becomes available.
        // Track the observed pilot rather than integrating remote inputs.
        vec3 drift = p + wind * timestep, gap = peerPos + l.rail() - drift;
        float range = glm::length(gap);
        destination = drift + gap * min(1.f, 55.f * timestep / max(.001f, range));
        if (range < .45f && team.mount < .4f) {
            team.mount = .4f;
            flags |= Couple;
        }
    }
    vec3 safe = rideContact(destination);
    p = safe;
    if (glm::distance(safe, destination) > .08f) {
        leaveLift();
        return;
    }
    if (drive)
        team.mount = min(.4f, team.mount + timestep);
    velocity = l.v;
    speed = glm::length(vec2(l.v.x, l.v.z));
    roll = l.bank();
}

// Two intercepts per captured ship. Both clients derive the attack from
// the pilot's fuel clock and share damage through the existing wave ledger.
// Campaign hulls occupy 0..47. A gunship is always the lead in its wave.
void Game::launchCover() {
    const auto &s = team.seat;
    if (!peerLive || s.id < 0 || s.id >= 48 || team.other.id != s.id ||
        (flyingLift() ? team.other.role != Team::Gunner : !onRail()) ||
        rules.enemiesPct <= 0 || rules.peaceful)
        return;
    const float clock = Team::fuelTime - s.fuel;
    for (int pass = 0; pass < (rules.enemiesPct < 100 ? 1 : 2); ++pass) {
        const float age = clock - (pass ? 4.85f : 1.95f);
        const int id = 48 + 2 * (s.id / 3) + pass;
        if (age < 0 || age > .95f || (team.launched & (1 << pass)) ||
            inflicted[id] + allyHits[id] >= 2)
            continue;
        if (auto *e = spawn(Hornet, -s.side, 2.25f)) {
            e->pattern = Enemy::Pursuer;
            e->encounter = id;
            e->age = age;
            e->start = e->pos = (flyingLift() ? p : peerPos) + vec3(12 * e->side, 4, -35);
            team.launched |= 1 << pass;
        }
    }
}

void Game::coverTick(Enemy &e) {
    auto &s = team.seat;
    const bool pilot = flyingLift();
    if (!aboard() || (!peerLive && !team.bridge) || team.other.id != s.id ||
        e.encounter / 2 != 24 + s.id / 3 ||
        (pilot ? team.other.role != Team::Gunner : !onRail())) {
        e.hp = 0;
        return;
    }
    const vec3 hub = (pilot ? p : peerPos) + vec3(0, 1.6f, 0);
    e.age += timestep;
    e.hit = max(0.f, e.hit - timestep);
    e.start += wind * timestep;
    if (!e.locked) {
        // Sweep across the open door, then commit to the current course.
        // Once the nose drops, the pilot can break the lock with a bank.
        constexpr float dive = .83f;
        const float t = sat(e.age / (e.duration - dive));
        const float arc = sinf(t * 3.141593f);
        e.pos = hub + vec3(e.side * (12.f - 6.f * t + 2.f * arc),
                          2.4f - 1.7f * t + (e.encounter % 2 ? 3.f : -2.f) * arc,
                          -35.f + 19.f * t);
        e.bank = e.side * (.4f - t * .8f);
        if (e.remaining() <= dive) {
            e.locked = true;
            e.entry = e.pos;
            e.aim = hub + s.v * e.remaining();
        }
    } else {
        e.entry += wind * timestep;
        e.aim += wind * timestep;
        e.pos = glm::mix(e.entry, e.aim, sat(1 - e.remaining() / .83f));
        e.bank *= .975f;
    }
    if (e.remaining() > 0) return;
    e.hp = 0;
    if (glm::distance(hub, e.pos) >= 3.f) {
        team.evaded = true;
        // A broad bank is still a successful escape, but only a pass
        // close to the skin earns a directional fly-by.
        if (glm::distance(hub, e.pos) <= 5.85f)
            bulletPast(e.pos, hub + glm::normalize(e.pos - hub) * 3.f);
    } else if (pilot || team.drill == Team::Gunner) {
        // The hull absorbs the impact. Only the pilot debits the tank.
        s.fuel = max(0.f, s.fuel - .9f);
        team.struck = .62f;
        flags |= Stress;
        explode(e.pos, 1.3f);
    }
}

// In offline practice the instructor flies a shallow weave or covers
// the first pass. All state is captured with the 144 Hz flight samples.
void Game::drillTick() {
    auto &a = team;
    if (a.drill == Team::Pilot && flyingLift()) {
        a.other = a.seat;
        a.other.role = Team::Gunner;
        peerPos = p + a.seat.rail();
        for (auto &e : foes) {
            if (!e.hp || e.pattern != Enemy::Pursuer || e.encounter != 50)
                continue;
            a.otherShots = clamp(1 + int((e.age - .58f) * 18), 0, 7);
            if (a.otherShots >= 7)
                allyHits[e.encounter] = e.plating();
        }
    } else if (a.drill == Team::Gunner && aboard()) {
        a.other.fuel = max(0.f, a.other.fuel - timestep);
        const float u = Team::fuelTime - a.other.fuel;
        a.other.v = vec3(3.f * sinf(1.7f * u), sinf(u * 1.6f), -12.f);
        peerPos += a.other.v * timestep;
        if (!onRail()) {
            yaw = moveTo(yaw, .32f, 4.f * timestep);
            pitch = moveTo(pitch, .06f, 4.f * timestep);
        }
    }
}
