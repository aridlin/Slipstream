// Once the relay pair is down, a player who wants the close route can
// fire their boarding hook into the exposed iris. Staying on the convoy and
// shooting the core still works, including from the final transport.
int Game::hookTarget() const {
    if (!flagship || bossDown || bossShielded() || rules.peaceful || ride >= 0 || mantle >= 0 || unhook > 0 ||
        spinning || harpoonTarget >= 0 || reel.latched || last + 1 >= int(fleet.size()))
        return -1;
    const vec3 eye = p + vec3(0, eyeHeight(), 0);
    for (int k = 0; k < int(foes.size()); ++k) {
        const auto &h = foes[k];
        if (h.kind != Cathedral || h.hp <= 0 || h.boarded)
            continue;
        vec3 ray = h.pos - eye;
        float range = glm::length(ray);
        if (range > .1f && range < clamp(rules.reach(29.f), 24.f, 36.f) &&
            glm::dot(ray, sight()) > .934f * range && clearReach(*this, h.pos))
            return k;
    }
    return -1;
}

void Game::grappleCore(int index) {
    auto &h = foes[index];
    rideOn(index);
    ++run.rides;
    breach = {};
    breach.camera = {yaw, pitch};
    breach.initialYaw = h.yaw;
    h.boarded = true;
    h.locked = false;
    h.stagger = h.muzzle = rideBuffer = summon = 0;
    airburstQueued = false;
    flags |= Catch | Couple;
    // The pilot banks over the next pair of stations before the cut.
    // Aim the escape at an intact landing surface rather than a fork gap.
    int first = rideGoal;
    for (int j = first; j < min(first + 4, int(fleet.size())); ++j) {
        auto &d = fleet[j];
        if (d.wreck >= 0 || d.stress > 0 || d.breakaway)
            continue;
        rideGoal = j;
        if (j > first && !d.compact())
            break;
    }
    const auto &goal = fleet[rideGoal];
    breach.exitHeight = max(h.pos.y, goal.base.y + 9.4f);
    for (int j = max(0, last); j < rideGoal; ++j)
        breach.exitHeight = max(breach.exitHeight, fleet[j].base.y + (fleet[j].heli() ? 17.4f : 6.f));
}

void Game::coreTick(Enemy &h, Input i) {
    constexpr float dt = timestep, pi = 3.14159265f;
    const float climb = ease(rideTime / .53f);
    h.age += dt;
    const float tilt = breach.armed ? ease((1.7f - breach.escape) / 1.7f) : 0;
    h.yaw = breach.initialYaw + std::remainder(pi - breach.initialYaw, 2 * pi) * climb;
    h.pitch = -.048f * cosf(rideTime * 2.7f) - .14f * tilt;
    h.bank = .11f * sinf(rideTime * 2.46f) + .47f * tilt;
    const auto &deck = fleet[rideGoal];
    vec3 destination = deck.pose.p + vec3(2.2f * sinf(rideTime), 0, deck.style == 5 ? 32.f : 24.f);
    destination.y = breach.exitHeight + .42f * sinf(rideTime * 2) - tilt * 2.2f;
    h.pos = glm::mix(h.entry + wind * rideTime, destination, ease((rideTime - .32f) / 1.93f));
    // Gain clearance before the wing passes the rotor disc, not halfway
    // through the transfer. Keep the deck below the player's approach arc.
    h.pos.y=std::lerp(h.entry.y,destination.y,ease(rideTime/.53f));
    mat3 axis(Y(h.yaw) * X(h.pitch) * Z(h.bank));
    grabPoint = h.pos + axis * vec3(0, 2.88f, -4.7f);
    if (rideTime < .53f) {
        yaw = breach.camera.x + std::remainder(-breach.camera.x, 2 * pi) * climb;
        pitch = std::lerp(breach.camera.y, -.19f, climb);
    } else {
        // The narrow catwalk has rails. Input is relative to the camera.
        vec2 input(i.x * cosf(yaw) - i.f * sinf(yaw), i.x * sinf(yaw) + i.f * cosf(yaw));
        vec2 desired = input * (8.4f / max(1.f, glm::length(input)));
        breach.v = glm::mix(breach.v, desired, dt * 12.8f);
        auto old = breach.at;
        breach.at = glm::clamp(breach.at + breach.v * dt, vec2(-1.22f, -4.86f), vec2(1.22f, 3.02f));
        speed = glm::length(breach.at-old)/dt;
        gait += speed * dt;
        stride += speed * dt;
        if (stride > 2.05f) {
            stride = 0;
            flags |= Foot;
        }
    }
    vec3 point = h.pos + axis * vec3(-breach.at.x, 2.83f, breach.at.y);
    p = glm::mix(mountPoint + wind * rideTime, point, climb) + vec3(0, 4.55f * sinf(pi * climb), 0);
    if (rideTime >= .53f && rideTime - dt < .53f) {
        flags |= Touch;
        slam = .49f;
    }
    // The last deck clamp has to be pulled while standing beside it.
    if (!breach.armed) {
        if (breach.at.y > 2.48f && i.board) {
            breach.cut = min(1.f, breach.cut + dt / .46f);
            if (breach.cut >= 1) {
                breach.armed = true;
                breach.escape = 1.7f;
                bossPhase = 3;
                flags |= Stress | Snap;
                explode(h.pos + axis * vec3(5, 0, 2), 1.2f);
                explode(h.pos + axis * vec3(-5, 0, 2), 1.2f);
            }
        } else
            breach.cut = max(0.f, breach.cut - dt * 1.24f);
    } else {
        breach.escape = max(0.f, breach.escape - dt);
        for (float t : {1.23f, .7f, .28f})
            if (breach.escape <= t && breach.escape + dt > t)
                explode(h.pos + axis * vec3(0, -.8f, -2.f + 2.f * t), 1.55f);
    }
    float limit = aggressive() ? 3.76f : 6.25f;
    bool kick = (i.jump || i.dash) && rideTime > .54f;
    if (!kick && (breach.armed ? breach.escape > 0 : rideTime < limit))
        return;
    h.boarded = false;
    ride = -1;
    roll = rideBuffer = 0;
    charged = true;
    unhook = 1.22f;
    flags |= Leap | Uncouple;
    if (!breach.armed) {
        h.stagger = .72f;
        h.volley = 1.62f;
        h.start = h.pos;
        velocity = vec3(-9.f * sinf(yaw), 9.2f, -16.f * cosf(yaw));
        return;
    }
    // A quick jump off the charge gets an extra burst. Waiting out the
    // fuse triggers the ejector and preserves the ordinary recovery dash.
    if (kick && breach.escape > .34f)
        extra = true;
    const float lift = kick ? 5.8f : 1.55f;
    float eta = 1.3f;
    vec3 aim{};
    for (int j = 0; j < 3; j++) {
        const auto pose = deck.at(time + eta);
        aim = pose.world({deck.finned() ? 1.35f : 0.f, 0,
                          deck.style == 5  ? 3.2f
                          : deck.compact() ? 0.f
                                           : 3.85f}) -
              wind * eta;
        eta = clamp((lift + sqrtf(max(.1f, lift * lift + 46.f * (p.y - aim.y)))) / 23.f, .65f, 2.22f);
    }
    velocity = (aim - p) / eta;
    velocity.y = lift;
    rocketCarry = eta;
    breach.holdJump = i.jump || i.hold;
    dashFX = .23f;
    damage = max(damage, .74f);
    flags |= Boost;
    if (linked && h.encounter >= 0 && inflicted[h.encounter] + allyHits[h.encounter] >= h.plating()) {
        // Accept an ally's finishing shot without double-scoring the hull.
        mergeHits();
    } else
        destroy(h);
}
