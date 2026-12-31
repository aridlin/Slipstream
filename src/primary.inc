// Primary guns share the reticle and cooldown. Their effects are simulation
// state so rewinds keep the same targets, traces and spent shots.
bool Game::primaryHit(Enemy &e, int amount) {
    if (e.hp <= 0 || (e.kind == Cathedral && bossShielded()))
        return false;
    flags |= Contact;
    hitFX = .12f;
    e.hit = .11f;
    e.hp -= amount + int(run.kit == Run::SplitTip);
    if (e.hp > 0)
        return false;
    destroy(e);
    return true;
}

void Game::primaryFire(int model, bool secondary, bool right) {
    constexpr float cooldown[] = {0, .128f, .62f, .65f, .84f, .86f, .51f};
    constexpr float range[] = {0, 102, 25, 102, 46, 54, 32};
    if (model < Riveter || model > Flak)
        return;
    flags |= Fire;
    started = true;
    (secondary ? altShotFX : shotFX) = .16f;
    (right ? altCool : cool) = cooldown[model] / (run.has(Overclock) ? 1.4f : 1);
    const vec3 dir = sight(), eye = p + vec3(0, eyeHeight(), 0);
    float nearest = range[model];
    int first = -1;
    auto &trace = secondary ? altTracer : tracer;
    trace = eye + dir * nearest;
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
        if (glm::length(delta - dir * depth) > radius)
            continue;
        if (depth <= nearest) {
            first = k;
            nearest = depth;
            trace = e.pos;
        }
        // A cone and a piercing line can both score multiple hits.
        if (model == Shotgun)
            primaryHit(e, depth < 14.f ? 5 : 3);
        if (model == RailLance)
            primaryHit(e, 6);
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
        flakFX = .26f;
        flakHits = 0;
    } else if (first >= 0 && model == Riveter) {
        primaryHit(foes[first], 1);
    } else if (first >= 0 && model == Harpoon) {
        auto &e = foes[first];
        harpoonFX = .27f;
        harpoonPoint = trace;
        const int before = nextPart;
        const bool killed = primaryHit(e, 4);
        if (killed && nextPart != before) {
            // Reel this particular core home. Remove it immediately so
            // grabbing the same wreck cannot produce a second reward.
            auto &part = parts[before % parts.size()];
            collect(part.pos, part.kind == Gunship ? 3 : part.kind == Hornet ? 1 : 2);
            part.age = 3.f;
        } else if (!killed) {
            // Latching a heavy target swings you toward it. A low target
            // never pulls the runner below a usable landing surface.
            vec3 pull = glm::normalize(trace - eye) * 15.f;
            pull.y = max(4.5f, pull.y);
            impulse(pull);
        }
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
            if (!primaryHit(e, arcCount == 1 ? 3 : 2) && e.kind != Cathedral) {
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
        if ((flakHits & (1u << k)) || !e.hp || e.mounted() || k == ride ||
            glm::distance(e.pos, flakPoint) > flakRadius)
            continue;
        flakHits |= 1u << k;
        primaryHit(e, e.kind == Dart ? 5 : e.kind == Hornet ? 2 : 1);
    }
}
