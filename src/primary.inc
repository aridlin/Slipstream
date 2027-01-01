// Each hand has its own cooldown. Both shotgun barrels fire in one blast.
// Rewinds keep the same targets, traces and spent shots.
bool Game::primaryHit(Enemy &e, int amount, bool gun) {
    if (e.hp <= 0 || (e.kind == Cathedral && bossShielded()))
        return false;
    flags |= Contact;
    hitFX = .12f;
    e.hit = .11f;
    amount += int(run.kit == Run::SplitTip);
    harm(e, gun ? rules.gunDamage(amount, e.hullFraction) : amount);
    if (e.hp > 0)
        return false;
    destroy(e);
    return true;
}

void Game::primaryFire(int model, bool secondary, bool right) {
    constexpr float range[] = {0, 102, 25, 102, 46, 54, 46};
    if (model < Riveter || model > Flak)
        return;
    echoRange = max(echoRange, range[model]);
    flags |= Fire;
    started = true;
    (secondary ? altShotFX : shotFX) = .16f;
    (right ? altCool : cool) = primaryDuration(model);
    // Charge per trigger, not per victim. The last fraction of Yb buys
    // the whole shot, even if a flak cloud lands after slow time ends.
    const int bonus = rigActive(Deadeye) && slowed && yb > 0 ? 2 : 0;
    if (bonus)
        yb = max(0.f, yb - .125f);
    auto strike = [&](Enemy &e, int amount) { return primaryHit(e, amount + bonus); };
    const vec3 dir = sight(), eye = p + vec3(0, eyeHeight(), 0);
    float nearest = range[model];
    float bestOffset = flakRadius;
    int first = -1;
    auto &trace = secondary ? altTracer : tracer;
    trace = eye + dir * nearest;
    if (model == Harpoon && aimingAlly(46) && teamSend(Team::Hook)) {
        trace = harpoonPoint = peerPos + vec3(0, 1, 0);
        flags |= Catch;
        return;
    }
    auto targetable = [&](int k) {
        const auto &e = foes[k];
        return e.hp > 0 && !e.mounted() && ride != k;
    };
    for (int k = 0; k < int(foes.size()); ++k) {
        if (!targetable(k))
            continue;
        auto &e = foes[k];
        const vec3 delta = e.pos - eye;
        const float depth = glm::dot(delta, dir);
        if (depth <= 0 || depth > range[model])
            continue;
        const float body = e.kind == Cathedral ? 4.5f
                          : e.kind == Gunship   ? 2.95f
                          : e.kind == Hornet    ? .82f
                          : e.kind == Dart      ? .76f
                                                : 1.42f;
        const float spread = model == Shotgun ? .245f : model == RailLance ? .049f : .056f;
        const float radius = model == Flak ? flakRadius : body + depth * spread;
        const float offset = glm::length(delta - dir * depth);
        if (offset > radius)
            continue;
        if (model == Harpoon && !clearReach(*this, e.pos))
            continue;
        // Set the fuse at the closest point to the reticle. An aircraft
        // clipping the outer blast radius should not steal a direct hit.
        if (model == Flak && offset > bestOffset)
            continue;
        if (depth <= nearest || (model == Flak && offset < bestOffset)) {
            bestOffset = offset;
            first = k;
            nearest = depth;
            trace = e.pos;
        }
        // A cone and a piercing line can both score multiple hits.
        if (model == Shotgun)
            strike(e, depth < 7.5f ? 8 : depth < 14.f ? 5 : 3);
        if (model == RailLance)
            strike(e, offset <= body * .65f ? 8 : 6);
    }

    // A precise shot into an exposed engine mounting can free a wing.
    // The usual enemy cone always wins. No spread, ricochets or splash.
    if (first < 0 && (model == Riveter || model == RailLance)) {
        int target = -1, side = 0;
        nearest = min(nearest, 55.f);
        for (int id = 1; id + 1 < int(fleet.size()); ++id) {
            if (!canRelease(id) || id == floor || id == mantle)
                continue;
            const auto &d = fleet[id];
            for (int s : {-1, 1}) {
                for (auto at : {d.bolt(s), d.hub(s)}) {
                    vec3 delta = at - eye;
                    float depth = glm::dot(delta, dir);
                    if (depth < 3 || depth > nearest || glm::length(delta - dir * depth) > .84f)
                        continue;
                    // Trace to the visible mounting. An intervening tail,
                    // slung load or the target wing itself can mask it.
                    if (!clearReach(*this, at))
                        continue;
                    target = id;
                    side = s;
                    nearest = depth;
                    trace = at;
                }
            }
        }
        if (target >= 0) {
            auto &d = fleet[target];
            flags |= Contact;
            hitFX = .12f;
            explode(trace, .32f);
            if (model == RailLance || (d.mounting == side && d.boltTime > 0)) {
                d.tear = side;
                d.stress = .001f;
                d.stressRate = 1.f / Craft::failureTime;
            }
            d.mounting = side;
            d.boltTime = 2.4f;
        }
    }

    auto impulse = [&](vec3 kick) {
        // A gripping hand or saddle braces the shot. Firing into the deck
        // launches the runner without taking a dash or the normal jump.
        if (mantle >= 0 || ride >= 0)
            return;
        if (floor >= 0 && kick.y > 2.6f) {
            floor = -1;
            hang = buffer = slideTime = 0;
            takeoffFX = .24f;
            grace = max(grace, .12f);
            flags |= Leap;
        }
        if (floor >= 0)
            kick.y = 0;
        else {
            rocketCarry = max(rocketCarry, .40f);
            gliding = diving = false;
        }
        velocity += kick;
        speed = glm::length(vec2(velocity.x, velocity.z));
    };

    if (model == Shotgun) {
        shotgunFX = .32f;
        // Aiming behind the runner adds to a slide. A vertical shot can
        // extend a jump but its impulse is below gravity over one cooldown.
        impulse(-dir * vec3(15.5f, 9.35f, 15.5f));
    } else if (model == Flak) {
        // A near miss leaves a short-lived interception cloud in convoy
        // space. Each hull can be struck by this cloud only once.
        flakPoint = trace = eye + dir * (first >= 0 ? nearest : 22.f);
        flakFX = flakLifetime;
        flakHits = 0;
        flakBonus = bonus;
    } else if (first >= 0 && model == Riveter) {
        strike(foes[first], 1);
    } else if (first >= 0 && model == Harpoon) {
        auto &e = foes[first];
        harpoonFX = harpoonTime;
        harpoonPoint = trace;
        harpoonRight = right;
        winchHeld = false;
        const int before = nextPart;
        const bool killed = strike(e, 4);
        if (killed && nextPart != before) {
            // Reel this particular core home. Remove it immediately so
            // grabbing the same wreck cannot produce a second reward.
            auto &part = parts[before % parts.size()];
            collect(part.pos, part.kind == Gunship ? 3 : part.kind == Hornet ? 1 : 2);
            part.age = 3.f;
        }
        harpoonTarget = killed ? -1 : first;
        if (killed || mantle >= 0 || ride >= 0 || e.kind == Cathedral || e.stolen)
            releaseHarpoon();
        else
            e.arrival = 0; // A hooked aircraft leaves its scripted approach.
    } else if (first >= 0 && model == ArcCaster) {
        // Find the next nearest chassis from the last point of contact,
        // not from the player. A dead target still conducts this one shot.
        arcFX = .16f;
        arcCount = 0;
        unsigned visited = 0;
        while (first >= 0 && arcCount < int(arcs.size())) {
            visited |= 1u << first;
            auto &e = foes[first];
            arcs[arcCount++] = e.pos;
            if (e.kind == Cathedral && bossShielded())
                break;
            if (!strike(e, arcCount == 1 ? 3 : 2) && e.kind != Cathedral) {
                e.stagger = max(e.stagger, .58f);
                e.volley = e.muzzle = 0;
            }
            first = -1;
            nearest = 12.f;
            for (int k = 0; k < int(foes.size()); ++k) {
                if ((visited & (1u << k)) || !targetable(k))
                    continue;
                float distance = glm::distance(foes[k].pos, arcs[arcCount - 1]);
                if (distance < nearest) {
                    first = k;
                    nearest = distance;
                }
            }
        }
    }
}

void Game::flakTick() {
    for (int k = 0; k < int(foes.size()); ++k) {
        auto &e = foes[k];
        if ((flakHits & (1u << k)) || !e.hp || e.mounted() || k == ride)
            continue;
        const float distance = glm::distance(e.pos, flakPoint);
        if (distance > flakRadius)
            continue;
        flakHits |= 1u << k;
        primaryHit(e, flakBonus + (e.kind == Dart ? 5 : distance <= flakCore ? 4 : 2));
        if (e.hp > 0 && e.kind != Cathedral)
            e.stagger = max(e.stagger, .16f);
    }
}

// Pull in convoy space. A tether replaces the enemy's approach for this tick.
// The runner keeps normal gravity, steering and deck contact throughout.
bool Game::reelHarpoon(Enemy &e) {
    const vec3 drift = wind * timestep;
    const vec3 from = e.pos + drift;
    vec3 hand = p + vec3(0, e.mountable() && floor < 0 ? .15f : 1.41f, 0);
    if (e.kind == Gunship)
        hand -= mat3(Y(e.yaw)) * vec3(-1.7f * e.side, -.24f, .48f);
    const vec3 delta = hand - from;
    const float distance = glm::length(delta);
    const float gap = e.mountable() && rideBuffer > 0 && floor < 0 ? .25f : 2.25f;
    const float step = min(48.f * timestep, max(0.f, distance - gap));
    const vec3 next = from + delta * (step / max(.01f, distance));
    if (!clearReach(*this, from)) {
        releaseHarpoon();
        return false;
    }
    for (const auto &deck : fleet)
        if (deck.wreck < 0 && hullContact(deck, deck.old, e.pos, next, .1f) < 1.f) {
            releaseHarpoon();
            return false;
        }
    e.pos = harpoonPoint = next;
    e.aim += drift;
    e.shot += drift;
    e.hit = max(0.f, e.hit - timestep);
    e.stagger = max(0.f, e.stagger - timestep);
    // Scripted approaches interpolate from start. Resume at the pulled
    // position on release instead of snapping back to the old flight path.
    e.start = next;
    if (e.kind == Hornet || e.kind == Kite || e.kind == Splitter) {
        e.duration = max(.35f, e.remaining());
        e.age = 0;
    } else if ((e.kind == Harrier && e.age < 1.62f) ||
               ((e.kind == Winch || e.kind == Scythe) && e.age < 1.4f) ||
               e.kind == Relay || e.kind == Mortar) {
        e.age = 0;
    }
    if (e.mountable() && rideBuffer > 0) {
        rideBuffer = max(rideBuffer, .06f);
        if (inReach(e)) {
            const int slot = harpoonTarget;
            releaseHarpoon();
            rideOn(slot);
            rideBuffer = 0;
            return true;
        }
    }
    if (distance <= gap + step + .001f) {
        e.stagger = max(e.stagger, .18f);
        releaseHarpoon();
    }
    return true;
}
