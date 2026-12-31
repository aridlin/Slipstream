#include "taxi.hpp"
#include "render.hpp"

namespace {
constexpr float tau = 6.28318530718f;
constexpr vec3 ink{0, 3, 0}, snow{3, 3, 0}, hull{2.9f, 3, .32f}, silk{2.68f, 3, .40f}, signal{2, 3, 0},
    orange{1.95f, 3, .25f}, rail{1.35f, 4, .53f}, dark{.34f, 3, .28f}, lens{.24f, 1, .16f},
    glass{.70f, 1, .22f};
constexpr vec3 pivots[] = {{5.18f, -2.36f, -3.18f}, {9.40f, -2.34f, -1.47f}, {4.85f, -2.39f, 5.51f}};
struct Shell {
    std::vector<Vertex> vertices;
    void tri(vec3 a, vec3 b, vec3 c, vec3 color) {
        vec3 n = glm::cross(b - a, c - a);
        if (glm::dot(n, n) < 1.e-12f)
            return;
        n = glm::normalize(n);
        for (vec3 p : {a, b, c})
            vertices.push_back({p, n, color});
    }
    void face(vec3 a, vec3 b, vec3 c, vec3 d, vec3 color) {
        tri(a, b, c, color);
        tri(a, c, d, color);
    }
    void store(Mesh &mesh) {
        mesh.upload(vertices.data(), int(vertices.size()));
        vertices.clear();
    }
    void tube(vec3 a, vec3 b, float ra, float rb, vec3 color, int sides = 12) {
        vec3 dir = glm::normalize(b - a);
        vec3 u = glm::normalize(glm::cross(dir, abs(dir.y) < .8f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        vec3 v = glm::cross(dir, u);
        auto at = [&](int i) {
            float angle = tau * i / sides;
            return u * cosf(angle) + v * sinf(angle);
        };
        for (int i = 0; i < sides; i++) {
            vec3 p = at(i), q = at(i + 1);
            face(a + p * ra, a + q * ra, b + q * rb, b + p * rb, color);
            tri(a, a + p * ra, a + q * ra, color);
            tri(b, b + p * rb, b + q * rb, color);
        }
    }
};

// The passenger cell uses one continuous skin. Pillars, side glass, window
// reflections and pinstripes are facets of that skin, never coincident decals.
void cabin(Shell &b) {
    struct Ring {
        float z, height, width, radius;
    };
    constexpr Ring rings[] = {
        {-8.02f, -3.22f, 0, 0},         {-7.9f, -3.17f, .71f, .48f},   {-7.53f, -3.04f, 1.42f, 1.f},
        {-7.18f, -2.93f, 1.81f, 1.29f}, {-6.46f, -2.76f, 2.2f, 1.72f}, {-5.86f, -2.66f, 2.39f, 1.99f},
        {-4.16f, -2.51f, 2.63f, 2.31f}, {-4.02f, -2.5f, 2.65f, 2.33f}, {-3.1f, -2.5f, 2.71f, 2.44f},
        {-2.15f, -2.5f, 2.75f, 2.45f},  {-2.02f, -2.5f, 2.75f, 2.45f}, {-.33f, -2.5f, 2.75f, 2.45f},
        {-.17f, -2.5f, 2.75f, 2.45f},   {1.37f, -2.5f, 2.75f, 2.45f},  {1.52f, -2.51f, 2.75f, 2.44f},
        {3.15f, -2.54f, 2.65f, 2.36f},  {3.29f, -2.55f, 2.63f, 2.33f}, {4.19f, -2.59f, 2.48f, 2.12f},
        {5.14f, -2.70f, 2.04f, 1.76f},  {5.45f, -2.72f, 1.86f, 1.57f}, {6.34f, -2.78f, 1.22f, 1.03f},
        {7.56f, -2.65f, .73f, .59f},    {8.48f, -2.56f, .31f, .29f},   {8.76f, -2.54f, 0, 0}};
    constexpr float cuts[] = {0, 3, 19, 32, 43, 50, 53, 64, 76, 88, 91, 97, 103, 116, 132, 153, 172, 180};
    for (float side : {-1.f, 1.f}) {
        auto at = [&](Ring r, int i) {
            float phi = cuts[i] * tau / 360;
            return vec3(side * r.width * sinf(phi), r.height + r.radius * cosf(phi), r.z);
        };
        for (unsigned j = 1; j < std::size(rings); j++) {
            auto a = rings[j - 1], d = rings[j];
            bool post = j == 7 || j == 10 || j == 12 || j == 14 || j == 16;
            bool windscreen = j >= 3 && j <= 6;
            for (unsigned k = 1; k < std::size(cuts); k++) {
                vec3 tone = k >= 15 ? dark : k >= 13 ? silk : hull;
                if (j > 2 && j < 20) {
                    if (k == 11 || k == 12)
                        tone = k == 11 ? snow : signal;
                    if (k == 10)
                        tone = ink;
                    if (k <= 9 && (windscreen || k >= 4 || j >= 18)) {
                        tone = post || k == 9 ? ink : (k < 7 ? glass : lens);
                        if (k == 6 && !post)
                            tone = rail;
                        if (windscreen && k == 1)
                            tone = ink;
                        if (j == 18 && k <= 3)
                            tone = signal;
                    }
                    if (j == 19 && k == 9)
                        tone = signal;
                }
                if (j == 2 && k >= 8 && k <= 9)
                    tone = k == 8 ? snow : ink;
                if (j > 20 && k < 8)
                    tone = orange;
                b.face(at(a, k - 1), at(a, k), at(d, k), at(d, k - 1), tone);
            }
        }
        // Passenger door split lines, latch pockets and undercarriage sponsons.
        for (int j : {7, 12, 16}) {
            for (int i = 9; i < 15; i++) {
                vec3 offset{.012f * side, -.012f, 0};
                b.tube(at(rings[j], i) + offset, at(rings[j], i + 1) + offset, .023f, .023f, dark, 6);
            }
        }
        for (float z : {-1.6f, .63f}) {
            b.tube({side * 2.20f, -3.94f, z}, {side * 2.20f, -3.94f, z + .38f}, .046f, .046f, ink);
        }
        vec3 gear{1.84f * side, -4.42f, 0};
        b.tube(gear + vec3(0, 0, -3.8f), gear + vec3(0, 0, -2.5f), .07f, .36f, hull);
        b.tube(gear + vec3(0, 0, -2.5f), gear + vec3(0, 0, 2.8f), .36f, .33f, orange);
        b.tube(gear + vec3(0, 0, 2.8f), gear + vec3(0, 0, 4.1f), .33f, .03f, rail);
        for (float z : {-2.1f, 2.18f}) {
            vec3 a{side * 1.83f, -4.61f, z};
            b.tube(a - vec3(.11f, 0, 0), a + vec3(.11f, 0, 0), .41f, .41f, ink, 18);
            b.tube(a - vec3(.122f, 0, 0), a + vec3(.122f, 0, 0), .26f, .26f, rail, 14);
        }
    }
}

// Chamfered service deck. The outer rim follows the collision octagon.
void roof(Shell &b) {
    auto ring = [&](float x, float z, float y) {
        float a = x - .34f, c = z - .34f;
        return std::array<vec3, 8>{
            {{-a, y, -z}, {a, y, -z}, {x, y, -c}, {x, y, c}, {a, y, z}, {-a, y, z}, {-x, y, c}, {-x, y, -c}}};
    };
    auto band = [&](auto a, auto c, vec3 color) {
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            b.face(a[i], a[j], c[j], c[i], color);
        }
    };
    auto deck = ring(3.30f, 3.90f, -.019f);
    auto lip = ring(3.30f, 3.90f, -.18f), rim = ring(3.16f, 3.78f, -.31f);
    auto seal = ring(2.94f, 3.69f, -.39f), base = ring(2.17f, 3.5f, -.79f);
    band(deck, lip, signal);
    band(lip, rim, ink);
    band(rim, seal, hull);
    band(seal, base, dark);
    for (int i = 1; i < 7; i++) {
        b.tri(deck[0], deck[i], deck[i + 1], snow);
        b.tri(base[0], base[i + 1], base[i], dark);
    }
    auto stamp = [&](float x, float z, float w, float h, vec3 tone, float y = -.008f) {
        b.face({x, y, z}, {x + w, y, z}, {x + w, y, z + h}, {x, y, z + h}, tone);
    };
    // Two checker ribbons flank a large slanted TAXI stencil. The open
    // white lane preserves the player's landing shadow and jump direction.
    for (float side : {-1.f, 1.f}) {
        stamp(side * 2.93f, -3.55f, side * .26f, 7.10f, signal);
        stamp(side * 2.14f, -3.55f, side * .045f, 7.10f, ink);
        for (int j = 0; j < 20; j++)
            stamp(side * (2.22f + .34f * (j % 2)), -3.40f + j * .34f, side * .34f, .34f, ink);
        for (float z : {-2.98f, -2.33f}) {
            float y = -.003f;
            b.face({0, y, z}, {1.58f * side, y, z + .45f}, {1.58f * side, y, z + .78f}, {0, y, z + .33f},
                   signal);
        }
        stamp(side * .26f, 2.72f, side * 1.55f, .15f, ink);
        stamp(side * .26f, 3.04f, side * 1.55f, .26f, signal);
    }
    auto letter = [&](float x, float y) { return vec3(x - .13f * y, 0, y + .32f); };
    auto stroke = [&](float x, float y, float end, float top, float w) {
        b.face(letter(x, y), letter(x + w, y), letter(end + w, top), letter(end, top), ink);
    };
    stroke(-1.69f, -.83f, -1.69f, -.54f, .80f);
    stroke(-1.43f, -.54f, -1.43f, .83f, .28f);
    stroke(-.60f, -.83f, -.91f, .83f, .26f);
    stroke(-.56f, -.83f, -.25f, .83f, .26f);
    stroke(-.57f, .25f, -.57f, .51f, .33f);
    stroke(.05f, -.83f, .72f, .83f, .30f);
    stroke(.72f, -.83f, .05f, .83f, .30f);
    stroke(1.24f, -.83f, 1.24f, .83f, .31f);
}

// Cambered high wing with swept tip and a second, rising V-tail.
void aeroplane(Shell &b, float side) {
    struct Section {
        float x, y, z, chord, thick;
    };
    auto foil = [&](Section a, Section c, vec3 tone) {
        auto ring = [&](Section q) {
            auto at = [&](float f, float h) {
                return vec3(q.x * side, q.y + q.thick * h, q.z + f * q.chord);
            };
            return std::array<vec3, 8>{{at(0, 0), at(.033f, .32f), at(.125f, .48f), at(.37f, .55f),
                                        at(.805f, .165f), at(1, 0), at(.405f, -.41f), at(.055f, -.33f)}};
        };
        auto l = ring(a), r = ring(c);
        for (int i = 0; i < 8; i++) {
            int next = (i + 1) % 8;
            vec3 color = i == 0 ? ink : i == 1 ? signal : i == 4 ? dark : i > 4 ? rail : tone;
            b.face(l[i], r[i], r[next], l[next], color);
        }
        for (int i = 1; i < 7; i++)
            b.tri(r[0], r[i], r[i + 1], ink);
    };
    constexpr Section wing[] = {{2.07f, -1.62f, -2.62f, 4.14f, .73f}, {5.18f, -1.95f, -2.28f, 3.43f, .64f},
                                {7.74f, -2.05f, -1.64f, 2.77f, .51f}, {8.08f, -2.06f, -1.49f, 2.66f, .49f},
                                {9.42f, -2.11f, -.85f, 2.04f, .36f},  {10.24f, -1.92f, -.1f, 1.3f, .23f},
                                {10.66f, -1.24f, .68f, .65f, .095f}};
    constexpr Section tail[] = {{.41f, -2.79f, 5.02f, 3.14f, .59f}, {3.92f, -2.34f, 6.11f, 2.07f, .42f},
                                {4.87f, -2.21f, 6.44f, 1.8f, .39f}, {5.9f, -1.19f, 7.23f, 1.43f, .28f},
                                {6.1f, -.95f, 7.45f, 1.29f, .19f},  {6.66f, -.16f, 8.03f, .74f, .11f}};
    for (unsigned i = 1; i < std::size(wing); ++i)
        foil(wing[i - 1], wing[i], (i == 3 || i == 6) ? orange : i == 5 ? dark : hull);
    for (unsigned i = 1; i < std::size(tail); ++i)
        foil(tail[i - 1], tail[i], i == 4 ? hull : i > 2 ? orange : silk);
    // Motor forks span each tilt axle. Fore, outer and tail stations have
    // different load paths into the spar, but share the same rotating unit.
    for (int k = 0; k < 3; k++) {
        vec3 p = pivots[k];
        p.x *= side;
        for (float s : {-1.f, 1.f}) {
            vec3 joint = p + vec3(s * .43f, 0, 0);
            vec3 spar = joint + vec3(0, k == 0 ? .45f : k == 1 ? .33f : .15f, 1.73f);
            b.tube(spar, joint, .24f, .13f, silk);
            b.tube(joint - vec3(.11f, 0, 0), joint + vec3(.11f, 0, 0), .18f, .18f, ink);
            b.tube(joint - vec3(.127f, 0, 0), joint + vec3(.127f, 0, 0), .115f, .115f, signal);
        }
    }
}

void power(Shell &pod, Shell &rotor) {
    auto axial = [](float h) { return vec3(0, h, 0); };
    auto drum = [&](float y, float h, float a, float b, vec3 c) {
        pod.tube(axial(y), axial(h), a, b, c, 16);
    };
    drum(-1.04f, -.84f, .13f, .24f, ink);
    drum(-.84f, -.53f, .24f, .32f, rail);
    drum(-.53f, -.36f, .32f, .35f, signal);
    drum(-.36f, .44f, .35f, .375f, hull);
    drum(.44f, .64f, .375f, .31f, dark);
    drum(.64f, .72f, .31f, .29f, signal);
    drum(.72f, .88f, .18f, .18f, ink);
    rotor.tube(axial(-.069f), axial(.11f), .245f, .262f, dark, 16);
    rotor.tube(axial(.11f), axial(.26f), .262f, .193f, silk, 16);
    rotor.tube(axial(.26f), axial(.38f), .193f, .015f, orange, 16);
    struct Vane {
        float r, w, sweep;
    };
    constexpr Vane blade[] = {{.18f, .05f, 0},       {.4f, .117f, .01f},    {.79f, .146f, -.022f},
                              {1.31f, .109f, -.13f}, {1.52f, .092f, -.18f}, {1.63f, .08f, -.218f},
                              {1.69f, .04f, -.255f}};
    // The local Y axis is the motor shaft. Each swept blade twists from
    // a coarse root pitch to a narrow white tip.
    for (int j = 0; j < 5; j++) {
        float a = tau * j / 5;
        auto at = [&](Vane q, float sign) {
            float z = q.sweep + q.w * sign;
            return vec3(q.r * cosf(a) - z * sinf(a), q.w * sign * (.76f - .34f * q.r),
                        q.r * sinf(a) + z * cosf(a));
        };
        for (unsigned k = 1; k < std::size(blade); ++k) {
            vec3 c = k == 1 ? rail : k == 5 ? signal : k == 6 ? snow : ink;
            auto p = blade[k - 1], q = blade[k];
            rotor.face(at(p, -1), at(q, -1), at(q, 1), at(p, 1), c);
        }
    }
}

struct Taxi {
    Mesh fuselage, motor, fan;
    Taxi() {
        Shell b, r;
        cabin(b);
        roof(b);
        for (float s : {-1.f, 1.f})
            aeroplane(b, s);
        b.store(fuselage);
        power(b, r);
        b.store(motor);
        r.store(fan);
    }
};
} // namespace

void drawTaxi(Renderer &renderer, const Craft &craft, float time) {
    static Taxi shape;
    const auto &pose = craft.pose;
    mat4 body = pose.model();
    renderer.draw(shape.fuselage, body);
    for (float side : {-1.f, 1.f}) {
        for (int i = 0; i < 3; i++) {
            vec3 p = pivots[i];
            p.x *= side;
            float beat = craft.phase + time * craft.freq;
            float tilt = clamp(-1.18f - .19f * pose.throttle + .20f * cosf(beat + i * .18f) +
                                   side * pose.turn - .032f * i,
                               -1.54f, -.82f);
            mat4 pod = body * T(p) * X(tilt);
            float rotation =
                side * (i == 1 ? -1.f : 1.f) * (time * (29.7f + .46f * i) + .6f * i + .48f * sinf(beat));
            renderer.draw(shape.motor, pod);
            renderer.draw(shape.fan, pod * T({0, .91f, 0}) * Y(rotation));
        }
    }
}
