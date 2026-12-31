#include "itemgeometry.hpp"

namespace {
struct Ytterbium : market::Sculpture {
    using Ink = market::Ink;
    static constexpr Ink ink{0}, bright{3}, signal{2}, lacquer{2.16f, .74f, 5}, steel{.68f, .57f, 5},
        enamel{2.88f, .54f, 5};
    Mesh cabinet, outer, inner, core, star;
    static constexpr vec3 hub{0, 1.66f, 0};

    // Machined rings with a flat face and a separate luminous inlay.
    void ring(float r, float width, float depth, Ink colour, float z = 0) {
        auto at = [&](int i, float radius, float t) {
            float a = market::tau * i / 64;
            return vec3(radius * cosf(a), radius * sinf(a), z + t);
        };
        for (int i = 0; i < 64; i++) {
            int j = i + 1;
            for (float q : {r, r - width})
                panel(at(i, q, depth), at(j, q, depth), at(j, q, -depth), at(i, q, -depth), steel);
            for (float t : {-depth, depth})
                panel(at(i, r, t), at(j, r, t), at(j, r - width, t), at(i, r - width, t), colour);
        }
    }

    void plate() {
        // Enamel identification plate with stroke lettering for the element.
        box({0, .907f, .222f}, {.504f, .203f, .044f}, ink);
        box({0, .907f, .249f}, {.476f, .179f, .022f}, bright);
        for (float s : {-1.f, 1.f})
            for (float y : {.846f, .967f})
                rod({s * .219f, y, .255f}, {s * .219f, y, .269f}, .011f, .008f, steel);
        auto line = [&](int x, int y, int u, int v) {
            auto p = [](int x, int y) { return vec3((x - 18) * .0102f, .852f + y * .0099f, .267f); };
            rod(p(x, y), p(u, v), .011f, .011f, ink);
        };
        line(0, 11, 4, 5);
        line(8, 11, 4, 5);
        line(4, 6, 4, 0);
        line(11, 12, 11, 0);
        line(11, 7, 16, 7);
        line(16, 7, 18, 5);
        line(18, 5, 18, 2);
        line(18, 2, 16, 0);
        line(16, 0, 11, 0);
        line(21, 11, 27, 11);
        line(27, 11, 23, 0);
        for (int i = 0; i < 16; ++i) {
            auto p = [](int j) {
                return vec3(.157f + .035f * cosf(market::tau * j / 16),
                            .907f + .055f * sinf(market::tau * j / 16), .267f);
            };
            rod(p(i), p(i + 1), .01f, .01f, ink);
        }
    }

    void stand() {
        // Shock-isolated pressure column, field-service canisters and guards.
        loft({}, {{.022f, .299f, .177f}, {.139f, .347f, .216f}, {.198f, .34f, .215f}, {.24f, .253f, .163f}},
             steel, 20);
        for (float y : {.237f, .49f, .755f, 1.04f}) {
            rod({0, y - .038f, 0}, {0, y + .021f, 0}, .259f, .251f, ink, 20);
            rod({0, y + .017f, 0}, {0, y + .035f, 0}, .253f, .244f, enamel, 20);
        }
        rod({0, .232f, 0}, {0, 1.135f, 0}, .221f, .202f, steel, 24);
        for (int i = 0; i < 14; i++) {
            float a = i * market::tau / 14;
            vec3 b(.212f * sinf(a), .281f, .212f * cosf(a));
            rod(b, b + vec3(0, .438f, 0), .017f, .012f, signal);
        }
        for (float s : {-1.f, 1.f}) {
            vec3 base(.292f * s, .25f, .043f);
            loft(base,
                 {{0, .061f, .063f},
                  {.06f, .091f, .091f},
                  {.666f, .091f, .091f},
                  {.732f, .044f, .044f},
                  {.748f, 0, 0}},
                 lacquer, 16);
            for (float y : {.112f, .433f, .614f}) {
                vec3 p = base + vec3(0, y, 0);
                rod(p, p + vec3(0, .069f, 0), .096f, .096f, ink, 16);
                rod(p + vec3(0, .038f, 0), p + vec3(0, .099f, 0), .098f, .096f, enamel, 16);
            }
            rod(base + vec3(0, .701f, 0), base + vec3(0, .827f, 0), .042f, .045f, steel);
            rod(base + vec3(0, .823f, 0), {s * .143f, 1.185f, 0}, .026f, .027f, bright);
            // Load-bearing forks run up to the lateral pivots.
            vec3 elbow(.435f * s, 1.382f, 0);
            rod({s * .126f, 1.04f, 0}, elbow, .061f, .036f, steel);
            rod(elbow, {s * .435f, 1.66f, 0}, .04f, .039f, steel);
            rod({s * .429f, 1.66f, 0}, {s * .476f, 1.66f, 0}, .071f, .054f, signal, 12);
            rod({s * .176f, .183f, 0}, {s * .378f, .131f, .19f}, .078f, .044f, ink);
        }
        plate();
        rod({0, 1.058f, 0}, {0, 1.21f, 0}, .233f, .137f, lacquer, 20);
        rod({0, 1.191f, 0}, {0, 1.31f, 0}, .151f, .095f, steel, 20);
    }

    Ytterbium() {
        // The clock dial shades the gimbals against either backdrop.
        rod({0, 0, -.485f}, {0, 0, -.438f}, .421f, .446f, steel, 48);
        rod({0, 0, -.439f}, {0, 0, -.431f}, .435f, .423f, ink, 48);
        ring(.445f, .053f, .048f, enamel);
        ring(.398f, .017f, .042f, signal);
        for (int i = 0; i < 60; i++) {
            float a = i * market::tau / 60;
            vec3 v(cosf(a), sinf(a), 0), front(0, 0, .052f);
            bool hour = i % 5 == 0;
            rod(front + v * (hour ? .396f : .421f), front + v * .439f, hour ? .009f : .004f,
                hour ? .009f : .004f, ink, 6);
        }
        for (float s : {-1.f, 1.f}) {
            rod({s * .428f, 0, 0}, {s * .345f, 0, 0}, .032f, .026f, signal);
            rod({s * .401f, 0, -.457f}, {s * .401f, 0, -.032f}, .032f, .033f, steel);
            rod({0, s * .412f, -.21f}, {0, s * .412f, 0}, .022f, .028f, ink);
        }
        for (auto &vertex : v)
            vertex.p += hub;
        stand();
        flush(cabinet);

        ring(.357f, .049f, .033f, lacquer);
        ring(.348f, .012f, .039f, bright);
        for (float s : {-1.f, 1.f}) {
            rod({0, s * .342f, 0}, {0, s * .238f, 0}, .034f, .028f, steel);
            rod({0, s * .33f, -.055f}, {0, s * .33f, .055f}, .037f, .037f, bright);
        }
        flush(outer);
        ring(.268f, .041f, .029f, bright);
        ring(.244f, .018f, .033f, signal);
        for (float s : {-1.f, 1.f})
            rod({s * .25f, 0, 0}, {s * .139f, 0, 0}, .021f, .017f, enamel);
        flush(inner);

        // Induction cage and a suspended bright cell.
        oval({}, {.114f, .114f, .114f}, bright, 20);
        ring(.167f, .024f, .023f, signal);
        ring(.147f, .014f, .02f, bright);
        for (int i = 0; i < 8; i++) {
            float a = market::tau * i / 8;
            vec3 n(cosf(a), sinf(a), 0);
            rod(n * .081f, n * .15f, .014f, .017f, signal);
        }
        flush(core);
        for (int i = 0; i < 8; ++i) {
            float a = i * market::tau / 8;
            vec3 n(cosf(a), sinf(a), 0), w(-sinf(a), cosf(a), 0);
            tri(-w * .035f, w * .035f, n * (i % 2 ? .13f : .215f), bright);
        }
        flush(star);
    }
};
} // namespace

void drawBeacon(Renderer &r, const Craft &d, float t) {
    if (glm::distance(r.eye, d.pose.p) > 78.f)
        return;
    static Ytterbium clock;
    // Keep the clock and the counter side by side even in a narrow hold view.
    const float narrow = ease((1.72f - r.w / float(std::max(1, r.h))) / .44f);
    const float scale = .94f - .17f * narrow;
    const float x = -1.342f + .191f * narrow;
    mat4 base = glm::scale(d.pose.model() * T({x, .022f * (1.f - scale), -.237f}) * Y(.59f), vec3(scale));
    r.draw(clock.cabinet, base);
    auto hub = base * T(Ytterbium::hub);
    auto first = hub * X(.69f + .45f * sinf(t * 1.77f));
    auto second = first * Y(2.27f * t);
    r.draw(clock.outer, first);
    r.draw(clock.inner, second);
    r.draw(clock.core, second * X(-3.17f * t));
    float size = .95f + .22f * sinf(4.5f * t);
    r.draw(clock.star, glm::scale(hub * T({0, 0, .126f}) * Z(.42f * t), vec3(size)));
}
