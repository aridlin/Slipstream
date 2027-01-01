// Relay Zero. A bank of failed running lights, emergency studs, a
// sequentially charging rail and the two long-distance discharge towers.
// All marks move with their parent surfaces and survive Smooth or MONO.
const bool live = g.relayReady();
const float age = g.relayAge();
for (int id = 0; id < int(g.fleet.size()); ++id) {
    const auto &d = g.fleet[id];
    if (d.wreck >= 0 || abs(d.pose.p.z - eye.z) > 168)
        continue;
    const auto &m = d.pose;
    const bool low = id > 0 && g.fleet[id-1].base.z == d.base.z;
    const bool upper = id + 1 < int(g.fleet.size()) && g.fleet[id+1].base.z == d.base.z;
    const bool rail = g.relayWing(id);
    const bool receiver = id >= 3 && g.relayWing(id - 3);
    const float span = d.compact() ? 2.26f : d.style == 5 ? 3.65f : d.finned() ? 1.14f : 2.14f;
    const float tail = d.compact() ? 2.33f : 9.16f;
    for (float side : {-1.f, 1.f}) {
        // Paired steady ivory lamps identify the lower, unpowered route.
        const int studs = low ? 3 : upper ? 1 : d.compact() ? 2 : 5;
        for (int j = 0; j < studs; ++j) {
            float z = tail - j * (d.compact() ? 1.8f : 4.1f);
            lamp(m.world({span * side, .17f, z}), low ? .21f : .133f, upper ? 2 : 3);
        }
        if (d.finned() || d.style == 3) {
            vec3 tip = m.world({13.62f * side, -.59f, d.finned() ? 3.2f : 8.82f});
            float glimmer = ease((age - .1f) / .62f) * ease((2.5f - age) / .97f);
            if (glimmer > .03f)
                lamp(tip, .21f * glimmer, 2);
        }
        if (rail || receiver) {
            const float edge = 2.02f * side;
            for (float z : {-9.f, -5.f, -1.f, 3.f, 7.f}) {
                float shade = receiver ? 3 : live ? 2 : 0;
                quad(strip, m.world({edge, .09f, z}), m.world({edge + .16f, .09f, z}),
                     m.world({edge + .16f, .09f, z+2.7f}), m.world({edge, .09f, z+2.7f}), shade);
            }
        }
    }
    if (rail) {
        const float build = live ? 1.f : ease((age - (Game::relayPeriod - 2.f)) / 2.f);
        // Both halves share the two central vertices of each chevron.
        for (int i = 0; i < 6; ++i) {
            const float z = 2.6f - 2.42f * i;
            const float ink = live ? 2 : build * 6 > i ? 3 : 0;
            const vec3 tip = m.world({0, .13f, z}), foot = m.world({0, .13f, z+.6f});
            for (float s : {-1.f, 1.f}) {
                quad(strip, tip, m.world({s*1.6f, .13f, z+.88f}),
                     m.world({s*1.6f, .13f, z+1.48f}), foot, ink);
            }
        }
        if (live) {
            // Trace the route between the forks, never over the safe lane.
            const auto &out = g.fleet[id+3].pose;
            for (float s : {-1.f, 1.f}) {
                vec3 a = m.world({s*1.55f, .14f, -11.88f}), b = out.world({s*1.55f, .14f, 9.42f});
                for (int n = 0; n < 8; ++n) {
                    const float u = (n + fmodf(age * 2.4f, 1.f)) / 8;
                    vec3 at = glm::mix(a, b, u) + vec3(0, 7.6f * u * (1-u), 0);
                    lamp(at, .108f, n % 2 ? 3 : 2);
                }
            }
        }
    }
}

// Paired relay masts are fixed to the convoy, so there is no snapping
// to the camera or teleporting at a cycle boundary. One bank lights up.
const float side = g.relaySide();
const int first = int(floorf((-eye.z - cruise * g.time) / 132.f));
for (int index = first - 2; index <= first + 3; ++index) {
    vec3 point = {side * 82.f, -17.f, -cruise * g.time - (index * 132.f + 92.f)};
    const float range = eye.z - point.z;
    for (float b : {-1.f, 1.f}) {
        vec3 mast = vec3(b * 82.f, point.y, point.z);
        const float height = 115.f;
        for (float s : {-1.f, 1.f}) {
            ribbon(mast, mast + vec3(6*s, -height, 0), 1.2f, 0);
            ribbon(mast + vec3(6*s, -19, 0), mast + vec3(0, -19, 0), .83f, 0);
        }
        for (int i = 1; i < 11; ++i) {
            float a = i * 10.f, sign = i % 2 ? 1.f : -1.f;
            ribbon(mast + vec3(sign*a*.051f, -a, 0), mast + vec3(-sign*(a+10)*.051f, -a-10, 0), .66f, 0);
        }
        lamp(mast, .82f, 2);
    }
    float glow = g.lightning() * ease((range - 65) / 75) * ease((324 - range) / 113);
    if (glow > .03f) {
        vec3 prev = point;
        for (int j = 1; j <= 19; ++j) {
            float t = float(j);
            vec3 at = point + vec3(side*(4.f*sinf(31*t+g.relayCycle()+index) + .5f*t), 7.2f*t, 5.f*cosf(t*2.7f));
            ribbon(prev, at, .65f*glow, 3);
            if (j % 4 == 2) {
                vec3 fork = at + vec3(-side*9, 2, 0);
                ribbon(at, fork, .32f*glow, 3);
                ribbon(fork, fork + vec3(-side*4, -7, 0), .19f*glow, 3);
            }
            prev = at;
        }
    }
}
