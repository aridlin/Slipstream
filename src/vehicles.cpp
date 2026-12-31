#include "vehicles.hpp"
#include "render.hpp"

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
    // Stamped graphics on horizontal surfaces. Height offsets are real layers of paint.
    void panel(vec2 a, vec2 b, vec2 c, vec2 d, float y, vec3 paint) {
        quad({a.x, y, a.y}, {b.x, y, b.y}, {c.x, y, c.y}, {d.x, y, d.y}, paint);
    }
    void stripe(float x, float z, float w, float h, float y, vec3 paint) {
        panel({x, z}, {x + w, z}, {x + w, z + h}, {x, z + h}, y, paint);
    }
    void chevron(float z, float w, float d, float depth, float y, vec3 paint) {
        for (float s : {-1.f, 1.f})
            panel({0, z}, {s * w, z + d}, {s * w, z + d + depth}, {0, z + depth}, y, paint);
    }
    // Clipped corners and a bevel keep the drone silhouette mechanically legible.
    void casing(vec3 p, float w, float d, float h, float r, vec3 paint, vec3 sides) {
        w /= 2;
        d /= 2;
        vec3 rim[] = {{-w + r, 0, -d}, {w - r, 0, -d}, {w, 0, -d + r}, {w, 0, d - r},
                      {w - r, 0, d},   {-w + r, 0, d}, {-w, 0, d - r}, {-w, 0, -d + r}};
        vec3 floor = p - vec3(0, h, 0);
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            auto a = p + rim[i], b = p + rim[j], c = floor + rim[j] * .96f, e = floor + rim[i] * .96f;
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
                control.quad(v0, v1, v2, v3, safety);
                control.quad(v0 + base, v1 + base, v2 + base, v3 + base, iron);
                control.quad(v0, v0 + base, v3 + base, v3, carbon);
                control.quad(v1, v1 + base, v2 + base, v2, carbon);
                control.quad(v2, v2 + base, v3 + base, v3, ink);
                control.quad(v0, v0 + base, v1 + base, v1, iron);
                for (float u : {.04f, .47f, .84f, .89f}) {
                    auto l = glm::mix(v0, v1, u), r = glm::mix(v0, v1, u + .028f), up = vec3(0, .009f, 0);
                    control.quad(l + up, r + up, glm::mix(v3, v2, u + .028f) + up, glm::mix(v3, v2, u) + up,
                                 u > .8f ? ivory : ink);
                }
            }
            auto at = [&](float t, float f, float offset) {
                auto q = sample(std::lerp(left.x, right.x, t));
                return vec3(q.x * s, q.y + offset,
                            std::lerp(q.leading + .21f, q.trailing - (flap ? 1.32f : .19f), f));
            };
            auto patch = [&](float t, float t2, float f, float f2, vec3 col, float height = .013f) {
                b.quad(at(t, f, height), at(t2, f, height), at(t2, f2, height), at(t, f2, height), col);
            };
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
                patch(.49f, .95f, .11f, .99f, blaze, .025f);
                patch(.67f, .72f, .11f, 1.f, ivory, .034f);
                patch(.735f, .82f, .11f, 1.f, ink, .034f);
            }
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
        // Longitudinal shoulder strakes, cooling louvers and outboard beacons.
        for (int i = 0; i < 11; i++) {
            float z = -4.5f + .51f * i;
            b.stripe(1.37f * s, z, .34f * s, .09f, .016f, ink);
        }
        b.stripe(1.89f * s, -10.f, .13f * s, 20.f, .018f, blaze);
        b.stripe(2.08f * s, -10.f, .04f * s, 20.f, .018f, ivory);
        b.stripe(1.2f * s, -7.f, .04f * s, 15.f, .012f, ivory);
        for (int j = 0; j < 9; ++j)
            b.stripe(.89f * s, -6.f + j * 1.65f, .14f * s, .21f, .017f, track);
        for (float z : {-5.3f, 1.98f, 6.32f, 9.47f})
            b.stripe(.0f, z, s * 1.83f, .055f, .014f, ink);
        b.tube({13.98f * s, -.93f, 4.14f}, {13.98f * s, -.93f, 8.18f}, .046f, .108f, ivory, 8);
    }
    // Broad rear identification bands are visible while closing from behind.
    b.chevron(7.72f, 2.24f, .93f, .59f, .026f, blaze);
    b.chevron(8.74f, 2.24f, .93f, .36f, .026f, ivory);
    for (float z : {-9.76f, -8.51f, -7.26f})
        b.chevron(z, 1.16f, .63f, .44f, .024f, ivory);
}

void freight(Builder &b) {
    // Interlocked chassis: lower battery pan, central lattice, upper spring deck.
    b.casing({0, -1.92f, 0}, 5.48f, 6.94f, .59f, .61f, iron, carbon);
    b.casing({0, -.55f, 0}, 6.02f, 7.27f, 1.51f, .41f, carbon, safety);
    b.casing({0, -.41f, 0}, 6.60f, 7.80f, .24f, .34f, ink, iron);
    b.casing({0, 0, 0}, 6.60f, 7.80f, .42f, .34f, ivory, blaze);
    // Shock rails and deck warning stripes with a layered X in the middle.
    b.stripe(-2.51f, -3.62f, 5.02f, 7.24f, .009f, ink);
    b.stripe(-2.28f, -3.44f, 4.56f, 6.88f, .016f, track);
    for (float s : {-1.f, 1.f}) {
        b.stripe(2.64f * s, -3.41f, .47f * s, 6.82f, .01f, blaze);
        for (int i = 0; i < 11; ++i) {
            float z = -3.13f + i * .593f;
            b.panel({2.64f * s, z}, {3.11f * s, z - .23f}, {3.11f * s, z + .06f}, {2.64f * s, z + .29f},
                    .018f, ink);
        }
        b.panel({-2.27f * s, -2.36f}, {-1.11f * s, -2.36f}, {2.27f * s, 2.36f}, {1.11f * s, 2.36f}, .028f,
                ink);
        b.panel({-2.15f * s, -2.21f}, {-1.36f * s, -2.21f}, {2.15f * s, 2.21f}, {1.36f * s, 2.21f}, .037f,
                ivory);
        b.stripe(-2.04f, 2.58f * s, 4.08f, .48f * s, .023f, blaze);
        b.stripe(-1.36f, 2.71f * s, 2.72f, .19f * s, .035f, ivory);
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
