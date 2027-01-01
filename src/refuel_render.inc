namespace {
struct RefuelRig : market::Sculpture {
    using Ink = market::Ink;
    static constexpr Ink ink{0}, bone{2.83f, .32f, 4}, white{3}, signal{2}, shell{1.76f, .52f, 1};
    void pods(Mesh &mesh) {
        for (int side : {-1, 1}) {
            float x = side * 12.15f;
            box({x, -1.86f, 1.53f}, {.4f, 1.76f, 3.8f}, ink);
            const auto v = [x](float z) { return vec3(x, -2.72f, z); };
            rod(v(-1.85f), v(-.8f), .085f, .86f, ink, 14);
            rod(v(-.8f), v(2.73f), .86f, .91f, bone, 14);
            rod(v(.51f), v(1.05f), .916f, .924f, signal, 14);
            rod(v(2.73f), v(4.44f), .91f, .64f, ink, 14);
            rod(v(4.44f), v(4.76f), .65f, .59f, signal, 14);
            rod(v(4.76f), v(4.86f), .59f, .51f, ink, 14);
            for (float j : {-1.f, 1.f})
                box({x + j * .37f, -2.72f, 4.868f}, {.09f, .43f, .04f}, white);
        }
        // Strakes either side of the centreline tank and a row of clamps.
        rod({0, -4.32f, -9}, {0, -4.32f, 7}, 1.63f, 1.62f, shell, 18);
        rod({0, -4.32f, 7}, {0, -4.17f, 10}, 1.62f, .35f, ink, 18);
        for (int i = 0; i < 5; i++) {
            float z = -7 + 3.2f * i;
            rod({0, -4.32f, z}, {0, -4.32f, z + .27f}, 1.71f, 1.71f, i % 2 ? ink : signal, 18);
        }
        flush(mesh);
    }
    void drogue(Mesh &mesh) {
        // Flexible radial web, open middle and striped drag skirt. A player
        // inside sees the clear central aperture, never an opaque disc.
        auto arc = [](int i, float r, float z) {
            float a = i * market::tau / 32.f;
            return vec3(r * sinf(a), r * cosf(a), z);
        };
        for (int i = 0; i < 32; ++i) {
            auto band = [&](float r0, float z0, float r1, float z1, Ink k) {
                panel(arc(i, r0, z0), arc(i + 1, r0, z0), arc(i + 1, r1, z1), arc(i, r1, z1), k);
            };
            band(1.68f, .08f, 1.78f, .07f, ink);
            band(1.42f, -.21f, 1.69f, .08f, i % 4 == 0 ? white : signal);
            band(1.25f, -.46f, 1.43f, -.21f, ink);
            if (i % 2 == 0)
                rod(arc(i, 1.57f, -.03f), arc(i, .22f, -1.53f), .034f, .019f, i % 4 ? bone : ink, 5);
            if (i % 4 == 0)
                rod(arc(i, 1.75f, .07f), arc(i, 1.96f, .12f), .081f, .077f, white, 6);
        }
        rod({0, 0, -1.91f}, {0, 0, -1.49f}, .12f, .29f, ink, 12);
        rod({0, 0, -1.48f}, {0, 0, -1.34f}, .29f, .19f, signal, 12);
        flush(mesh);
    }
};

void renderTanker(Renderer &r, const Game &g) {
    if (!g.hasTanker() || abs(g.tankerOrigin().z - r.eye.z) > 226.f)
        return;
    static Mesh pylons, basket;
    if (!pylons.n) {
        RefuelRig{}.pods(pylons);
        RefuelRig{}.drogue(basket);
    }
    const vec3 plane = g.tankerOrigin();
    r.jet(4, glm::scale(T(plane), vec3(1.35f)), g.time, .055f, .0f, .88f);
    r.draw(pylons, T(plane));
    // Both ends are sampled from the same world-space curve as the harness.
    const float s = g.tankerSide();
    vec3 other = plane + vec3(12.15f * s, -2.72f, 4.86f);
    vec3 escort = other + vec3(5.f * s, -8.f, 31.f + 1.15f * cosf(.84f * g.time));
    r.jet(1, glm::scale(T(escort), vec3(.55f)), g.time, .03f, 0, .7f);
    auto point = [&](int side, float u) {
        if (!side)
            return g.hose(std::lerp(g.reel.u, 1.f, u));
        return glm::mix(escort + vec3(0, -.55f, -6.8f), other, u) - vec3(0, 5 * u * (1 - u), 0);
    };
    for (int side = 0; side < 2; ++side) {
        vec3 a = point(side, 0);
        vec3 dir = glm::normalize(point(side, .05f) - a);
        float radius = side ? .23f : 1.f - .69f * ease(g.reel.u * 5);
        auto m = T(a) * Y(atan2f(-dir.x, -dir.z)) * X(asinf(dir.y));
        r.draw(basket, glm::scale(m, vec3(radius)));
        vec3 last{};
        for (int j = 0; j < 52; j++) {
            vec3 b = point(side, (j + 1) / 52.f);
            vec3 n = glm::cross(b - a, r.eye - a);
            n *= .143f / max(.0001f, glm::length(n));
            if (j == 0)
                last = n;
            quad(r.strip, a - last, a + last, b + n, b - n, j % 8 < 2 ? 2.f : j % 8 == 2 ? 3.f : 0.f);
            a = b;
            last = n;
        }
    }
}
} // namespace
