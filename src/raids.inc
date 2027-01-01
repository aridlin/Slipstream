// All three airframes enter from beyond the convoy. They commit before
// impact and fly off the far side instead of tracking a dodge indefinitely.
void Game::specialistTick(Enemy &e) {
    constexpr float dt = timestep;
    const float step = attackStep();
    const float t = e.age, s = e.side;
    vec3 centre = p + vec3(0, .97f - .52f * slidePose, 0);
    e.pos += wind * dt;
    e.shot += wind * dt;
    e.muzzle = max(0.f, e.muzzle - dt);
    vec3 prev = e.pos;
    const float lock = e.kind == Harrier ? 1.62f : 1.4f;
    if (t < lock) {
        e.aim = p + vec3(0, e.kind == Scythe ? (e.secondPass ? .62f : 1.38f) : 1.05f, 0);
        // Keep the body on screen as it drops into the attack lane.
        vec3 slot = e.aim + (e.kind == Harrier  ? vec3(s * 7, 8, -27)
                             : e.kind == Scythe ? vec3(s * 3, .1f, -18)
                                                : vec3(s * 12, 4, -12));
        e.pos = glm::mix(e.start, slot, ease(t / lock));
        e.bank = s * .62f * sinf(t * 3.141593f / lock);
        e.pitch = -.2f * (1.f - t / lock);
        e.yaw = atan2f(e.pos.x - e.aim.x, e.pos.z - e.aim.z);
        e.duration = lock + (e.kind == Harrier ? .92f : 1.08f);
        return;
    }
    const float u = t - lock;
    if (e.kind == Harrier && !e.locked && (u < .92f || !advancedAttacks())) {
        if (echoTarget())
            e.aim = echo.p + vec3(0,1.05f,0);
        else if (aggressive())
            e.aim += lead(.92f);
        if (advancedAttacks()) {
            // Reserve the flank at lock. The dashed trace is a promise:
            // no correction for a later dodge, even against an echo.
            e.pattern = Enemy::Bracket;
            // Cut down from the fuselage towards the lower wing. Carry
            // forward only the lead known at the first flash.
            const bool hull = floor >= 0 && floor < int(fleet.size()) &&
                              abs(fleet[floor].pose.local(p).x) < 1.55f;
            e.shot = e.aim + vec3(4.7f * s, hull ? -1.12f : 0.f, 0);
            if (!echoTarget())
                e.shot += lead(.94f);
        }
    }
    e.locked = true;
    if (e.kind == Harrier) {
        // A brief flash fixes the sightline. Stay on that line and the
        // cannon can still hit even if you've run toward the attacker.
        if (e.pattern == Enemy::Bracket && u >= 1.12f) {
            e.pattern = Enemy::FollowUp;
            e.aim = e.shot;
            e.duration = lock + 1.86f;
        }
        const float fireAt = e.pattern == Enemy::FollowUp ? 1.86f : .92f;
        if (u < fireAt && u + step >= fireAt) {
            vec3 dir = glm::normalize(e.aim - e.pos);
            float along = glm::dot(dir, centre - e.pos);
            if (along > 0 && along < 52) {
                const vec3 pass = e.pos + dir * along;
                if (glm::distance(centre, pass) < 1.17f) {
                    if (e.pattern == Enemy::Ordinary || clearSegment(*this, e.pos, centre)) {
                        hitRunner(e);
                        // A direct hit spends the attack, including armour
                        // blocks. Never double-tap a player in recovery.
                        if (e.pattern == Enemy::Bracket)
                            e.pattern = Enemy::Ordinary;
                    }
                } else
                    bulletPast(pass, centre);
            }
            e.muzzle = .15f;
            flags |= Volley;
        }
        const float turn = e.pattern == Enemy::Ordinary ? 1.08f : 2.02f;
        if (u > turn) {
            e.locked = false;
            e.pos += vec3(-s * 31, 14, 24) * step;
            e.bank = s * .72f;
            if (u > (e.pattern == Enemy::Ordinary ? 2.65f : 3.59f))
                e.hp = 0;
        }
    } else if (e.kind == Winch) {
        // The tether loads sideways, never teleports the player or
        // pulls a hand off a rail. Burst, shoot or let it tow a long jump.
        if (u < 1.46f && e.pistol == 0 && ride < 0 && dashLeft <= 0 && glm::distance(p, e.pos) < 33.f) {
            e.shot = centre;
            e.volley = 1;
            e.pos += step * vec3(s * 3, 1, -7);
            if (mantle < 0) {
                velocity.x += s * step * (floor < 0 ? 14.f : 28.f);
                if (floor < 0)
                    velocity.y += step * 7.f;
            }
        } else {
            if (!e.pistol) {
                e.pistol = t;
                flags |= Snap;
            }
            e.locked = false;
            e.volley = 0;
            e.pos += step * vec3(s * 24, 9, -14);
            e.bank = -s * .63f;
            if (t - e.pistol > 1.75f)
                e.hp = 0;
        }
    } else {
        // Raster across the captured deck height. Swept test against
        // Sova's stance, including crouch clearance and jump height.
        // Low second pass on an opposite side. Show its approach all
        // the way through the turn and leave a jump window at the lock.
        if (aggressive() && u > 1.22f && !e.secondPass) {
            e.secondPass = true;
            e.locked = false;
            e.pistol = 0;
            e.side = -s;
            e.start = e.pos;
            e.age = 0;
            e.duration = 2.48f;
            return;
        }
        e.pos += step * vec3(-s * 3.5f, 0, 20);
        e.yaw = 3.141593f - s * .173f;
        e.bank = 0;
        if (!e.pistol && abs(p.z - e.pos.z) < 1.25f && abs(p.x - e.pos.x) < 5.35f && e.pos.y > p.y + .04f &&
            e.pos.y < p.y + eyeHeight() + .22f) {
            hitRunner(e);
            e.pistol = 1;
        }
        if (u > 1.22f) {
            e.locked = false;
            e.pos.y += (u - 1.22f) * step * 13;
            e.bank = s * .53f;
        }
        if (u > 2.75f)
            e.hp = 0;
    }
    if (!e.locked && glm::length(e.pos - prev) > .001f) {
        e.yaw = atan2f(prev.x - e.pos.x, prev.z - e.pos.z);
        e.pitch = .28f;
    }
}
