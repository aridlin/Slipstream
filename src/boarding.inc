// The pilot loses visual contact below the sill. The pull-up stays in
// the moving cabin frame, then the runner can turn and aim independently.
void Game::cabinTick(Enemy &e, Input i) {
    constexpr float dt = timestep;
    e.age += attackStep();
    e.muzzle = max(0.f, e.muzzle - dt);
    e.hit = max(0.f, e.hit - dt);
    if (!e.pilot) {
        crashTick(e);
        if (!e.boarded)
            return;
    } else {
        e.pos += dt * (wind + vec3(-e.side * 1.8f, .52f * sinf(e.age * 2), -8));
        e.bank = std::lerp(e.bank, .045f * sinf(2 * e.age), .035f);
        e.pitch *= .968f;
    }
    const mat3 rot(Y(e.yaw) * X(e.pitch) * Z(e.bank));
    grabPoint = e.pos + rot * vec3(-e.side * 1.57f, .68f, .61f);
    float pull = ease(rideTime / .44f);
    vec3 floorPoint = e.pos + rot * vec3(0, -1.19f, .82f);
    roll = e.bank;
    speed = 8;
    if (rideTime < .44f) {
        yaw = std::lerp(tether.x, e.yaw, pull);
        pitch = std::lerp(tether.y, -.06f, pull);
    }
    clinging = rideTime < .32f;
    if ((i.jump || i.dash) && rideTime > .18f) {
        // Kick out of the side hatch. Preserve the helicopter's forward lead.
        p = rideContact(e.pos + rot * vec3(-2.32f * e.side, -.63f, .3f));
        velocity = vec3(-e.side * 7.5f - 15.f * sinf(yaw), 12.f, -8.f - 15.f * cosf(yaw));
        ride = -1;
        e.boarded = clinging = false;
        e.stagger = e.pilot ? .85f : 0;
        e.detachTime = roll = rideBuffer = 0;
        unhook = .62f;
        charged = true;
        takeoffFX = dashFX = .27f;
        flags |= Leap | Boost;
        return;
    }
    // Keep the gunship and its occupant together when another hull
    // interrupts the pull-up, a low pass or the descent after a pilot hit.
    vec3 goal = glm::mix(mountPoint + wind * rideTime, floorPoint, pull);
    goal.y += .29f * sinf(pull * 3.141593f);
    p = rideContact(goal);
    e.pos += p - goal;
    grabPoint += p - goal;
    if (rideTime < .44f)
        return;
    if (captureReady() && i.board) {
        e.detachTime += dt;
        if (e.detachTime >= .2f) {
            takeControls(e);
            return;
        }
    } else if (i.board && !e.stolen) {
        e.detachTime += dt;
        if (e.detachTime >= .42f) {
            e.stolen = run.rotary = true;
            // The first short belt comes off the mount with the gun.
            collect(grabPoint, 1);
            flags |= Snap;
        }
    } else
        e.detachTime = 0;
    float &triggerTimer = rightOnly() ? altCool : cool;
    if (e.pilot && i.fire && triggerTimer <= 0) {
        const vec3 eye = p + vec3(0, eyeHeight(), 0);
        const vec3 aim = e.pos + rot * vec3(0, .32f, -1.62f) - eye;
        triggerTimer = weapon == 1 ? .148f : .415f;
        flags |= Fire;
        shotFX = .16f;
        tracer = eye + sight() * glm::length(aim);
        if (glm::dot(sight(), glm::normalize(aim)) > .966f) {
            hitFX = e.hit = .115f;
            flags |= Contact;
            e.pilot = max(0, e.pilot - rules.gunDamage(weapon == Riveter ? 1 : 2, e.pilotFraction));
            if (!e.pilot) {
                e.muzzle = e.detachTime = 0;
                e.fall = dt;
                explode(e.pos + rot * vec3(0, 1.35f, 0), .69f);
                return;
            }
        }
    }
    if (e.pilot && (e.pistol -= attackStep()) <= 0) {
        e.pistol = 1.24f;
        e.muzzle = .14f;
        flags |= Volley;
        auto bullet = e;
        bullet.pos = e.pos + rot * vec3(0, .32f, -1.62f);
        hitRunner(bullet);
    }
}

void Game::crashTick(Enemy &e) {
    e.fall += timestep;
    e.pos += (wind + vec3(-1.6f * e.side, -12.f * e.fall, -8.f)) * timestep;
    e.yaw += timestep * e.side * e.fall * .61f;
    e.bank += timestep * e.side * .34f;
    e.pitch -= timestep * .22f;
    if (e.fall < 1.94f)
        return;
    if (e.boarded) {
        e.boarded = clinging = false;
        ride = -1;
        run.hearts = 0;
        dead = true;
        flags |= Impact;
    }
    destroy(e);
}

void Game::rotaryTick(Input i) {
    // At 144 Hz a belt contains exactly 144 impulses. Tapping the trigger
    // neither wastes the unused fraction nor gives a free first round.
    spinning = aboard() ? (onRail() && i.fire) : run.rotary && i.board && !i.fire && ride < 0 && mantle < 0 && !clinging && !summon &&
               rocketFX <= 0 && (run.belt || run.scrap);
    // Keep the cadence through trigger releases. A tap can kick on the
    // first shot, but it cannot reset the barrel or buy a free impulse.
    const bool fired = spinning && rotaryClock++ % 8 == 0;
    if (fired && onRail()) ++team.shots;
    rotorHeat = clamp(rotorHeat + (spinning ? 10.f : -4.f) * timestep, 0.f, 1.f);
    if (!spinning && (i.fire || i.altFire || ride >= 0 || mantle >= 0 || summon || rocketFX))
        rotorHeat = 0;
    if (fired)
        rotorHeat = max(rotorHeat, .38f);
    spin = fmodf(spin + rotorHeat * 31.f * timestep, 6.283185f);
    if (!spinning)
        return;
    if (!aboard() && !run.belt) {
        --run.scrap;
        run.belt = 144;
    }
    if (!aboard()) --run.belt;
    const auto dir = sight();
    // On deck each shot breaks static friction, then the boots catch.
    // The gentler sustained force lets the player steer between shots.
    const bool planted = floor >= 0 && !sliding() && !dashLeft;
    const float push = planted ? 9.f * timestep + (fired ? 3.5f : 0.f)
                               : 20.f * timestep + (fired ? 1.95f : 0.f);
    if (!aboard()) velocity -= vec3(dir.x, 0, dir.z) * push;
    const float pace = glm::length(vec2(velocity.x, velocity.z));
    if (pace > 48.f) {
        velocity.x *= 48.f / pace;
        velocity.z *= 48.f / pace;
    }
    speed = min(48.f, pace);
    if (!aboard() && floor < 0) {
        // Arrest a fast fall more firmly, then settle just below hover.
        // Over eight ticks the short kick and seven returns sum to zero.
        const float brake = clamp((-velocity.y - 1.1f) * 2.65f, 0.f, 20.f);
        const float thrust = dir.y < 0 ? 22.1f + brake : 32.f;
        velocity.y -= dir.y * (thrust * timestep + (fired ? .315f : -.045f));
    }
    if (!fired)
        return;
    started = true;
    const vec3 eye = p + vec3(0, eyeHeight(), 0);
    float range = 87;
    Enemy *target = nullptr;
    for (auto &e : foes) {
        if (!e.hp || e.mounted() || !e.pilot)
            continue;
        const vec3 delta = e.pos - eye;
        float d = glm::dot(delta, dir);
        if (d > 0 && d < range &&
            glm::length(delta - d * dir) < (e.kind == Gunship ? 2.85f : .82f) + d * .037f) {
            target = &e;
            range = d;
        }
    }
    flags |= Volley;
    shotFX = .071f;
    echoRange = 87.f;
    tracer = eye + dir * range;
    if (target && (target->kind != Cathedral || !bossShielded())) {
        hitFX = target->hit = .082f;
        // A three-round group does the damage of one standard rivet.
        if (rotaryClock % 3 == 1) {
            flags |= Contact;
            harm(*target, rules.gunDamage(1, target->hullFraction));
            if (target->hp <= 0)
                destroy(*target);
        }
    }
}
