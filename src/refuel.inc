// Flight 15. The outboard side of the low fork is clear of the rotor and
// the panel route. The drogue moves with a fixed-step clock, even on rewind.
float Game::tankerSide() const {
    return fleet[6].base.x > fleet[5].base.x ? 1.f : -1.f;
}

vec3 Game::tankerOrigin() const {
    float wave = time * .71f + fleet[4].phase;
    return wind * time + vec3(fleet[6].base.x + tankerSide() * 18.f + .62f * sinf(wave),
                              fleet[4].base.y + 21.3f + .81f * cosf(wave), fleet[7].base.z - 5.2f);
}

vec3 Game::hose(float u) const {
    const float s = tankerSide(), t = 1.56f * time + fleet[4].phase;
    const auto &wing = fleet[4];
    // The pilot trims the floating basket to follow the banking launch wing.
    vec3 trim = wing.pose.world({6.85f * s, -.49f, .8f}) - wing.base - wind * time - vec3(6.85f * s, 0, .8f);
    vec3 basket = wing.base + wind * time + trim * .72f +
                  vec3(s * (9.1f + .65f * sinf(t)), 3.85f + .4f * cosf(t), -12.65f + .65f * sinf(.72f * t));
    const vec3 reel = tankerOrigin() + vec3(-12.15f * s, -2.72f, 4.86f);
    vec3 at = glm::mix(basket, reel, u);
    const float sag = 4.f * u * (1.f - u);
    at += vec3(.54f * sinf(t - u * 5), -2.32f + .3f * cosf(t + u * 4.f), 0) * sag;
    return at;
}

bool Game::refuelTick(const Input &i) {
    if (!hasTanker())
        return false;
    if (!i.hold)
        reel.releaseJump = false;
    if (reel.latched && (team.pull > 0 || harpoonTarget >= 0 || mantle >= 0 || floor >= 0)) {
        reel.latched = false;
        reel.rest = .82f;
        reel.releasedAt = reel.u;
    }
    if (reel.rest > 0) {
        reel.rest = max(0.f, reel.rest - timestep);
        reel.u = reel.releasedAt * ease(reel.rest / .82f);
        return false;
    }
    constexpr vec3 overhead(0, 1.91f, 0);
    if (!reel.latched) {
        // Only a committed air burst catches. The regular leap, a reaching
        // hand, gliding below and the lower taxi all keep their usual paths.
        if (floor >= 0 || mantle >= 0 || team.pull > 0 || harpoonTarget >= 0 || dashLeft <= 0 ||
            velocity.z > -7.f || last != 4)
            return false;
        vec3 delta = p + wind * timestep + overhead - hose(0);
        const float reach = clamp(rules.reach(2.68f), 2.15f, 3.15f);
        if (glm::length(delta) > reach)
            return false;
        reel = {};
        reel.latched = true;
        reel.offset = delta;
        flags |= Catch | Couple;
        gliding = diving = false;
        buffer = hang = dashLeft = 0;
        carry = {};
    }
    reel.age += timestep;
    // The clutch takes up slack first and accelerates as the hose shortens.
    // The world position, rendered basket and reel sound share one parameter.
    const float duration = .62f;
    float q = sat(reel.age / duration);
    float span = hose(0).z - hose(1).z;
    float end = clamp((hose(0).z - fleet[6].pose.p.z + 4.f) / span, .28f, .62f);
    reel.u = end * q * (.76f + .24f * q);
    vec3 next = hose(reel.u) - overhead + reel.offset * (1.f - ease(reel.age / .146f));
    velocity = (next - p) / timestep - wind;
    p = next;
    speed = glm::length(vec2(velocity.x, velocity.z));
    fallGrace = 0;
    bool bail = (i.jump || i.dive) && reel.age > .086f;
    if (q >= 1.f || bail) {
        reel.latched = false;
        reel.rest = .82f;
        reel.releasedAt = reel.u;
        reel.releaseJump = !bail && i.hold;
        if (!bail) {
            // Aim the spring at the next deck in the convoy's moving frame.
            // From here on normal gravity, turning, glide and dive take over.
            float seconds = .83f;
            vec3 goal{};
            for (int pass = 0; pass < 3; ++pass) {
                goal = fleet[7].at(time + seconds).p - wind * seconds;
                seconds = clamp(sqrtf(max(.16f, (p.y - goal.y) / 11.5f)), .55f, 1.14f);
            }
            // Compensate for the predictable crosswind at release. The
            // pilot can still spend a jump to leave at any earlier point.
            float drift = 0;
            if (weather == Weather::Storm)
                for (int k = 0; k < 8; ++k) {
                    const float t = (k + .5f) * seconds / 8;
                    drift += (seconds - t) * gustAt(weatherClock() + t) * seconds / 8;
                }
            velocity = (goal - p - vec3(drift, 0, 0)) / seconds;
            velocity.y = 0;
            rocketCarry = seconds;
        } else {
            velocity.y = i.dive ? -6.2f : 8.6f;
        }
        speed = glm::length(vec2(velocity.x, velocity.z));
        charged = true;
        if (bail)
            rocketCarry = .48f;
        dashFX = .18f;
        flags |= Boost | Uncouple;
    }
    return true;
}
