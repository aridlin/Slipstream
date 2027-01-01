// The same convoy-relative field is evaluated at 144 Hz on every client.
// Sample past aircraft positions so a banked jet leaves a curved wake.
Weather Game::forecast(int leg) {
    using enum Weather;
    constexpr Weather legs[] = {Clear, Clear,  Valley, Storm, Night,   Clear,  Valley, Night,
                                Storm, Front,  Clear,  Night, Valley,  Front,  Storm,  Night,
                                Storm, Valley, Night,  Blackout, Sunrise, Valley, Front, Storm,
                                Night, Valley, Storm,  Front, Sunrise, Night};
    static_assert(std::size(legs) == stages);
    return legs[clamp(leg, 1, stages) - 1];
}
// Flight 27. The rear edge of the storm moves with the convoy. X is
// the runner's signed distance through the band in units of its width,
// Y the change per metre forward. A rewind needs no new timer or latch.
vec2 Game::stormBand() const {
    if (weather != Weather::Storm || run.stage != 27 || convoy.active || linked || racing ||
        rules.peaceful || run.fixedLoadout || dist <= 0)
        return vec2(0);
    const float width = .38f * dist;
    return {(progressZ() - .42f * dist) / width, 1.f / width};
}
float Game::stormStrength() const {
    return weather == Weather::Storm ? 1.f - ease(stormBand().x) : 0.f;
}
float Game::gustAt(float seconds) const {
    if (weather != Weather::Storm)
        return 0;
    float phase = seconds * 1.57f + float(seed % 19);
    return (7.f * sinf(phase) + 3.8f * sinf(2.35f * phase)) * stormStrength();
}
float Game::lightning() const {
    // One slow, low-contrast bloom. The navigation lamps remain independent
    // of this light, including in the smooth sky's no-flash rendering.
    if (weather == Weather::Blackout) {
        const float t = relayAge();
        return ease(t / .34f) * (1.f - ease((t - .34f) / 1.18f));
    }
    if (weather != Weather::Storm)
        return 0;
    const float age = fmodf(stormClock(), stormPeriod);
    return ease(age / .065f) * (1 - ease((age - .065f) / .58f)) * stormStrength();
}
void Game::airflow() {
    constexpr float dt = timestep;
    velocity.x += gust() * dt;
    if (diving)
        return;
    auto flowFX = [&](Current field) {
        current = field;
        currentFX = .32f;
    };
    auto accelerate = [&](float force, float limit) {
        float speed = glm::length(vec2(velocity.x, velocity.z));
        if (speed >= limit)
            return;
        vec3 along = speed > 1 ? vec3(velocity.x, 0, velocity.z) / speed : vec3(0, 0, -1);
        velocity += along * min(limit - speed, dt * force);
        rocketCarry = max(rocketCarry, .17f);
    };
    const vec3 chest = p + vec3(0, .84f, 0);
    float lift = 0;
    bool plume = false;
    for (const auto &d : fleet) {
        if (d.wreck >= 0)
            continue;
        vec3 q = d.pose.local(chest);
        if (d.heli()) {
            float radius = glm::length(vec2(q.x, q.z));
            // Upwash around the outer rim of the rotor disk. The cargo
            // and its ladder are in the calm centre. Dive to bypass it.
            if (!washLock && radius > 4.65f && radius < 8.6f && q.y > -4 && q.y < 9 && q.z < 4.5f &&
                abs(q.x) > 4.4f && velocity.y < 1.f) {
                velocity.y = 11.6f;
                washLock = 1.18f;
                flags |= Boost;
                flowFX(Wash);
                return;
            }
            continue;
        }
        if (d.compact() || d.style == 5 || q.z < 3 || q.z > 60)
            continue;
        if (d.sheared * q.x > 0)
            continue;
        // Aiming just above a nacelle skims the plume. Cutting through
        // its core for too long scorches a shield or suit panel.
        if (q.z > 5 && q.z < 20 && abs(abs(q.x) - 5.28f) < 1.68f && abs(q.y + 2.64f) < 2.24f)
            plume = true;
        if (!gliding)
            continue;
        float start = d.style == 3 ? 9.18f : 3.2f;
        float age = (q.z - start) / cruise;
        if (age < 0 || age > .672f)
            continue;
        vec3 tip = d.at(time - age).world({q.x < 0 ? -13.97f : 13.97f, -.79f - age * .4f, start});
        lift = max(lift, ease(1 - glm::distance(chest, tip) / 5.3f));
    }
    // A low pass also puts the outer ring of a gunship rotor within reach.
    if (!washLock && velocity.y < 1.f)
        for (const auto &e : foes) {
            if (e.kind != Gunship || !e.hp || !e.pilot || e.arrival > 0)
                continue;
            vec3 delta = chest - e.pos;
            float radius = glm::length(vec2(delta.x, delta.z));
            if (radius > 4.65f && radius < 8.6f && delta.y > -6 && delta.y < 3) {
                velocity.y = 11.6f;
                washLock = 1.18f;
                flags |= Boost;
                flowFX(Wash);
                return;
            }
        }
    // A missile interceptor leaves a shorter, oblique pair of vortices.
    if (gliding)
        for (const auto &e : foes) {
            if (e.flyTime <= 0 || glm::distance(chest, e.fighter) > 100)
                continue;
            for (int j = 0; j < 17; ++j) {
                mat4 m = interceptor(e, j * .034f);
                for (float x : {-6.9f, 6.9f}) {
                    vec3 tip(m * glm::vec4(x, .05f, 4.2f, 1));
                    lift = max(lift, ease(1 - glm::distance(chest, tip) / 6.2f));
                }
            }
        }
    // Count actual contact, never the trailing HUD effect. Only moving to
    // a new row can rearm the coil. Spend a stored burst to free its slot.
    const bool coil = rigActive(SlipCoil);
    if (coil && (plume || lift > .025f) && !extra && coilDeck != last) {
        if (++coilTicks >= 29) { // 0.2 s at 144 Hz
            coilDeck = last;
            extra = true;
            ++reserves;
            flags |= Boost;
        }
    }
    if (plume) {
        accelerate(66, 43);
        velocity.y += dt * 13;
        // Passive cooling removes .38/s each tick. Net rates are 2/s and 4/s.
        heat = sat(heat + (coil ? 4.38f : 2.38f) * dt);
        flowFX(Exhaust);
    } else if (lift > .025f) {
        accelerate(26 * lift, 31);
        velocity.y = min(0.f, velocity.y + dt * 19 * lift);
        flowFX(Wake);
    }
}
vec2 Game::corridor(float z) const {
    // Height and centre interpolate between stations including split rows.
    vec3 lastPoint = fleet.front().pose.p;
    for (const auto &d : fleet) {
        auto q = d.pose.p;
        if (q.z <= z) {
            float u = sat((lastPoint.z - z) / max(.01f, lastPoint.z - q.z));
            return glm::mix(vec2(lastPoint), vec2(q), u);
        }
        lastPoint = q;
    }
    return vec2(lastPoint);
}
float Game::terrain(float x, float z) const {
    auto c = corridor(z);
    float side = abs(x - c.x);
    float slope = ease((side - 24.f) / 36.f);
    z -= originZ();
    float shelf = 1.1f * sinf(.113f * z + x * .046f) + .75f * cosf(.19f * x + .18f * z);
    return c.y - 9.6f + shelf + slope * (36 + 9 * sinf(.042f * z + x * .16f) + 6 * sinf(.175f * z));
}
void Game::hazards() {
    if (heat >= 1) {
        Enemy source;
        source.kind = Harrier;
        source.pos = p + vec3(0, -2, -4);
        hitRunner(source);
        heat = .28f;
    }
    if (weather == Weather::Valley && floor < 0 && mantle < 0 && ride < 0 && p.y < terrain(p.x, p.z)) {
        dead = true;
        flags |= Impact;
    }
    if (weather != Weather::Front || !rules.enemiesPct || convoy.plan[EndlessPlan::Waves] == 3)
        return;
    // The gun fires from a fixed point on the ground, at the lead
    // computed when the shell left the barrel. Sidestep or change pace.
    if (shellLeft > 0) {
        shellLeft = max(0.f, shellLeft - timestep);
        if (!shellLeft) {
            explode(impact, 1.85f);
            if (glm::distance(p + vec3(0, .84f, 0), impact) < 4.65f) {
                Enemy aa;
                aa.kind = Mortar;
                aa.pos = battery;
                hitRunner(aa);
            }
        }
    } else if ((flakClock -= attackStep()) <= 0) {
        flakClock = 3.55f + .42f * sinf(weatherClock());
        shellLeft = 1.48f;
        float side = sinf(weatherClock() * 1.7f) > 0 ? 1.f : -1.f;
        battery = {p.x + 43 * side, battlefield() + 5.f, p.z - 154};
        impact = p + vec3(0, .84f, 0) + (wind + vec3(velocity.x, 0, velocity.z)) * shellLeft;
        flags |= Volley;
    }
}
