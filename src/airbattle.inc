namespace airbattle {
// The outboard panel unrolls into a shallow glide. The last leg runs
// parallel to the low transfer, outside both existing decks. Once lift
// expires the normal Section integrator takes over, including bailout.
inline vec3 glide(float age, float sign) {
    float opening = ease(age / .86f);
    float sweep = ease((age - 1.32f) / 1.75f);
    return {sign * (23.7f - 6.1f * opening - 5.3f * ease((age - 2.49f) / .77f)),
            8.f - 8.86f * opening + .39f * sinf(2.4f * age),
            -11.6f - 2.f * age - 20.6f * sweep};
}
inline void trim(Section &s, vec3 base, float sign) {
    float t = s.age;
    s.pose.p = base + glide(t, sign);
    s.pose.v = wind + (glide(t + .006f, sign) - glide(t - .006f, sign)) / .012f;
    s.pose.roll = sign * (.09f * sinf(3.4f * t) + .43f * sinf(7.3f * t) * (1 - ease(t / .85f)));
    s.pose.pitch = .024f * sinf(3.1f * t) - .21f * (1 - ease(t / .75f));
    s.pose.yaw = sign * .052f * sinf(2.f * t);
    s.pose.rot = mat3(Y(s.pose.yaw) * X(s.pose.pitch) * Z(s.pose.roll));
}
inline void advance(Game &g) {
    if (!enabled(g))
        return;
    float leader = g.linked && !g.racing && g.peerLive ? min(g.peerPos.z, g.p.z) : g.p.z;
    for (int pass = 0; pass < int(g.sorties.size()); ++pass) {
        auto &age = g.sorties[pass];
        if (age >= duration)
            continue;
        if (!age) {
            if ((!pass && !g.started) || leader - g.fleet[station(g, pass)].pose.p.z > 28.f)
                continue;
        }
        float was = age;
        age += timestep;
        if (pass != intercept || age < hit(pass))
            continue;
        const float sign = side(g, pass);
        const vec3 base = anchor(g, pass);
        if (was < hit(pass)) {
            for (auto &s : g.sections) {
                if (s.live())
                    continue;
                s = {};
                s.kind = Section::Wing;
                s.owner = 5;
                s.side = int(-sign);
                s.half = {5.8f, .22f, 3.55f};
                s.stall = wingLife;
                s.spin = {.06f, .08f * sign, .09f * sign};
                trim(s, base, sign);
                s.old = s.pose;
                break;
            }
        } else {
            for (auto &s : g.sections)
                if (ferry(s) && s.landable())
                    trim(s, base, sign);
        }
    }
}
} // namespace airbattle
