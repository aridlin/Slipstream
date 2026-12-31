#pragma once
#include "render.hpp"

// Geometry shared by the stall, the display models and the shop thumbnails.
namespace market {
constexpr float tau = 6.283185307f;
struct Ink {
    float tone, shade, pattern;
    constexpr Ink(float tone, float shade = 0, float pattern = 3)
        : tone(tone), shade(shade), pattern(pattern) {}
};
constexpr Ink soot(0), chalk(3), brass(2.2f, .74f, 5), wood(1.05f, .4f), hide(.47f, .3f, 4),
    cotton(2.95f, .6f, 5), skin(2.95f, .79f, 5);

struct Sculpture {
    std::vector<Vertex> v;

    void flush(Mesh &dst) {
        dst.upload(v.data(), v.size());
        v.clear();
    }
    void tri(vec3 a, vec3 b, vec3 c, Ink k) {
        vec3 n = glm::cross(b - a, c - a);
        if (glm::dot(n, n) < 1.e-16f)
            return;
        n = glm::normalize(n);
        for (vec3 p : {a, b, c})
            v.push_back({p, n, {k.tone, k.pattern, k.shade}});
    }
    void panel(vec3 a, vec3 b, vec3 c, vec3 d, Ink k) {
        tri(a, b, c, k);
        tri(a, c, d, k);
    }
    void box(vec3 p, vec3 size, Ink k) {
        const vec3 u(size.x, 0, 0), h(0, size.y, 0), q(0, 0, size.z);
        p -= size * .5f;
        for (float t : {0.f, 1.f}) {
            vec3 b = p + t * u;
            panel(b, b + h, b + h + q, b + q, k);
            b = p + t * h;
            panel(b, b + q, b + q + u, b + u, k);
            b = p + t * q;
            panel(b, b + u, b + u + h, b + h, k);
        }
    }
    void rod(vec3 a, vec3 b, float r, float end, Ink k, int N = 8) {
        vec3 d = glm::normalize(b - a);
        vec3 u = glm::normalize(glm::cross(d, abs(d.x) < .8f ? vec3(1, 0, 0) : vec3(0, 0, 1)));
        vec3 w = glm::cross(u, d);
        auto dir = [&](int i) {
            float t = tau * i / N;
            return u * cosf(t) + w * sinf(t);
        };
        for (int i = 0; i < N; i++) {
            vec3 l = dir(i), m = dir(i + 1);
            panel(a + r * l, a + r * m, b + end * m, b + end * l, k);
            tri(a, a + r * l, a + r * m, k);
            tri(b, b + end * l, b + end * m, k);
        }
    }
    struct Section {
        float y, rx, rz, z = 0;
    };
    void band(vec3 p, Section a, Section b, Ink k, int sides = 14) {
        auto at = [&](Section s, int i) {
            float phi = tau * i / sides;
            return p + vec3(s.rx * sinf(phi), s.y, s.z + s.rz * cosf(phi));
        };
        for (int i = 0; i < sides; i++)
            panel(at(a, i), at(a, i + 1), at(b, i + 1), at(b, i), k);
    }
    void loft(vec3 p, std::initializer_list<Section> sections, Ink k, int n = 14) {
        for (auto s = sections.begin() + 1; s != sections.end(); s++)
            band(p, s[-1], *s, k, n);
    }
    void oval(vec3 p, vec3 size, Ink k, int n = 10) {
        auto at = [&](int i) {
            float theta = (float(i) / n - .25f) * tau;
            return Section{size.y * sinf(theta), size.x * cosf(theta), size.z * cosf(theta)};
        };
        for (int i = 0; i < n / 2; i++)
            band(p, at(i), at(i + 1), k, n);
    }
};
} // namespace market
