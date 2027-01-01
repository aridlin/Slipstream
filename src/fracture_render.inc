// The local top of every detached panel is the collision plane (y = 0).
// One cached mesh per kind. Section state belongs to Game, never the renderer.
#include "itemgeometry.hpp"
#include "vehicles.hpp"

namespace {
struct Fragments : market::Sculpture {
    using Ink = market::Ink;
    static constexpr Ink ink{0}, bone{2.83f, .27f, 4}, white{3}, signal{2}, red{1.25f, .44f, 5},
        seam{.5f, .29f, 1}, dural{1.75f, .8f, 1};

    void chevron(float z, float w, float depth, Ink paint) {
        for (float s : {-1.f, 1.f}) {
            vec3 a{0, .023f, z}, b{s * w, .023f, z + .22f}, v{0, 0, depth};
            panel(a, b, b + v, a + v, paint);
        }
    }

    // Three broad chevrons count down as the courier banks away. Paint
    // both the roof and the aft bumper so the lane reads from a low run.
    void courier(Mesh &mesh, int count) {
        box({0, .051f, 0}, {4.92f, .021f, 6.72f}, ink);
        box({0, -1.32f, 3.91f}, {4.76f, 1.65f, .065f}, ink);
        for (int n = 0; n < 3; ++n) {
            float z = -2.94f + 2.06f * n;
            Ink active = n < count ? white : seam;
            for (float side : {-1.f, 1.f}) {
                vec3 a{0, .073f, z}, b{side * 2.25f, .073f, z + .91f}, v{0, 0, .75f};
                panel(a, b, b + v, a + v, active);
            }
            box({1.47f * (n - 1), -1.32f, 3.96f}, {1.19f, .94f, .026f}, active);
        }
        flush(mesh);
    }

    void freight(Mesh &mesh) {
        box({0, -1, 0}, {1.97f, 1.94f, 1.97f}, seam);
        for (int i = -4; i <= 4; ++i) {
            float x = i * .213f;
            box({x, -.035f, 0}, {.205f, .07f, 1.9f}, bone);
            for (float s : {-1.f, 1.f}) {
                box({x, -1, .98f * s}, {.18f, 1.82f, .037f}, i % 2 ? red : signal);
                box({s * .98f, -1, x}, {.037f, 1.82f, .18f}, red);
            }
        }
        for (float s : {-1.f, 1.f}) {
            box({0, -.061f, s * .969f}, {2.f, .125f, .062f}, ink);
            box({s * .969f, -.062f, 0}, {.062f, .124f, 1.9f}, ink);
            for (float u : {-1.f, 1.f}) {
                box({s * .965f, -1, u * .965f}, {.075f, 2, .075f}, ink);
                box({s * .79f, -1, u}, {.07f, 1.96f, .03f}, ink);
                box({s * .79f, -.11f, u * 1.022f}, {.092f, .16f, .019f}, bone);
                box({s * .82f, .012f, u * .83f}, {.145f, .018f, .117f}, ink);
                box({s * .82f, .024f, u * .83f}, {.066f, .012f, .056f}, white);
            }
            box({s * .79f, .003f, 0}, {.069f, .014f, 2}, ink);
            box({0, -1, s * 1.008f}, {1.27f, .43f, .022f}, white);
            for (int i = 0; i < 8; i++)
                box({-.51f + i * .143f, -1, s * 1.022f}, {i % 3 ? .038f : .084f, .26f, .015f}, ink);
        }
        box({0, .007f, 0}, {1.22f, .01f, 1.56f}, ink);
        chevron(-.63f, .44f, .24f, white);
        chevron(-.19f, .44f, .24f, signal);
        chevron(.25f, .44f, .24f, signal);
        flush(mesh);
    }

    void foil(Mesh &mesh) {
        // A sliced airfoil, exposed end ribs and overlapping repair panels.
        // Mirrored at draw time so the root stays toward the fuselage.
        for (int p = 0; p < 10; ++p) {
            float x = -1 + .2f * p, t = x + .199f;
            auto rib = [](float x, float y, float z) { return vec3{x, y * (.81f - .19f * x), z}; };
            for (int j = 0; j < 7; ++j) {
                constexpr float contour[8][2] = {{0, -.94f},     {0, .69f},   {-.08f, 1},      {-.51f, 1},
                                                 {-1.72f, .06f}, {-2, -.73f}, {-1.42f, -.99f}, {0, -.94f}};
                auto edge = [&](float x, int n) { return rib(x, contour[n][0], contour[n][1]); };
                panel(edge(x, j), edge(t, j), edge(t, j + 1), edge(x, j + 1),
                      p == 9   ? signal
                      : j == 2 ? ink
                      : j >= 3 ? dural
                      : p == 8 ? ink
                               : bone);
            }
            for (float z : {-.83f, .59f})
                box({x + .022f, .013f, z}, {.009f, .041f, .022f}, ink);
        }
        box({0, -.64f, -.86f}, {1.999f, 1.13f, .19f}, ink);
        box({0, -.57f, .67f}, {1.999f, .9f, .063f}, ink);
        for (int k = 0; k < 8; ++k) {
            float z = -.85f + .215f * k;
            const float length = .033f + .043f * (k % 3);
            rod({-.989f, -.58f, z}, {-1 - length, -.34f - (k % 2) * .79f, z - .033f}, .036f, .013f,
                k % 2 ? red : ink, 5);
        }
        box({-.18f, .005f, -.12f}, {1.43f, .016f, .13f}, ink);
        for (int j = 0; j < 7; ++j) {
            const vec3 a(-.86f + .2f * j, .018f, -.173f), u(.1f, 0, 0), v(.051f, 0, .108f);
            panel(a, a + u, a + u + v, a + v, signal);
        }
        chevron(-.62f, .22f, .121f, ink);
        chevron(.187f, .22f, .121f, ink);
        flush(mesh);
    }

    void mounting(Mesh &mesh, bool split) {
        // A twin-bolt inspection cover, painted on top and aft so the
        // unbroken bolt is legible from a low sprint as well as a dive.
        // The aft collar gives the same target to players approaching
        // below the wing. One broken bar marks the first rivet.
        const vec3 hub{0, -2.15f, .31f};
        for (int j = 0; j < 20; ++j) {
            auto ring = [&](int i, float radius, float z) {
                float a = i * market::tau / 20;
                return hub + vec3(radius * cosf(a), radius * sinf(a), z);
            };
            auto band = [&](float r, float z, float inner, float depth, Ink paint) {
                panel(ring(j, r, z), ring(j + 1, r, z), ring(j + 1, inner, depth), ring(j, inner, depth),
                      paint);
            };
            band(.97f, -.96f, .94f, -.07f, ink);
            band(.94f, -.07f, .75f, 0, split ? signal : white);
            band(.75f, 0, .45f, -.09f, ink);
        }
        for (int j : {-1, 1})
            if (j > 0 || !split)
                box(hub + vec3(.24f * j, 0, .019f), {.26f, .83f, .085f}, split ? white : signal);
        box({0, -.16f, 0}, {1.88f, .29f, 1.66f}, ink);
        box({0, -.145f, .83f}, {1.66f, .19f, .044f}, signal);
        box({0, -.01f, 0}, {1.63f, .064f, 1.5f}, split ? signal : white);
        for (int j : {-1, 1}) {
            float x = .41f * j;
            if (j < 0 && split) {
                box({x, .04f, 0}, {.64f, .036f, 1.42f}, ink);
                continue;
            }
            rod({x, .021f, 0}, {x, .075f, 0}, .37f, .36f, ink, 8);
            rod({x, .076f, 0}, {x, .104f, 0}, .21f, .20f, split ? white : signal, 6);
            box({x, .111f, 0}, {.225f, .025f, .053f}, ink);
        }
        flush(mesh);
    }

    void plume(Mesh &mesh, Ink tone) {
        for (int i = 0; i < 8; i++) {
            auto pt = [](int j) {
                const float a = j * market::tau / 8;
                return vec3(cosf(a), sinf(a), .16f * sinf(3 * a));
            };
            tri(pt(i), pt(i + 1), {0, 0, -.82f}, tone);
            tri(pt(i), pt(i + 1), {0, 0, 1.25f}, tone);
        }
        flush(mesh);
    }
};

void renderMounts(Renderer &r, const Craft &d) {
    static Mesh covers[2];
    for (int side : {-1, 1}) {
        bool hit = d.mounting == side;
        Mesh &m = covers[hit];
        if (!m.n)
            Fragments{}.mounting(m, hit);
        r.draw(m, T(d.bolt(side)) * mat4(d.pose.rot) * Z(.026f * side));
    }
}

void renderSections(Renderer &r, const Game &g) {
    static Mesh panels[2];
    for (const Section &s : g.sections) {
        if (!s.live() || abs(s.pose.p.z - r.eye.z) > 168 || s.pose.p.y < r.eye.y - 115)
            continue;
        if (s.kind == Section::Courier) {
            Craft courier;
            courier.style = 4;
            courier.phase = s.stall;
            courier.pose = s.pose;
            drawVehicle(r, courier, g.time);
            static Mesh markings[4];
            int count = clamp(int(ceilf((s.stall - s.age) * 3.f)), 0, 3);
            auto &m = markings[count];
            if (!m.n)
                Fragments{}.courier(m, count);
            r.draw(m, s.pose.model());
            continue;
        }
        bool wing = s.kind == Section::Wing;
        Mesh &m = panels[wing ? 1 : 0];
        if (!m.n) {
            if (wing)
                Fragments{}.foil(m);
            else
                Fragments{}.freight(m);
        }
        vec3 scale = s.half;
        if (wing)
            scale.x *= float(s.side);
        r.draw(m, glm::scale(s.pose.model(), scale));
    }
}

// Sequential pulses leave the failing nacelle in the aircraft's slipstream.
// The origin moves with the stressed wing. All ages rewind with the simulation.
void stressTrail(Renderer &r, const Craft &d, float t) {
    static Mesh smoke, fire, spark;
    if (!smoke.n) {
        Fragments{}.plume(smoke, Fragments::seam);
        Fragments{}.plume(fire, Fragments::red);
        Fragments{}.plume(spark, Fragments::signal);
    }
    const float growth = ease(d.stress);
    const vec3 origin =
        d.pose.world(d.compact() ? vec3(1.43f * d.tear, -.61f, 1.9f) : vec3(5.28f * d.tear, -2.66f, -3.48f));
    for (int j = 0; j < 16; ++j) {
        const float u = fmodf(t * 1.53f + j / 16.f, 1.f);
        if (u > d.stress / d.stressRate * 1.53f)
            continue;
        float rise = 1.13f * u * u;
        float radius = (.28f + growth * .86f) * (.8f + u) * (1 - ease((u - .59f) / .41f));
        if (radius < .025f)
            continue;
        vec3 at = origin +
                  vec3(u * .63f * sinf(3.2f * j), rise + u * .44f * cosf(.87f * j), u * (10 + growth * 13));
        Mesh &mesh = u < .16f && j % 2 ? spark : u < .35f ? fire : smoke;
        r.draw(mesh,
               glm::scale(T(at) * Z(j * 1.91f + u * 1.83f), vec3(radius, radius * .92f, radius * 1.68f)));
    }
    if (growth < .12f)
        return;
    for (int j = 0; j < 9; ++j) {
        float a = j * 2.39f, u = fmodf(t * 2.47f + j / 9.f, 1.f);
        vec3 at = origin + vec3(1.78f * u * cosf(a), 1.85f * u * sinf(a) - 1.4f * u * u, 6.42f * u);
        r.draw(spark, glm::scale(T(at) * Y(.23f * cosf(a)) * X(.26f * sinf(a)),
                                 vec3(.053f, .048f, .48f) * growth * (1 - u * .77f)));
    }
}
} // namespace
