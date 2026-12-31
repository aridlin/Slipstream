// All geometry is reconstructed from the impact age and the debris slot.
// Rewinding a burst plays the same plume and ballistic paths backwards.
namespace {
struct HeavyBlast {
    Renderer &r;
    vec3 centre;
    float age, size, seed;
    bool launch;
    static constexpr float tau = 6.283185307f;
    Vertex point(vec3 q, float tone) const { return {centre + q * size, {0, 0, 1}, {tone, 3, 0}}; }
    void face(Vertex a, Vertex b, Vertex c) const {
        r.strip.push_back(a);
        r.strip.push_back(b);
        r.strip.push_back(c);
    }
    void strip(Vertex a, Vertex b, Vertex c, Vertex d) const {
        face(a, b, c);
        face(a, c, d);
    }
    // A turbulent front rolls back over its hot inner surface. Displace
    // the whole shell continuously to avoid separate spherical puffs.
    void plume(vec3 origin, float radius, float phase, float heat) const {
        if (radius < .025f)
            return;
        constexpr int sides = 22, bands = 13;
        std::array<Vertex, sides> row;
        for (int j = 0; j <= bands; j++) {
            float a = tau * (float(j) / bands - .5f) * .5f, y = sinf(a), w = cosf(a);
            Vertex a0{}, b0{}, lastA{}, lastB{};
            for (int i = 0; i < sides; i++) {
                float angle = tau * i / sides;
                vec3 n(w * cosf(angle), y, w * sinf(angle));
                float curl = phase - 3.1f * age + n.y * 2.7f;
                float bulge =
                    sinf(5 * n.x + curl) * cosf(4.7f * n.z - curl) + .35f * cosf(12 * n.y + n.z * 4 + phase);
                float fleck = sinf(11 * n.x - 8 * n.y + phase) * cosf(9 * n.z + curl);
                float crimp = .24f * bulge + .12f * fleck;
                vec3 p = origin + n * (radius * (1 + crimp));
                p.y += radius * (.21f * bulge + .1f * n.y);
                // Inner light fades through the accent ink to the sooty rim.
                float tone = heat + 1.09f * bulge - .67f * fleck - .62f * n.y;
                tone += .37f * max(0.f, n.y - .6f);
                Vertex b = point(p, clamp(tone, 0.f, 3.f)), aPrev = j ? row[i] : b;
                if (i == 0) {
                    a0 = aPrev;
                    b0 = b;
                } else if (j)
                    strip(lastA, aPrev, b, lastB);
                if (j && i == sides - 1)
                    strip(aPrev, a0, b0, b);
                row[i] = lastB = b;
                lastA = aPrev;
            }
        }
    }
    // Two broken fronts on the pressure sphere, one skimming the deck,
    // the other tilted through the updraft. Both narrow as they expand.
    void wave() const {
        float fade = 1 - sat(age / .35f);
        if (!fade)
            return;
        for (int k = 0; k < (launch ? 3 : 2); k++) {
            // Keep the flame small at the boots, but let the pressure ring
            // race across the entire deck as the runner clears it.
            const bool deck = k == 2;
            const float visibility = deck ? 1 - ease((age - .085f) / .145f) : fade;
            if (!visibility)
                continue;
            const float radius = deck ? (.32f + 3.8f * (1 - expf(-8.f * age))) / size
                                      : .65f + 7.65f * (1 - fade * fade);
            const float width = deck ? visibility * .46f / size : fade;
            mat3 tilt = deck ? mat3(1.f)
                             : mat3(Y(seed * .25f) * X(k ? 1.18f : .21f) * Z(k ? .26f : -.13f));
            for (int i = 0; i < 80; i++) {
                if ((i * 3 + k * 13) % 31 < int(10 * (1 - visibility)))
                    continue;
                auto radial = [&](int j) {
                    float a = tau * j / 80;
                    return tilt * vec3(cosf(a), 0, sinf(a));
                };
                vec3 a = radial(i), b = radial(i + 1);
                float thick = (.17f + .13f * sinf(.61f * i + age * 8)) * width;
                strip(point(a * (radius - thick), 2), point(b * (radius - thick), 2), point(b * radius, 3),
                      point(a * radius, 3));
                strip(point(a * radius, 3), point(b * radius, 3), point(b * (radius + .083f * width), 3),
                      point(a * (radius + .083f * width), 3));
            }
        }
    }
    void draw() const {
        wave();
        float rise = age * age * 2.2f;
        float fire = 1 - ease((age - .068f) / .396f);
        float fill = .33f + .67f * (1 - powf(1 - sat(age / .33f), 3));
        float body = fill * (1 - ease((age - .32f) / .84f));
        vec3 drift(0, rise, age * age * 3.1f);
        plume(drift, body * 2.78f, seed, .11f + 3.45f * fire);
        // Shredded secondary lobes roll out from under the fireball,
        // exposing gaps before drifting into the slipstream.
        for (int i = 0; i < 6; i++) {
            float a = i * 2.399963f + seed;
            vec3 dir(cosf(a), sinf(a), sinf(a * 2.7f) * .57f);
            float delay = float(i % 3) * .035f;
            float t = age - delay;
            if (t <= 0)
                continue;
            float w = ease(t / .18f) * (1 - ease((t - .39f) / (.75f + .14f * (i % 3))));
            vec3 base = dir * (2.68f * fill) + drift * (1 + .1f * i);
            base.y += t * t * (1.13f + .27f * i);
            plume(base, (1.18f + .24f * (i % 3)) * w, a, .115f + 2.19f * (1 - ease(t / .43f)));
        }
        // Each shard follows a separate arc. Sample progressively older
        // points for a torn, curling ribbon behind the bright leading tip.
        for (int i = 0; i < 49; ++i) {
            float a = i * 2.399963f + seed;
            float life = .33f + .82f * (.5f + .5f * sinf(i * 6.79f));
            if (age >= life)
                continue;
            float left = 1 - age / life;
            vec3 dir = glm::normalize(vec3(cosf(a), sinf(a) + .11f, cosf(i * 1.93f + seed)));
            vec3 cross = glm::normalize(glm::cross(dir, abs(dir.y) < .8f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
            vec3 normal = glm::cross(dir, cross);
            float range = 5.1f + 7.1f * (.5f + .5f * sinf(i * 7.323f));
            auto path = [&](float t) {
                return dir * (range * (1 - expf(-5.4f * t))) + vec3(0, -7.3f * t * t, t * t * 4.3f) +
                       cross * (.26f * t * sinf(12 * t + a));
            };
            vec3 end = path(age + .012f);
            float width = (.066f + .031f * (i % 4)) * left;
            vec3 side = (cross * cosf(a + age * 8) + normal * sinf(a + age * 8)) * width;
            vec3 axis = dir * (width * 2.4f);
            float tone = i % 4 == 0 ? 0 : age < .17f ? 3 : i % 2 ? 2 : 0;
            face(point(end + axis, tone), point(end - axis - side, 0), point(end + side, tone));
            face(point(end + axis, tone), point(end - side, 0), point(end + normal * width, 2));
            // The paper-white core punches through a broken ink silhouette
            // in the first few frames, before the pressure front overtakes it.
            if (age < .12f && i % 2) {
                float burst = 1 - ease(age / .12f);
                vec3 root = dir * (.67f + age * 16);
                vec3 tip = dir * (range * (.4f + .32f * (1 - burst)));
                vec3 w = cross * (.48f * burst);
                face(point(root - w, 1), point(root + w, 2), point(tip, 0));
                face(point(root - normal * .37f * burst, 3), point(root + normal * .37f * burst, 3),
                     point(tip, 2));
            }
            float trail = i % 3 == 0 ? 1.f : 1 - ease((age - .05f) / (.11f + .045f * (i % 4)));
            if (trail > 0) {
                vec3 prev = end, prevW = side * trail;
                for (int j = 1; j <= 6; j++) {
                    float u = j / 6.f;
                    vec3 p = path(max(0.f, age + .012f - u * (.155f + .27f * age)));
                    float w = trail * width * (.64f + 1.43f * u);
                    vec3 right = glm::cross(dir, r.eye - centre - p * size);
                    right *= w / max(.001f, glm::length(right));
                    float head = 3.f - ease((age - .12f) / .21f);
                    float tail = .06f + 1.19f * (1 - ease((age - .09f) / .19f));
                    strip(point(prev - prevW, head + (tail - head) * (u - 1.f / 6)),
                          point(prev + prevW, head + (tail - head) * (u - 1.f / 6)),
                          point(p + right, head + (tail - head) * u),
                          point(p - right, head + (tail - head) * u));
                    prev = p;
                    prevW = right;
                }
            }
        }
    }
};
} // namespace

void drawBlast(Renderer &r, const Game &g) {
    for (int i = 0; i < int(g.sparks.size()); ++i) {
        const auto &b = g.sparks[i];
        if (b.scale < 1.6f || b.age >= 1.55f)
            continue;
        float distance = glm::length(r.eye - b.p);
        if (distance < .45f)
            continue;
        // A rocket jump may begin within a metre of the eye. Keep the
        // hot centre below the player and leave space to see the landing.
        float scale = min(sqrtf(b.scale / 1.65f), distance * .094f);
        const bool launch = g.takeoffFX > 0 && g.blastFX > 0 && g.floor < 0 &&
                            b.p == g.blastPoint && distance < 15.f;
        HeavyBlast{r, b.p, b.age, scale, i * 1.57f, launch}.draw();
    }
}
