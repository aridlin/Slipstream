// Flight 5. The freight train slips under the first high load, banks alongside
// the convoy just long enough for a spring jump, then peels away. Use the same
// swept top, relative velocity and snapshot storage as the loose wing panels.
namespace crossing {
// Release a late rider before the outward turn, while a correction with
// ordinary air control is still possible.
constexpr float transfer = .49f;
Pose path(const Game &g, float time, const Section &s) {
    // Smooth corners let the runner inherit a continuous velocity at launch.
    float u = s.age - (s.stall - transfer);
    float entry = std::min(u + .34f, 0.f), exit = std::max(u - .49f, 0.f);
    auto bend = [](float t) { return t * t / (abs(t) + .21f); };
    auto slope = [](float t) { return 1 - .0441f / ((abs(t) + .21f) * (abs(t) + .21f)); };
    float x = 9.2f + 4.7f * u + 20.f * (bend(exit) - bend(entry));
    float vx = 4.7f + 20.f * (slope(entry) + slope(exit));
    const auto &sling = g.fleet[3];
    // Keep prop tips clear of both the launch wing's nose and the closer
    // tail of a taxi. Stay below the lowest possible sling until clear.
    float lane = g.fleet[4].compact() ? 1.42f : 2.64f;
    float forward = tanhf(7.7f * u / lane);
    float lift = sat((u - .58f) / .99f);
    Pose m;
    m.p = sling.base + wind * time + vec3(s.side * x, -9.45f + 2.9f * ease(lift), 1.85f - lane * (1.f + forward));
    m.v = wind + vec3(s.side * vx, 2.9f * 6.f * lift * (1.f - lift) / .99f, -7.7f * (1 - forward * forward));
    m.yaw = atan2f(-m.v.x, -m.v.z);
    m.pitch = atan2f(m.v.y, -m.v.z);
    m.roll = .18f * s.side * (expf(-11.f * (u + .45f) * (u + .45f)) - expf(-9.f * (u - .62f) * (u - .62f)));
    m.rot = mat3(Y(m.yaw) * X(m.pitch) * Z(m.roll));
    m.throttle = .44f + .46f * (vx - 4.7f) / 20.f + .055f * m.v.y;
    m.turn = -.5f * m.roll;
    return m;
}

void approach(Game &g) {
    if (g.crossingStarted || g.convoy.active || g.run.stage != 5 || g.fleet.size() <= 4 || !g.fleet[3].climb)
        return;
    const auto &sling = g.fleet[3];
    float leader = g.linked && !g.team.sections && g.peerLive ? min(g.peerPos.z, g.p.z) : g.p.z;
    if (leader - sling.pose.p.z > 54.f)
        return;
    g.crossingStarted = true;
    int slot = 0;
    for (auto &s : g.sections) {
        if (s.live())
            continue;
        s = {};
        s.owner = 3;
        s.side = g.fleet[4].base.x > sling.base.x ? 1 : -1;
        s.kind = Section::Courier;
        s.half = {3.30f, 1.26f, 3.90f};
        s.stall = 3.56f + 1.96f * slot + transfer;
        s.pose = s.old = path(g, g.time - timestep, s);
        if (++slot == 3)
            break;
    }
}

void advance(Game &g, Section &s) {
    s.old = s.pose;
    s.age += timestep;
    s.pose = path(g, g.time, s);
    if (s.age > s.stall + 5.6f)
        s.owner = -1;
}
} // namespace crossing
