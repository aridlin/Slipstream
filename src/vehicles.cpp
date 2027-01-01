#include "vehicles.hpp"
#include "render.hpp"
#include "deckpaint.hpp"

namespace {
constexpr float tau = 6.28318530718f;
constexpr vec3 ink{0, 3, 0}, shell{2.8f, 3, .44f}, ivory{3, 3, 0}, blaze{2, 4, 0}, safety{1.94f, 3, .32f},
    rust{1.06f, 4, .34f}, carbon{.40f, 3, .35f}, iron{1.22f, 1, .65f}, pipes{1.76f, 2, .72f},
    track{1.68f, 3, 0};

struct Builder {
    std::vector<Vertex> v;
    void tri(vec3 a, vec3 b, vec3 c, vec3 paint) {
        auto n = glm::cross(b - a, c - a);
        if (glm::dot(n, n) < 1e-14f)
            return;
        n = glm::normalize(n);
        for (vec3 p : {a, b, c})
            v.push_back({p, n, paint});
    }
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 paint) {
        tri(a, b, c, paint);
        tri(a, c, d, paint);
    }
    void save(Mesh &dst) {
        dst.upload(v.data(), int(v.size()));
        v.clear();
    }
    // Clipped corners and a bevel keep the drone silhouette mechanically legible.
    void casing(vec3 p, float w, float d, float h, float r, vec3 paint, vec3 sides, bool top = true) {
        w /= 2;
        d /= 2;
        vec3 rim[] = {{-w + r, 0, -d}, {w - r, 0, -d}, {w, 0, -d + r}, {w, 0, d - r},
                      {w - r, 0, d},   {-w + r, 0, d}, {-w, 0, d - r}, {-w, 0, -d + r}};
        vec3 floor = p - vec3(0, h, 0);
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            auto a = p + rim[i], b = p + rim[j], c = floor + rim[j] * .96f, e = floor + rim[i] * .96f;
            if (top)
                tri(p, a, b, paint);
            quad(a, b, c, e, i % 2 ? iron : sides);
            tri(floor, e, c, carbon);
        }
    }
    void tube(vec3 a, vec3 b, float ra, float rb, vec3 paint, int count = 12, bool caps = true) {
        auto axis = glm::normalize(b - a);
        auto u = glm::normalize(glm::cross(axis, abs(axis.y) > .9f ? vec3(1, 0, 0) : vec3(0, 1, 0)));
        auto w = glm::cross(axis, u);
        auto radial = [&](int i) {
            float t = tau * i / count;
            return cosf(t) * u + sinf(t) * w;
        };
        for (int i = 0; i < count; i++) {
            auto q = radial(i), n = radial(i + 1);
            quad(a + ra * q, a + ra * n, b + rb * n, b + rb * q, paint);
            if (caps) {
                tri(a, a + ra * q, a + ra * n, paint);
                tri(b, b + rb * q, b + rb * n, paint);
            }
        }
    }
};

// The wing is a single continuous shell with separate full-span outboard elevons.
void flyingWing(Builder &b, Mesh *elevons) {
    using namespace vehicles;
    for (int k = 0; k < 2; k++) {
        float s = k ? 1.f : -1.f;
        Builder control;
        for (unsigned j = 1; j < std::size(stations); j++) {
            auto left = stations[j - 1], right = stations[j];
            bool flap = j + 1 == std::size(stations);
            auto ring = [&](Station q) {
                float tail = q.trailing - (flap ? 1.13f : 0.f), h = q.depth, x = q.x * s, y = q.y;
                return std::array<vec3, 7>{{{x, y - .35f * h, q.leading},
                                            {x, y, q.leading + .21f},
                                            {x, y, tail - .19f},
                                            {x, y - .29f * h, tail},
                                            {x, y - .54f * h, tail - .14f},
                                            {x, y - h, q.leading + (tail - q.leading) * .48f},
                                            {x, y - .63f * h, q.leading + .40f}}};
            };
            auto a = ring(left), c = ring(right);
            const vec3 paint[] = {
                shell, j == 1 ? vec3(.12f, 3, .11f) : j == 2 ? iron : carbon, ink, iron, carbon, iron, ink};
            for (int i = 0; i < 7; i++) {
                int next = (i + 1) % 7;
                if (i != 1) // The top face is tiled below.
                    b.quad(a[i], c[i], c[next], a[next], paint[i]);
            }
            if (flap) {
                for (int i = 1; i < 6; i++)
                    b.tri(c[0], c[i], c[i + 1], safety);
                auto vane = [&](Station q, float f) {
                    return vec3(q.x * s, q.y - .05f - .08f * f, q.trailing - 1.11f + 1.11f * f);
                };
                auto base = vec3(0, -.175f, 0);
                auto v0 = vane(left, 0), v1 = vane(right, 0), v2 = vane(right, 1), v3 = vane(left, 1);

                control.quad(v0 + base, v1 + base, v2 + base, v3 + base, iron);
                control.quad(v0, v0 + base, v3 + base, v3, carbon);
                control.quad(v1, v1 + base, v2 + base, v2, carbon);
                control.quad(v2, v2 + base, v3 + base, v3, ink);
                control.quad(v0, v0 + base, v1 + base, v1, iron);
                DeckPaint stripes;
                stripes.stripe(0, 0, 1, 1, safety);
                for (float u : {.04f, .47f, .84f, .89f})
                    stripes.stripe(u, 0, .028f, 1, u > .8f ? ivory : ink);
                stripes.bake(control, [&](float u, float v) {
                    return glm::mix(glm::mix(v0, v1, u), glm::mix(v3, v2, u), v);
                });
            }
            DeckPaint skin;
            auto patch = [&](float t, float t2, float f, float f2, vec3 col) {
                auto p = [&](float u, float v) {
                    return vec2(std::lerp(left.x, right.x, u),
                                std::lerp(std::lerp(a[1].z, c[1].z, u), std::lerp(a[2].z, c[2].z, u), v));
                };
                skin.panel({p(t, f), p(t2, f), p(t2, f2), p(t, f2)}, col);
            };
            patch(0, 1, 0, 1, paint[1]);
            patch(0, 1, 0, .063f, blaze);
            patch(0, 1, .086f, .10f, ivory);
            if (j > 1) {
                patch(0, 1, .76f, .81f, ink);
                patch(.06f, .073f, .10f, .98f, ink);
                patch(.927f, .94f, .10f, .98f, ink);
                patch(.13f, .64f, .16f, .53f, j == 2 ? carbon : track);
                patch(.13f, .64f, .53f, .55f, ivory);
                for (int i = 0; i < 7; ++i)
                    patch(.685f, .889f, .21f + i * .042f, .23f + i * .042f, ink);
            }
            if (flap) {
                patch(.49f, .95f, .11f, .99f, blaze);
                patch(.67f, .72f, .11f, 1.f, ivory);
                patch(.735f, .82f, .11f, 1.f, ink);
            }
            if (j == 1) {
                // Inner walkway, including the half-chevron up to the centre seam.
                skin.stripe(1.2f, -7, .04f, 15, ivory);
                for (float z : {-5.3f, 1.98f, 6.32f, 9.47f})
                    skin.stripe(0, z, 1.83f, .055f, ink);
                for (int i = 0; i < 11; i++)
                    skin.stripe(1.37f, -4.5f + .51f * i, .34f, .09f, ink);
                for (int i = 0; i < 9; ++i)
                    skin.stripe(.89f, -6.f + i * 1.65f, .14f, .21f, track);
                skin.stripe(1.89f, -10, .13f, 20, blaze);
                skin.stripe(2.08f, -10, .04f, 20, ivory);
                auto chevron = [&](float z, float w, float d, float depth, vec3 tone) {
                    skin.panel({{0, z}, {w, z + d}, {w, z + d + depth}, {0, z + depth}}, tone);
                };
                chevron(7.72f, 2.24f, .93f, .59f, blaze);
                chevron(8.74f, 2.24f, .93f, .36f, ivory);
                for (float z : {-9.76f, -8.51f, -7.26f})
                    chevron(z, 1.16f, .63f, .44f, ivory);
            }
            skin.bake(b, [&](float x, float z) {
                return vec3(s * x, std::lerp(left.y, right.y, (x - left.x) / (right.x - left.x)), z);
            });
        }
        control.save(elevons[k]);
        // Dual convergent exhausts with an annular lip and nested flame holder.
        auto engine = [&](float z, float r, float end, float radius, vec3 color, bool caps = false) {
            b.tube({4.85f * s, -1.99f, z}, {4.85f * s, -1.99f, end}, r, radius, color, 24, caps);
        };
        engine(-6.3f, 1.f, -5.85f, 1.17f, shell);
        engine(-5.85f, 1.17f, 5.91f, 1.17f, safety);
        engine(-6.3f, .93f, -5.8f, .86f, ink);
        engine(-6.3f, 1.f, -6.29f, .93f, iron);
        engine(5.91f, 1.17f, 6.51f, 1.18f, ink);
        engine(6.51f, 1.18f, 6.71f, 1.16f, ivory);
        engine(6.71f, 1.16f, 7.44f, 1.12f, iron);
        auto polar = [&](float z, float r, float index) {
            float a = tau * index / 20;
            return vec3(4.85f * s + r * cosf(a), -1.99f + r * sinf(a), z);
        };
        for (int j = 0; j < 20; j++) {
            b.quad(polar(7.43f, 1.13f, j), polar(7.43f, 1.13f, j + 1), polar(9.20f, .965f, j + 1),
                   polar(9.20f, .965f, j), j % 2 ? carbon : iron);
            b.quad(polar(7.82f, 1.102f, j + .1f), polar(7.82f, 1.102f, j + .16f), polar(8.96f, 1.f, j + .16f),
                   polar(8.96f, 1.f, j + .1f), ink);
        }
        engine(9.20f, .966f, 9.21f, .865f, ink);
        engine(9.21f, .865f, 8.48f, .78f, rust);
        engine(8.51f, .79f, 8.55f, .81f, blaze, true);
        b.tube({13.98f * s, -.93f, 4.14f}, {13.98f * s, -.93f, 8.18f}, .046f, .108f, ivory, 8);
    }
}

void freight(Builder &b) {
    // Interlocked chassis: lower battery pan, central lattice, upper spring deck.
    b.casing({0, -1.92f, 0}, 5.48f, 6.94f, .59f, .61f, iron, carbon);
    b.casing({0, -.55f, 0}, 6.02f, 7.27f, 1.51f, .41f, carbon, safety);
    b.casing({0, -.41f, 0}, 6.60f, 7.80f, .24f, .34f, ink, iron);
    b.casing({0, 0, 0}, 6.60f, 7.80f, .42f, .34f, ivory, blaze, false);
    DeckPaint top;
    top.deck(3.30f, 3.90f, .34f, ivory);
    top.stripe(-2.51f, -3.62f, 5.02f, 7.24f, ink);
    top.stripe(-2.28f, -3.44f, 4.56f, 6.88f, track);
    for (float s : {-1.f, 1.f}) {
        top.stripe(2.64f * s, -3.41f, .47f * s, 6.82f, blaze);
        for (int i = 0; i < 11; ++i) {
            float z = -3.13f + i * .593f;
            top.panel({{2.64f * s, z}, {3.11f * s, z - .23f}, {3.11f * s, z + .06f}, {2.64f * s, z + .29f}},
                      ink);
        }
        top.stripe(-2.04f, 2.58f * s, 4.08f, .48f * s, blaze);
        top.stripe(-1.36f, 2.71f * s, 2.72f, .19f * s, ivory);
        top.panel({{-2.27f * s, -2.36f}, {-1.11f * s, -2.36f}, {2.27f * s, 2.36f}, {1.11f * s, 2.36f}}, ink);
    }
    for (float s : {-1.f, 1.f})
        top.panel({{-2.15f * s, -2.21f}, {-1.36f * s, -2.21f}, {2.15f * s, 2.21f}, {1.36f * s, 2.21f}}, ivory);
    top.bake(b, [](float x, float z) { return vec3(x, 0, z); });
    for (float s : {-1.f, 1.f}) {
        float z = s * 3.65f;
        b.quad({-1.92f, -.69f, z}, {1.92f, -.69f, z}, {1.92f, -1.85f, z}, {-1.92f, -1.85f, z}, ink);
        for (float t : {-1.f, 1.f}) {
            b.quad({0, -.85f, z * 1.005f}, {1.45f * t, -.85f, z * 1.005f}, {1.11f * t, -1.2f, z * 1.005f},
                   {.52f * t, -1.2f, z * 1.005f}, ivory);
            b.quad({1.47f * t, -1.36f, z * 1.005f}, {.5f * t, -1.36f, z * 1.005f}, {0, -1.73f, z * 1.005f},
                   {1.15f * t, -1.73f, z * 1.005f}, blaze);
            vec3 hub = {5.94f * s, -.86f, t * 2.68f};
            b.tube({2.28f * s, -1.23f, t * 1.86f}, hub, .49f, .31f, carbon, 8);
            b.tube({2.94f * s, -1.74f, t * 3.35f}, hub, .22f, .13f, iron);
            b.tube({3.04f * s, -.6f, t * 3.27f}, hub, .16f, .12f, shell);
            b.tube({4.97f * s, -.86f, t * 2.68f}, hub, .32f, .32f, ink);
            b.tube({5.14f * s, -.86f, t * 2.68f}, {5.45f * s, -.86f, t * 2.68f}, .33f, .33f, blaze);
            b.tube({2.43f * s, -.56f, t * 3.36f}, {2.43f * s, -2.28f, t * 3.36f}, .24f, .24f, ink);
            for (int j = 0; j < 5; j++) {
                float h = -.72f - j * .27f;
                b.tube({2.43f * s, h, t * 3.36f}, {2.43f * s, h - .13f, t * 3.36f}, .283f, .283f, ivory);
            }
            b.casing({2.47f * s, -1.95f, 3.04f * t}, .94f, 1.13f, .61f, .22f, iron, ink);
        }
        for (int i = 0; i < 8; i++) {
            float z0 = -1.52f + i * .39f;
            b.tube({s * 3.f, -1.77f, z0 - .09f}, {s * 3.07f, -.85f, z0 + .1f}, .093f, .088f, ink, 6);
        }
        b.tube({s * 2.2f, -2.4f, -3.6f}, {s * 2.2f, -2.4f, 3.6f}, .125f, .125f, ink);
    }
}
void proprotor(Builder &pod, Builder &rotor) {
    auto shaft = [&](float a, float b, float r, float q, vec3 ink) {
        pod.tube({0, a, 0}, {0, b, 0}, r, q, ink, 16);
    };
    shaft(-1.16f, -.87f, .21f, .54f, iron);
    shaft(-.87f, -.45f, .54f, .57f, carbon);
    shaft(-.45f, .36f, .57f, .51f, safety);
    shaft(.36f, .51f, .51f, .46f, ivory);
    shaft(.51f, .66f, .46f, .34f, ink);
    shaft(.66f, .93f, .17f, .17f, pipes);
    rotor.tube({0, -.09f, 0}, {0, .09f, 0}, .36f, .37f, ink);
    rotor.tube({0, .09f, 0}, {0, .31f, 0}, .37f, .2f, safety);
    rotor.tube({0, .31f, 0}, {0, .4f, 0}, .2f, .055f, shell);
    for (int j = 0; j < 4; j++) {
        float a = tau * j / 4;
        auto point = [&](float r, float along, float pitch) {
            return vec3(r * cosf(a) - along * sinf(a), pitch, r * sinf(a) + along * cosf(a));
        };
        auto vane = [&](float r, float side) {
            float sweep = .33f * sat((r - 1.64f) / .66f);
            float width = r < .5f ? .075f : r < 2.1f ? .166f : .113f;
            return point(r, side * width + sweep, side * (.10f - .032f * r) - .048f * r);
        };
        float marks[] = {.25f, .53f, 1.64f, 1.94f, 2.1f, 2.29f};
        vec3 tones[] = {iron, ink, carbon, ivory, blaze};
        for (int k = 0; k < 5; k++) {
            float l = marks[k], r = marks[k + 1];
            rotor.quad(vane(l, 1), vane(r, 1), vane(r, -1), vane(l, -1), tones[k]);
        }
    }
}
void turbine(Builder &fan, Builder &exhaust) {
    fan.tube({0, 0, -.61f}, {0, 0, .03f}, .073f, .31f, ivory, 12);
    auto point = [](float r, float a, float z) { return vec3(r * cosf(a), r * sinf(a), z); };
    for (int n = 0; n < 12; n++) {
        float a = tau * n / 12;
        fan.quad(point(.28f, a, 0), point(.91f, a + .4f, .02f), point(.91f, a + .73f, -.034f),
                 point(.28f, a + .30f, -.084f), pipes);
        float tip = n % 2 ? .62f : .76f;
        auto p = [&](float f, float z, float r) { return point(r, a + tau * f / 12, z); };
        exhaust.quad(p(0, 0, .8f), p(1, 0, .8f), p(1, .27f, .67f), p(0, .27f, .67f), n % 3 ? blaze : ivory);
        exhaust.tri(p(0, .27f, .67f), p(1, .27f, .67f), p(.5f, tip, .45f), blaze);
    }
    exhaust.tube({0, 0, 0}, {0, 0, 1.1f}, .62f, .035f, ivory, 12);
}
// The outboard stations, dihedral and flap boundary follow tooling/jet.js.
// Mirror the starboard assembly for port. The brakes move independently
// of the trailing edge, so neither the panel nor its linkage crosses it.
constexpr float dihedral = .19f / 6.f;
constexpr vec3 hinge{8, -.94f + .062f, .72f}, sweep{1, dihedral, .12f};
struct JetTrim {
    Mesh fixed, brake, rods;
    JetTrim() {
        Builder a, b, links;
        auto at = [](float x, float z, float y) {
            return hinge + (x - 8) * sweep + vec3(0, y, z);
        };
        auto patch = [&](Builder &mesh, float l, float r, float f, float e, float y, vec3 color) {
            mesh.quad(at(l, f, y), at(l, e, y), at(r, e, y), at(r, f, y), color);
        };
        // Flush hinge covers and two slotted panels per side. All paint is
        // inset into the face itself, including the chipped trailing edge.
        for (auto [l, r] : {std::pair{8.18f, 10.19f}, std::pair{10.36f, 12.02f}}) {
            patch(a, l, r, -.05f, .81f, -.046f, carbon);
            patch(a, l + .07f, r - .07f, .81f, .85f, -.046f, ink);
            patch(b, l, r, 0, .13f, .012f, carbon);
            patch(b, l, l + .06f, .13f, .71f, .012f, ink);
            patch(b, r - .06f, r, .13f, .71f, .012f, ink);
            patch(b, l + .06f, r - .06f, .13f, .71f, .012f, shell);
            patch(b, l, r, .71f, .79f, .012f, safety);
            patch(b, l, r, 0, .86f, -.023f, iron);
            for (float x : {l, r})
                b.quad(at(x, 0, .012f), at(x, .86f, .012f), at(x, .86f, -.023f), at(x, 0, -.023f), ink);
            for (float z : {0.f, .86f})
                b.quad(at(l, z, .012f), at(r, z, .012f), at(r, z, -.023f), at(l, z, -.023f), ink);
            for (float x : {l + .22f, r - .22f}) {
                a.tube(at(x - .11f, 0, 0), at(x + .11f, 0, 0), .062f, .062f, iron, 8);
                // Folded stiffeners visible as the brake lifts.
                b.tri(at(x, .13f, -.023f), at(x, .67f, -.023f), at(x, .56f, -.078f), ink);
            }
            // A pair of telescoping actuators, with their full stroke
            // represented in normalized coordinates along the local Z axis.
            for (float x : {l + .55f, r - .55f}) {
                links.tube({x - 8, 0, 0}, {x - 8, 0, .54f}, .043f, .038f, safety, 6);
                links.tube({x - 8, 0, .54f}, {x - 8, 0, 1}, .024f, .024f, ivory, 6, false);
            }
            float last = l;
            int k = 0;
            for (float x : {l + .29f, l + .33f, l + .48f, r - .58f, r - .49f, r - .47f, r}) {
                float start = .79f + .036f * ((k + 1) % 3 == 0);
                b.quad(at(last, .79f, .012f), at(last, .86f, .012f), at(x, .86f, .012f),
                       at(x, start, .012f), (k & 1) ? pipes : ink);
                if (start > .79f)
                    b.tri(at(last, .79f, .012f), at(x, start, .012f), at(x, .79f, .012f), iron);
                last = x;
                ++k;
            }
        }
        // Streamlined navigation lamp pod forward of the moving aileron.
        vec3 bulb{13.93f, -.727f, 2.45f};
        auto lens = [&](float z){ return bulb + vec3(0, 0, z); };
        a.tube(lens(-.84f), lens(-.21f), .04f, .153f, carbon, 8, false);
        a.tube(lens(-.21f), lens(-.14f), .153f, .16f, ivory, 8, false);
        a.tube(lens(-.14f), lens(.12f), .16f, .137f, blaze, 8, false);
        a.tube(lens(.12f), lens(.29f), .137f, .02f, ink, 8);
        // Scalloped fan duct lip with alternating alloy petals and a dark
        // inner return. The core stays open to the original exhaust cone.
        auto duct = [](int i, float radius, float z) {
            float theta = tau * (i % 24) / 24;
            return vec3(5.28f + radius * sinf(theta), -2.89f + radius * cosf(theta), z);
        };
        auto tip = [&](int i, float w) {
            return duct(i, (i % 2 ? .503f : .56f) - w, i % 2 ? -.79f : -.962f);
        };
        for (int i = 0; i < 24; ++i) {
            int j = i + 1;
            a.quad(duct(i, .60f, -1.47f), duct(j, .60f, -1.47f), duct(j, .655f, -1.28f),
                   duct(i, .655f, -1.28f), ink);
            a.quad(duct(i, .655f, -1.28f), duct(j, .655f, -1.28f), tip(j, 0), tip(i, 0), i % 2 ? iron : carbon);
            a.quad(tip(i, 0), tip(j, 0), tip(j, .043f), tip(i, .043f), pipes);
            a.quad(tip(i, .043f), tip(j, .043f), duct(j, .535f, -1.165f), duct(i, .535f, -1.165f), ink);
        }
        links.save(rods);
        a.save(fixed);
        b.save(brake);
    }
};

struct FleetMeshes {
    Mesh wing, control[2], fan, exhaust, drone, nacelle, rotor;
    FleetMeshes() {
        Builder a, b;
        flyingWing(a, control);
        a.save(wing);
        turbine(a, b);
        a.save(fan);
        b.save(exhaust);
        freight(a);
        a.save(drone);
        proprotor(a, b);
        a.save(nacelle);
        b.save(rotor);
    }
};
} // namespace

void drawJetTrim(Renderer &r, const Craft &d, vec3 feet) {
    const auto &p = d.pose;
    vec3 delta = p.p - r.eye;
    if (glm::dot(delta, delta) > 85.f * 85.f)
        return;
    static JetTrim trim;
    const auto foot = p.local(feet);
    for (float s : {-1.f, 1.f}) {
        if (d.sheared == s)
            continue;
        auto model = glm::scale(p.model(), vec3(s, 1, 1));
        r.draw(trim.fixed, model);
        // Lift the spoiler on the descending side of a roll. Both open
        // under deceleration. Fold flat before the runner steps onto one.
        vec3 clearance = glm::max(glm::abs(vec3(foot.x * s, foot.y, foot.z) -
                                            vec3(10, -.81f, 1.38f)) - vec3(2, .5f, .7f), vec3(0));
        float angle = clamp(.09f - 4.8f * s * p.turn + (.5f - p.throttle) * .68f, 0.f, .54f);
        angle *= ease(sat(glm::length(clearance) / 1.48f));
        auto joint = glm::rotate(T(hinge), -angle, glm::normalize(sweep)) * T(-hinge);
        r.draw(trim.brake, model * joint);
        if (angle > .045f && glm::dot(delta, delta) < 34.f * 34.f) {
            // All four cylinders on a wing share a stroke. Draw as a unit.
            vec3 lower = hinge + vec3(0, -.046f, .26f);
            vec3 upper = vec3(joint * glm::vec4(hinge + vec3(0, -.034f, .62f), 1));
            vec3 stroke = upper - lower;
            vec3 up = glm::normalize(glm::cross(stroke, sweep));
            mat4 links{glm::vec4(sweep, 0), glm::vec4(up, 0), glm::vec4(stroke, 0), glm::vec4(lower, 1)};
            r.draw(trim.rods, model * links);
        }
    }
}

void drawVehicle(Renderer &r, const Craft &d, float time) {
    static FleetMeshes shapes;
    const auto &p = d.pose;
    auto model = p.model();
    if (d.style == 3) {
        r.draw(shapes.wing, model);
        for (int k = 0; k < 2; k++) {
            float s = k ? 1.f : -1.f;
            vec3 joint(8.5f * s, -.69f, 5.94f);
            vec3 axis = glm::normalize(vec3(5.5f, -.21f * s, 2.20f * s));
            auto hinge = glm::rotate(T(joint), p.flap * .73f + s * p.turn * 1.48f, axis) * T(-joint);
            r.draw(shapes.control[k], model * hinge);
            r.draw(shapes.fan, model * T({4.85f * s, -1.99f, -5.84f}) * Z(time * 42.f * s));
            float plume = 1.f + 1.52f * p.throttle + .19f * sinf(time * 36.f + s);
            r.draw(shapes.exhaust,
                   model * T({4.85f * s, -1.99f, 9.12f}) * glm::scale(mat4(1), vec3(1, 1, plume)));
        }
    } else if (d.style == 4) {
        r.draw(shapes.drone, model);
        for (float s : {-1.f, 1.f})
            for (float end : {-1.f, 1.f}) {
                float tilt =
                    -.86f - .38f * p.throttle + .096f * end * cosf(time * d.freq + d.phase) + s * p.turn;
                auto pod = model * T({5.94f * s, -.86f, 2.68f * end}) * X(tilt);
                r.draw(shapes.nacelle, pod);
                r.draw(shapes.rotor, pod * T({0, .92f, 0}) * Y(s * end * 34.f * time + end));
            }
    }
}
