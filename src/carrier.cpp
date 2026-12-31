#include "packed.hpp"
#include "carrier.hpp"
#include <cstring>
#include <stdexcept>
MESH_DATA(transport, "transport.xz");
namespace {
struct Airlift {
    Mesh hull, lights, skin[10];
    std::vector<Vertex> parts;
    void panel(vec3 a, vec3 b, vec3 c, vec3 d, float k, float shade = .21f, float pattern = 3) {
        vec3 n = glm::normalize(glm::cross(b - a, c - a));
        for (auto p : {a, b, c, a, c, d})
            parts.push_back({p, n, {k, pattern, shade}});
    }
    void box(float x, float y, float z, float w, float h, float l, float k, float shade = .21f) {
        vec3 a{x - w / 2, y - h / 2, z - l / 2}, u{w, 0, 0}, v{0, h, 0}, q{0, 0, l};
        for (float side : {0.f, 1.f}) {
            vec3 b = a + side * q;
            panel(b, b + u, b + u + v, b + v, k, shade);
            b = a + side * v;
            panel(b, b + u, b + u + q, b + q, k, shade);
            b = a + side * u;
            panel(b, b + v, b + v + q, b + q, k, shade);
        }
    }
    Airlift() {
        auto *bytes = transport;
        for (auto &panel : skin) {
            uint32_t count = 0;
            std::memcpy(&count, bytes, 4);
            bytes += 4;
            if (size_t(transport_end - bytes) < count * sizeof(Vertex))
                throw std::runtime_error("Transport mesh truncated");
            panel.upload(bytes, count);
            bytes += count * sizeof(Vertex);
        }
        box(0, -.31f, 2.77f, 9, .62f, 19.56f, .31f);
        box(0, 6.42f, -2.14f, 8.49f, .61f, 12.76f, 2.98f);
        box(0, 2.75f, -7.5f, 9.3f, 7.3f, 1.1f, .42f);
        box(0, 3, -6.91f, 5.25f, 5.9f, .2f, 1.3f);
        box(0, 3, -6.78f, .11f, 5.95f, .2f, 0);
        box(0, 6.54f, 4.36f, 10.66f, 1.35f, .48f, 0);
        for (int i = 0; i < 15; i++)
            box(0, .01f, 12 - i * 1.28f, 8.48f, .025f, .028f, 1.5f, 0);
        for (float s : {-1.f, 1.f}) {
            box(s * 4.45f, 3, -1.62f, .72f, 6.5f, 11.67f, 2);
            box(s * 4.62f, 3.04f, 4.25f, 1, 7.15f, .17f, 0);
            box(s * 4.62f, 3.03f, 4.39f, .55f, 6.58f, .16f, 2, 0);
            box(s * 4.16f, -.04f, 8.4f, .55f, .52f, 8.28f, 2);
            box(s * 3.47f, .03f, 3.45f, .13f, .06f, 18, 3, 0);
            box(s * 2.48f, 2.53f, -6.77f, .15f, 4.4f, .14f, 3, 0);
            for (int i = 0; i < 6; i++) {
                box(s * 4.08f, 3.2f, 3.5f - 1.82f * i, .18f, 6, .22f, .16f);
                box(s * 3.96f, 4.6f, 3.55f - 1.82f * i, .11f, 1.33f, .1f, 3, 0);
            }
            for (int i = 0; i < 20; i++)
                box(s * 3.8f, .065f, 12.2f - .49f * i, .32f, .11f, .27f, i % 2 ? 0.f : 3.f, 0);
            for (float z : {10.6f, 8.45f, 6.3f, 4.15f, 2.f}) {
                panel({0, .057f, z - 1}, {2 * s, .057f, z}, {2 * s, .057f, z + .46f}, {0, .057f, z - .54f}, 2,
                      0);
            }
        }
        for (float r : {2.50f, 2.05f})
            for (int i = 0; i < 48; i++) {
                auto p = [&](float a, float b) {
                    return vec3(a * cosf(.1308997f * b), .087f, a * sinf(.1308997f * b) - 1.25f);
                };
                panel(p(r, i), p(r, i + 1), p(r - .17f, i + 1), p(r - .17f, i), 3, 0);
            }
        box(0, .086f, -1.25f, 2.32f, .05f, .38f, 2, 0);
        box(0, .086f, -1.25f, .38f, .05f, 2.32f, 2, 0);
        hull.upload(parts.data(), parts.size());
        parts.clear();
        for (float s : {-1.f, 1.f})
            box(s * 4.22f, .3f, 0, .24f, .16f, 1.1f, 3, 0);
        lights.upload(parts.data(), parts.size());
        parts.clear();
    }
};
} // namespace
void drawCarrier(Renderer &r, const Craft &d, float t) {
    static Airlift plane;
    const mat4 base = d.pose.model();
    r.draw(plane.hull, base);
    r.draw(plane.skin[0], base);
    auto hinge = [&](int k, vec3 p, mat4 turn) {
        vec3 pivot(-2.26f * p.x, 2.16f * (p.y - 1.5f) + (k >= 7 ? 4.3f : 0), 4.2f - 1.92f * (p.z + 6.4f));
        r.draw(plane.skin[k], base * T(pivot) * turn * T(-pivot));
    };
    for (int i = 0; i < 2; i++) {
        float s = i ? -1.f : 1.f;
        float a = s * (t * 27.3f + 1.6f * d.pose.throttle);
        hinge(1 + i * 2, {5.53f * s, 4.79f, 4.53f}, Z(a));
        hinge(2 + i * 2, {10.68f * s, 4.68f, 4.22f}, Z(a + .32f));
        hinge(5 + i, {1.06f * s, 5.08f, -.72f}, X(d.pose.flap * .73f + s * d.pose.turn));
        hinge(7 + i, {.47f * s, 4.96f, -14.96f}, X(-d.pose.pitch * 2));
    }
    hinge(9, {0, 4.95f, -13.66f}, Y(d.pose.turn));
    for (int j = 0; j < 3; j++)
        r.draw(plane.lights, base * T({0, 0, 11.94f - j * 2.5f - fmodf(t * 6.f, 2.5f)}));
}

#include "beacon.inc"
