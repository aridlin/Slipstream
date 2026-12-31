#include "climbrails.hpp"
#include "itemgeometry.hpp"

namespace {
using market::Ink;
constexpr Ink black(0), paper(3), signal(2), red(1), gunmetal(.34f, .23f, 1), cast(1.02f, .38f, 2),
    alloy(2.46f, .46f, 1), enamel(2, .26f, 1);

struct SlingLoad : market::Sculpture {
    // Stamp corrugations into a continuous sheet between the corner posts.
    // The top two metres are already present in the baked helicopter cargo.
    void sheet(vec3 start, vec3 along, vec3 out, float height, int n) {
        vec3 h(0, height, 0);
        auto p = start;
        for (int i = 0; i < n; ++i) {
            auto step = [&](float t, float depth, Ink finish) {
                vec3 next = start + along * ((i + t) / n) + out * depth;
                panel(p, next, next + h, p + h, finish);
                p = next;
            };
            step(.12f, 0, red);
            step(.24f, 1, cast);
            step(.76f, 1, enamel);
            step(.88f, 0, red);
            step(1, 0, gunmetal);
        }
    }
    void container(float bottom) {
        if (bottom < Craft::bottom(1)) {
            float h = -1.98f - bottom;
            sheet({-3.04f, bottom, -3.61f}, {6.08f, 0, 0}, {0, 0, -.08f}, h, 16);
            for (float side : {-1.f, 1.f}) {
                sheet({3.09f * side, bottom, -3.56f}, {0, 0, 7.18f}, {.08f * side, 0, 0}, h, 18);
                for (float z : {-3.59f, 3.56f})
                    box({3.07f * side, bottom + h * .5f, z}, {.211f, h - .025f, .211f}, black);
                // The load bears against the upper cargo along two steel sills.
                for (float y : {-1.998f, bottom + .079f})
                    box({3.08f * side, y, 0}, {.205f, .186f, 7.18f}, gunmetal);
            }
            box({0, bottom + .11f, 0}, {6.31f, .22f, 7.372f}, gunmetal);
            box({0, -1.966f, -3.59f}, {6.26f, .164f, .224f}, black);
            for (int i = -3; i <= 3; i++)
                box({0, bottom - .013f, i * .95f}, {6.10f, .04f, .134f}, black);
        }
    }
    // Paint and tape share a single tube surface. No overlaid decals
    // to flicker when the player gets within arm's reach.
    void grip(float y) {
        float x = -2.86f;
        constexpr int edges = 16;
        auto at = [&](float u, int edge) {
            float angle = market::tau * edge / edges;
            return vec3(u, y + .077f * sinf(angle), 4.02f + .077f * cosf(angle));
        };
        auto segment = [&](float end, Ink paint) {
            for (int i = 0; i < edges; i++) {
                Ink finish = i >= 10 && i < 15 ? (paint.tone == 3 ? enamel : gunmetal) : paint;
                panel(at(x, i), at(end, i), at(end, i + 1), at(x, i + 1), finish);
            }
            x = end;
        };
        segment(-2.44f, alloy);
        segment(-2.34f, black);
        for (int i = -1; i <= 1; ++i) {
            float center = i * 1.48f;
            segment(center - .68f, signal);
            segment(center - .62f, black);
            segment(center + .62f, paper);
            segment(center + .68f, black);
        }
        segment(2.34f, signal);
        segment(2.44f, black);
        segment(2.86f, alloy);
    }
    void clevis(float side, float y) {
        float x = side * 2.83f;
        // Bolted backing plate, tapered stand-off and a socket around the rail.
        box({x, y, 3.799f}, {.51f, .72f, .08f}, black);
        box({x, y, 3.85f}, {.426f, .636f, .061f}, enamel);
        for (float s : {-1.f, 1.f}) {
            vec3 p(x, y + .242f * s, 3.877f);
            rod(p, p + vec3(0, 0, .026f), .055f, .05f, black, 6);
            rod(p + vec3(0, 0, .023f), p + vec3(0, 0, .039f), .035f, .035f, alloy, 6);
        }
        rod({x, y, 3.88f}, {x, y, 4.023f}, .184f, .115f, cast, 8);
        auto axle = [&](float a, float b, float radius, Ink ink) {
            rod({side * a, y, 4.02f}, {side * b, y, 4.02f}, radius, radius, ink, 12);
        };
        axle(2.63f, 3.016f, .139f, black);
        axle(2.652f, 2.978f, .154f, enamel);
        axle(3.008f, 3.046f, .091f, alloy);
        axle(3.043f, 3.064f, .067f, gunmetal);
    }
    void mark(float x, float y, float scale, Ink color) {
        vec3 q(x, y, 3.794f), h(0, .177f * scale, 0);
        for (float side : {-1.f, 1.f}) {
            vec3 tip = q + vec3(.397f * scale * side, -.242f * scale, 0);
            panel(q, tip, tip + h, q + h, color);
        }
    }
    void step(float y) {
        // Each chevron points along the actual climb path. Repeat across
        // the grip so it remains visible on a catch away from the centre.
        mark(0, y + .538f, 1, signal);
        mark(0, y + .839f, .84f, paper);
        for (float side : {-1.f, 1.f}) {
            mark(side * 1.86f, y + .653f, .82f, signal);
            // Stamped diagonal stiffeners leave a clear area around each grip.
            for (float x : {.50f, 1.05f}) {
                vec3 a(x * side, y + .211f, 3.776f), u(.296f * side, 0, 0), v(.354f * side, .836f, 0),
                    bevel(0, .026f, .036f);
                panel(a, a + u, a + u + bevel, a + bevel, gunmetal);
                panel(a + bevel, a + bevel + u, a + u + v + bevel, a + v + bevel, red);
                panel(a + bevel + u, a + u, a + u + v, a + u + v + bevel, gunmetal);
                panel(a + bevel, a, a + v, a + v + bevel, cast);
                panel(a + v, a + u + v, a + u + v + bevel, a + v + bevel, cast);
            }
            for (float y0 : {.29f, .92f}) {
                vec3 p(2.346f * side, y + y0, 3.776f);
                rod(p, p + vec3(0, 0, .026f), .048f, .045f, cast, 6);
                rod(p + vec3(0, 0, .023f), p + vec3(0, 0, .030f), .025f, .022f, black, 6);
            }
        }
        for (float side : {-1.f, 1.f})
            clevis(side, y);
        grip(y);
    }
    void build(Mesh &mesh, int steps) {
        float bottom = Craft::bottom(steps);
        container(bottom);
        // Cover the baked corrugations on the aft face. The mounting frame
        // keys into the deck and continues down to the load's bottom sill.
        box({0, bottom * .5f - .019f, 3.697f}, {6.34f, -bottom - .062f, .166f}, black);
        for (float s : {-1.f, 1.f}) {
            box({s * 2.831f, bottom * .5f, 3.787f}, {.54f, -bottom - .024f, .027f}, red);
            box({s * 3.114f, bottom * .5f, 3.807f}, {.11f, -bottom - .013f, .062f}, black);
            for (float y : {-.159f, bottom + .159f}) {
                box({s * 2.96f, y, 3.823f}, {.418f, .309f, .111f}, black);
                rod({s * 2.96f, y, 3.865f}, {s * 2.96f, y, 3.892f}, .118f, .118f, cast, 12);
                rod({s * 2.96f, y, 3.889f}, {s * 2.96f, y, 3.899f}, .079f, .079f, black, 12);
            }
        }
        box({0, Craft::rungY(0) - .107f, 3.721f}, {5.56f, .214f, .16f}, signal);
        box({0, -.032f, 3.805f}, {5.40f, .065f, .013f}, paper);
        box({0, bottom + .114f, 3.789f}, {5.684f, .228f, .023f}, black);
        for (int i = -8; i <= 8; i++) {
            vec3 p(i * .294f - .126f, bottom + .005f, 3.81f), u(.142f, 0, 0), v(.12f, .217f, 0);
            panel(p, p + u, p + v + u, p + v, signal);
        }
        for (int i = 1; i <= steps; i++)
            step(Craft::rungY(i));
        flush(mesh);
    }
};
} // namespace

void drawClimbRails(Renderer &renderer, const Craft &d) {
    if (!d.heli() || d.climb < 1 || d.climb > 3)
        return;
    static Mesh loads[3];
    Mesh &m = loads[d.climb - 1];
    if (!m.n)
        SlingLoad{}.build(m, d.climb);
    renderer.draw(m, d.pose.model());
}
