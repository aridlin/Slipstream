#include "bazaar.hpp"

namespace {
constexpr float tau = 6.283185307f;
struct Ink {
    float tone, shade, pattern;
    constexpr Ink(float tone, float shade = 0, float pattern = 3)
        : tone(tone), shade(shade), pattern(pattern) {}
};
constexpr Ink soot(0), chalk(3), brass(2.2f, .74f, 5), wood(1.05f, .4f), hide(.47f, .3f, 4),
    cotton(2.95f, .6f, 5), skin(2.95f, .79f, 5);

struct Bazaar {
    Mesh stall, goods, chandelier, trader, head, eyes, sleeve, glove, thigh, boot, hat, shadow;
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
    // A flat weave lives in its own plane so the same motifs work on floor and counter.
    void kilim(vec3 p, vec3 u, vec3 w, int nx, int ny, float step) {
        vec3 e = glm::cross(u, w) * .0018f;
        float a = nx * step * .5f, b = ny * step * .5f;
        auto fill = [&](float x, float y, float dx, float dy, int layer, Ink k) {
            vec3 c = p + u * x + w * y + e * float(layer);
            panel(c - u * dx - w * dy, c + u * dx - w * dy, c + u * dx + w * dy, c - u * dx + w * dy, k);
        };
        auto gem = [&](float x, float y, float dx, float dy, int layer, Ink k) {
            vec3 c = p + u * x + w * y + e * float(layer);
            panel(c - u * dx, c + w * dy, c + u * dx, c - w * dy, k);
        };
        fill(0, 0, a + .18f, b + .18f, 0, 0);
        fill(0, 0, a + .148f, b + .148f, 1, 2);
        fill(0, 0, a + .126f, b + .126f, 2, 0);
        fill(0, 0, a + .04f, b + .04f, 3, 3);
        fill(0, 0, a + .023f, b + .023f, 4, 0);
        fill(0, 0, a, b, 5, 1);
        for (float s : {-1.f, 1.f}) {
            for (float i = -a; i < a + .03f; i += .14f)
                gem(i, s * (b + .085f), .054f, .035f, 3, 3);
            for (float j = -b; j < b + .03f; j += .14f)
                gem(s * (a + .085f), j, .035f, .055f, 3, 2);
        }
        for (int i = 0; i < nx; i++)
            for (int j = 0; j < ny; j++) {
                float x = (i + .5f) * step - a, y = (j + .5f) * step - b;
                bool light = (i + j) % 2;
                gem(x, y, .49f * step, .49f * step, 6, light ? 3 : 2);
                gem(x, y, .405f * step, .405f * step, 7, 0);
                for (float s : {-1.f, 1.f}) {
                    gem(x + s * .18f * step, y, .18f * step, .076f * step, 8, 2);
                    gem(x, y + s * .18f * step, .076f * step, .18f * step, 8, 2);
                }
                gem(x, y, .19f * step, .19f * step, 9, light ? 2 : 3);
                gem(x, y, .095f * step, .095f * step, 10, 1);
                if (i && j) {
                    gem(x - step * .5f, y - step * .5f, step * .26f, step * .26f, 7, 0);
                    gem(x - step * .5f, y - step * .5f, step * .17f, step * .17f, 8, light ? 2 : 3);
                    gem(x - step * .5f, y - step * .5f, step * .07f, step * .07f, 9, 0);
                }
            }
        for (int i = 0; i < (a + .14f) * 26; i++) {
            vec3 c = p + u * (i / 13.f - a - .13f) - w * (b + .17f);
            float len = .064f + .036f * cosf(.86f * i);
            panel(c - u * .022f, c + u * .022f, c - w * len + u * .013f, c - w * len - u * .006f,
                  i % 4 ? 3 : 2);
        }
    }

    void tent() {
        kilim({-.15f, .12f, -.2f}, {1, 0, 0}, {0, 0, -1}, 7, 5, .86f);
        auto counter = [&](float x, float width, int n) {
            box({x, .51f, -2.36f}, {width, .96f, .86f}, hide);
            box({x, .99f, -2.36f}, {width + .08f, .143f, 1}, wood);
            box({x, .926f, -2.36f}, {width + .1f, .023f, 1.016f}, 2);
            box({x, 1.063f, -2.36f}, {width + .054f, .015f, .977f}, 1);
            kilim({x, .541f, -1.92f}, {1, 0, 0}, {0, 1, 0}, n, 1, .47f);
        };
        counter(-3.04f, 1, 1);
        counter(1.49f, 3.8f, 7);
        rod({-1.55f, .15f, -2.34f}, {-1.55f, .35f, -2.34f}, .935f, .94f, wood, 32);
        rod({-1.55f, .294f, -2.34f}, {-1.55f, .335f, -2.34f}, .947f, .947f, 2, 32);
        rod({-1.55f, .352f, -2.34f}, {-1.55f, .363f, -2.34f}, .862f, .862f, 0, 32);
        rod({-1.55f, .365f, -2.34f}, {-1.55f, .372f, -2.34f}, .743f, .743f, 2, 32);
        for (float side : {-1.f, 1.f}) {
            rod({side * 3.59f, 0, -2}, {side * 3.59f, 4.23f, -2}, .061f, .047f, wood);
            for (float y : {.34f, 1.3f, 3.2f, 4.1f})
                rod({side * 3.59f, y, -2}, {side * 3.59f, y + .09f, -2}, .081f, .082f, brass);
        }
        // Curved striped sailcloth, scalloped valance and woven fringe.
        for (int i = 0; i < 14; i++) {
            float x = -3.71f + .53f * i;
            auto edge = [&](float s, float t) {
                return vec3(x + .53f * s,
                            3.68f + .38f * t - .24f * sinf(t * tau * .5f) - .09f * sinf(s * tau * .5f),
                            -1.77f - t * 3.9f);
            };
            for (int j = 0; j < 8; j++) {
                float s = j * .125f, f = s + .125f;
                Ink fabric(i % 2 ? 2.f : 1.f, .22f, 4);
                for (int l = 0; l < 7; l++) {
                    float y = l / 7.f, z = (l + 1) / 7.f;
                    panel(edge(s, y), edge(f, y), edge(f, z), edge(s, z), fabric);
                }
                auto hem = [&](float q, float h) {
                    return edge(q, 0) +
                           vec3(0, h - .23f - .092f * sinf(q * tau * .5f), .048f * sinf(q * tau * .5f));
                };
                panel(edge(s, 0), edge(f, 0), hem(f, 0), hem(s, 0), i % 2 ? 1 : 0);
                panel(hem(s, .06f), hem(f, .06f), hem(f, 0), hem(s, 0), 3);
                panel(hem(s, 0), hem(f, 0), hem(f, -.03f), hem(s, -.03f), 2);
            }
            vec3 knot = edge(.5f, 0) - vec3(0, .35f, -.05f);
            rod(knot, knot - vec3(0, .08f, 0), .026f, .018f, brass, 6);
            rod(knot - vec3(0, .08f, 0), knot - vec3(0, .23f, 0), .017f, .048f, i % 2 ? 3 : 2, 6);
        }
        // Rear cloth and pleated side drapes frame a sunburst woven into the shop wall.
        box({0, 2.1f, -5.75f}, {7.8f, 4.25f, .07f}, 0);
        for (int i = 0; i < 80; i++) {
            float x = -4 + i * .1f;
            auto curtain = [](float x, float y) {
                return vec3(x, y, -5.59f + .091f * sinf(19 * x + .55f * y));
            };
            for (int j = 0; j < 4; j++)
                panel(curtain(x, j), curtain(x + .1f, j), curtain(x + .1f, j + 1), curtain(x, j + 1),
                      Ink(.72f, .41f, 4));
        }
        const vec3 origin(-2.43f, 2.265f, -4.59f);
        // A bright woven arch keeps the dark costume readable through each kick.
        for (int i = 0; i < 5; i++) {
            float r = 1.39f - .044f * i, z = origin.z - .063f + .01f * i;
            Ink k(i == 0 ? 0 : i == 1 ? 3 : i == 2 ? 1 : i == 3 ? 0 : 2);
            vec3 c(origin.x, origin.y, z);
            panel({c.x - r, 0, z}, {c.x + r, 0, z}, {c.x + r, c.y, z}, {c.x - r, c.y, z}, k);
            for (int j = 0; j < 20; j++) {
                auto arch = [&](int a) { return c + r * vec3(cosf(a * tau / 40), sinf(a * tau / 40), 0); };
                tri(c, arch(j), arch(j + 1), k);
            }
        }
        auto sun = [&](float i, float radius, float z) {
            return origin + vec3(radius * sinf(i * tau / 32), radius * cosf(i * tau / 32), z);
        };
        for (int i = 0; i < 32; i++) {
            tri(sun(i, .79f, 0), sun(i + .5f, i % 2 ? 1.05f : 1.21f, 0), sun(i + 1, .79f, 0), 3);
            tri(origin, sun(i, .731f, 0), sun(i + 1, .731f, 0), 3);
            panel(sun(i, .74f, 0), sun(i, .77f, 0), sun(i + 1, .77f, 0), sun(i + 1, .74f, 0), 1);
        }
    }
    void portrait() {
        // Head coordinates are relative to the neck pivot, looking along +Z.
        loft({},
             {{-.012f, .026f, .027f, .08f},
              {.012f, .082f, .08f, .055f},
              {.078f, .126f, .113f, .018f},
              {.157f, .144f, .137f, .005f},
              {.212f, .143f, .136f},
              {.293f, .129f, .11f},
              {.337f, .068f, .078f},
              {.345f, 0, 0}},
             Ink(3, .075f), 20);
        for (float s : {-1.f, 1.f}) {
            oval({s * .141f, .127f, .006f}, {.024f, .046f, .024f}, skin);
            oval({s * .148f, .131f, .023f}, {.013f, .024f, .008f}, wood);
            rod({s * .021f, .194f, .14f}, {s * .078f, .205f, .121f}, .011f, .013f, soot);
            rod({s * .078f, .205f, .121f}, {s * .11f, .195f, .092f}, .013f, .004f, soot);
            rod({s * .036f, .137f, .14f}, {s * .083f, .136f, .12f}, .003f, .002f, wood, 5);
            // Temple curls above and behind each ear.
            for (int i = 0; i < 5; i++) {
                float a = i * .44f + .88f;
                oval({s * .121f * sinf(a), .228f + .046f * cosf(a), .126f * cosf(a)}, {.047f, .077f, .044f},
                     soot);
            }
            rod({s * .137f, .217f, .042f}, {s * .131f, .112f, .054f}, .023f, .009f, soot);
        }
        loft({},
             {{.091f, .016f, .007f, .139f},
              {.11f, .025f, .023f, .15f},
              {.127f, .015f, .024f, .146f},
              {.189f, .01f, .009f, .136f}},
             Ink(3, .195f), 8);
        for (float s : {-1.f, 1.f}) {
            rod({0, .057f, .142f}, {s * .036f, .06f, .135f}, .005f, .005f, soot, 5);
            rod({s * .036f, .06f, .135f}, {s * .056f, .068f, .123f}, .005f, .002f, soot, 5);
        }
        rod({-.024f, .042f, .138f}, {.024f, .042f, .138f}, .004f, .003f, wood, 6);
        for (int i = 0; i < 7; i++) {
            float x = (i - 3) * .035f;
            oval({x, .291f + .026f * sinf(i * .92f), .103f - .031f * abs(i - 3)}, {.057f, .051f, .048f},
                 Ink(.135f, .16f, 1));
        }
        loft({},
             {{-.084f, .064f, .084f, .061f},
              {-.006f, .117f, .124f, .03f},
              {.032f, .133f, .135f, .008f},
              {.086f, .138f, .105f}},
             soot, 16);
        flush(head);
        // The tall, swept hat doubles as a rack for a pair of flying goggles.
        rod({0, .255f, 0}, {0, .286f, 0}, .353f, .349f, soot, 28);
        rod({0, .28f, 0}, {0, .519f, 0}, .194f, .213f, soot, 22);
        rod({0, .293f, 0}, {0, .365f, 0}, .201f, .206f, 2, 22);
        rod({0, .511f, 0}, {0, .526f, 0}, .218f, .215f, hide, 22);
        for (float s : {-1.f, 1.f}) {
            vec3 c(s * .085f, .361f, .175f);
            rod(c, c + vec3(0, 0, .048f), .078f, .074f, brass, 14);
            rod(c + vec3(0, 0, .049f), c + vec3(0, 0, .055f), .061f, .061f, soot, 14);
            rod(c + vec3(-.029f, .007f, .058f), c + vec3(-.004f, .035f, .058f), .008f, .009f, 3);
        }
        flush(hat);
        for (float s : {-1.f, 1.f}) {
            oval({s * .064f, .155f, .129f}, {.018f, .024f, .018f}, soot);
        }
        flush(eyes);
    }
    void merchant() {
        // Torso, sheepskin vest, shirt, scarf, brass clasps.
        rod({0, 1.52f, 0}, {0, 1.81f, .024f}, .103f, .085f, skin);
        loft({},
             {{.89f, .219f, .151f},
              {1.31f, .247f, .17f},
              {1.5f, .292f, .189f},
              {1.594f, .257f, .138f},
              {1.646f, .105f, .088f}},
             Ink(.29f, .42f, 5), 16);
        panel({-.113f, 1.58f, .17f}, {.113f, 1.58f, .17f}, {.024f, 1.17f, .183f}, {-.018f, 1.17f, .183f},
              cotton);
        for (float s : {-1.f, 1.f}) {
            panel({s * .115f, 1.63f, .107f}, {s * .203f, 1.585f, .15f}, {s * .098f, 1.396f, .197f},
                  {s * .044f, 1.43f, .207f}, wood);
            panel({s * .045f, 1.43f, .205f}, {s * .157f, 1.48f, .19f}, {s * .02f, 1.162f, .193f},
                  {s * .015f, 1.27f, .198f}, brass);
        }
        for (int i = 0; i < 3; i++)
            oval({.001f, 1.23f - i * .068f, .19f}, {.014f, .014f, .012f}, brass);
        loft({}, {{1.56f, .079f, .19f}, {1.607f, .151f, .176f}, {1.675f, .133f, .117f}, {1.67f, .086f, .08f}},
             Ink(2, .5f));
        oval({-.066f, 1.577f, .174f}, {.065f, .052f, .05f}, wood);
        panel({-.083f, 1.583f, .204f}, {-.037f, 1.561f, .219f}, {-.16f, 1.334f, .207f},
              {-.207f, 1.385f, .194f}, 2);
        band({}, {.98f, .244f, .179f}, {1.07f, .241f, .172f}, 2);
        box({0, 1.024f, .18f}, {.132f, .083f, .028f}, brass);
        flush(trader);
        // All limbs are rigged along local -Y, with the origin at the proximal joint.
        oval({}, {.117f, .108f, .118f}, soot);
        rod({}, {0, -.331f, 0}, .111f, .091f, soot);
        rod({0, -.105f, 0}, {0, -.124f, 0}, .114f, .113f, 2);
        oval({0, -.33f, 0}, {.093f, .092f, .094f}, soot);
        flush(sleeve);
        rod({}, {0, -.246f, 0}, .094f, .09f, soot);
        rod({0, -.212f, 0}, {0, -.291f, 0}, .099f, .095f, 2);
        rod({0, -.293f, 0}, {0, -.322f, 0}, .084f, .087f, 3);
        oval({0, -.364f, 0}, {.073f, .085f, .066f}, cotton);
        for (int i = 0; i < 4; i++)
            oval({i * .032f - .048f, -.396f, .025f}, {.022f, .041f, .043f}, chalk, 8);
        flush(glove);
        rod({}, {0, -.419f, 0}, .126f, .098f, soot);
        oval({0, -.42f, 0}, {.099f, .096f, .098f}, soot);
        flush(thigh);
        rod({}, {0, -.39f, 0}, .098f, .079f, hide);
        rod({0, -.196f, 0}, {0, -.42f, 0}, .114f, .093f, soot);
        rod({0, -.19f, 0}, {0, -.218f, 0}, .116f, .116f, 2);
        loft({},
             {{-.498f, .105f, .191f, .098f},
              {-.458f, .109f, .196f, .096f},
              {-.392f, .097f, .18f, .085f},
              {-.351f, .074f, .085f}},
             soot);
        oval({0, -.416f, .211f}, {.097f, .063f, .11f}, Ink(.22f, .33f, 5));
        box({0, -.482f, .094f}, {.209f, .037f, .381f}, wood);
        flush(boot);
        rod({0, 0, 0}, {0, .001f, 0}, .36f, .36f, Ink(.67f, 0, 5), 18);
        flush(shadow);
        portrait();
    }
    void fittings() {
        // Navigation lamps rebuilt from enamel and glass.
        rod({}, {0, -.7f, 0}, .011f, .011f, soot);
        loft({},
             {{-.72f, .158f, .158f}, {-.66f, .156f, .156f}, {-.606f, .068f, .068f}, {-.568f, .021f, .021f}},
             brass, 10);
        loft({}, {{-1.153f, .142f, .142f}, {-1.025f, .221f, .221f}, {-.723f, .148f, .148f}}, 3, 10);
        for (int i = 0; i < 10; i++) {
            vec3 u(sinf(tau * i / 10), 0, cosf(tau * i / 10));
            vec3 a = u * .149f - vec3(0, .71f, 0), b = u * .223f - vec3(0, 1.025f, 0),
                 c = u * .142f - vec3(0, 1.155f, 0);
            rod(a, b, .012f, .014f, soot, 5);
            rod(b, c, .015f, .011f, soot, 5);
            oval(b, {.021f, .026f, .022f}, 2, 6);
        }
        loft({},
             {{-1.284f, .026f, .026f},
              {-1.2f, .104f, .104f},
              {-1.152f, .149f, .149f},
              {-1.125f, .168f, .168f}},
             brass, 10);
        rod({0, -1.265f, 0}, {0, -1.47f, 0}, .015f, .051f, 2);
        flush(chandelier);
        // Fitted flight helmet and brass goggles.
        vec3 p(-2.976f, 1.07f, -2.36f);
        loft(p, {{0, .274f, .244f}, {.047f, .27f, .243f}, {.11f, .141f, .127f}, {.25f, .117f, .104f}}, brass);
        loft(p,
             {{.157f, .306f, .258f},
              {.406f, .354f, .32f},
              {.59f, .301f, .27f},
              {.692f, .197f, .19f},
              {.741f, 0, 0}},
             cotton, 20);
        for (float s : {-1.f, 1.f}) {
            vec3 q = p + vec3(s * .142f, .393f, .246f);
            rod(q, q + vec3(0, 0, .088f), .16f, .153f, brass, 16);
            rod(q + vec3(0, 0, .089f), q + vec3(0, 0, .108f), .122f, .129f, soot, 16);
            rod(q + vec3(-.064f, -.015f, .112f), q + vec3(.029f, .072f, .112f), .013f, .013f, 3);
            rod(p + vec3(.28f * s, .366f, 0), p + vec3(.376f * s, .366f, 0), .145f, .114f, wood, 12);
        }
        // Paired afterburner cartridges and their rack.
        for (int i = 0; i < 2; i++) {
            vec3 q(-.159f + .326f * i, 1.071f, -2.21f - .13f * i);
            loft(q,
                 {{0, .126f, .126f},
                  {.062f, .144f, .144f},
                  {.301f, .144f, .144f},
                  {.342f, .097f, .097f},
                  {.49f, .107f, .107f},
                  {.57f, .039f, .039f},
                  {.57f, 0, 0}},
                 brass);
            band(q, {.089f, .15f, .15f}, {.278f, .15f, .15f}, 0);
            for (float s : {-1.f, 1.f}) {
                panel(q + vec3(0, .173f, .156f), q + vec3(0, .247f, .156f), q + vec3(.09f * s, .188f, .14f),
                      q + vec3(.09f * s, .12f, .14f), 2);
            }
            rod(q + vec3(0, .347f, 0), q + vec3(0, .427f, 0), .112f, .116f, 3, 12);
        }
        for (int i = 0; i < 5; i++) {
            vec3 q(1.7f, 1.129f + i * .117f, -2.353f + .021f * sinf(i));
            box(q, {1.27f + .076f * cosf(i), .113f, .732f}, Ink(i % 3 + 1, .32f));
            for (float s : {-1.f, 1.f})
                box(q + vec3(.44f * s, 0, 0), {.068f, .116f, .747f}, soot);
        }
        // Shelved cargo and rolls of sailcloth.
        for (int i = 0; i < 3; i++) {
            float y = .87f + .757f * i;
            box({1.455f, y, -4.864f}, {4.25f, .09f, .64f}, wood);
            for (int j = 0; j < 7; j++) {
                float x = -.374f + .584f * j;
                vec3 q(x, y + .05f, -4.825f);
                if ((j + 2 * i) % 3) {
                    float h = .41f + .16f * sinf(i * 4 + j);
                    box(q + vec3(0, h / 2, 0), {.524f, h, .483f}, Ink(1.35f, .48f));
                    for (float s : {-1.f, 1.f})
                        box(q + vec3(.177f * s, h / 2, 0), {.045f, h + .01f, .499f}, hide);
                    box(q + vec3(0, h * .53f, .248f), {.19f, .091f, .016f}, 2);
                } else {
                    loft(q,
                         {{0, .164f, .164f},
                          {.201f, .208f, .208f},
                          {.325f, .093f, .093f},
                          {.361f, .107f, .107f}},
                         cotton, 10);
                    rod(q + vec3(0, .36f, 0), q + vec3(0, .408f, 0), .121f, .128f, brass);
                }
            }
        }
        for (float s : {-1.f, 1.f})
            for (int i = 0; i < 4; i++) {
                vec3 q(s * (3.86f - .218f * i), 0, -3.93f + .13f * sinf(i));
                vec3 d(s * .12f, 1.89f + .27f * cosf(4 * i), .08f);
                rod(q, q + d, .15f, .152f, Ink(1 + i % 3, .29f, 1), 12);
                for (float h : {.68f, .89f, .966f})
                    rod(q + d * h, q + d * (h + .034f), .155f, .156f, h < .7f ? 1 : 0, 12);
            }
        flush(goods);
    }
    Bazaar() {
        tent();
        flush(stall);
        fittings();
        merchant();
    }
};
} // namespace

void drawBazaar(Renderer &r, const Craft &carrier, float t) {
    static Bazaar shop;
    mat4 base = carrier.pose.model();
    r.draw(shop.stall, base);
    if (glm::length(carrier.pose.p - r.eye) > 64.f)
        return;
    r.draw(shop.goods, base);
    int index = 0;
    for (vec3 p : {vec3(-2.75f, 3.54f, -1.89f), vec3(-.47f, 3.63f, -2.52f), vec3(2.94f, 3.6f, -2.06f),
                   vec3(1.47f, 3.85f, -3.26f)}) {
        float phase = 1.94f * t + index++ * 1.72f;
        r.draw(shop.chandelier,
               base * T(p) * Z(.102f * sinf(phase)) * X(.08f * cosf(phase * .83f)) * Y(.245f * cosf(phase)));
    }

    // Alternating kicks, a heel bounce on the supporting foot and a flourish every fourth beat.
    const float beat = t * tau * .8f + tau * .25f, step = sinf(beat), hop = step * step;
    const float flourish = ease((sinf(.5f * beat + .25f) - .57f) * 2.1f);
    mat4 dance =
        base * T({-1.55f + .119f * step, .375f + .087f * hop, -2.38f}) * Y(.354f + .235f * cosf(beat));
    r.draw(shop.shadow,
           base * T({-1.55f + .119f * step, .375f, -2.36f}) * glm::scale(mat4(1), vec3(1.f, .9f, .61f)));
    mat4 hips = dance * T({0, .91f, 0});
    mat4 chest = hips * Z(-step * .104f) * X(-.103f * hop) * T({0, -.91f, 0});
    r.draw(shop.trader, chest);
    mat4 head = chest * T({0, 1.682f, .037f}) * Y(-.161f * cosf(beat)) * Z(.163f * cosf(beat + .35f)) *
                X(.086f - .119f * cosf(2 * beat));
    r.draw(shop.head, head);
    r.draw(shop.hat, head * T({0, .028f * hop, 0}) * Z(.044f * sinf(2 * beat)));
    if (fmodf(t, 3.42f) > .112f)
        r.draw(shop.eyes, head);
    for (float side : {-1.f, 1.f}) {
        float kick = max(0.f, step * side);
        float bend = .157f + .311f * (1.f - hop) + .62f * kick;
        mat4 leg = hips * T({side * .139f, 0, 0}) * Y(side * .537f * kick) * Z(side * .067f) *
                   X(-.5f * bend - 1.15f * kick);
        r.draw(shop.thigh, leg);
        r.draw(shop.boot, leg * T({0, -.42f, 0}) * X(bend * (1.f - .7f * kick)));
        mat4 shoulder = chest * T({side * .258f, 1.509f, 0});
        mat4 sleeve = Z(side * (.36f + .25f * hop + .58f * flourish)) * X(-.49f - .23f * side * step);
        r.draw(shop.sleeve, shoulder * sleeve);
        vec3 elbow = mat3(sleeve) * vec3(0, -.33f, 0);
        mat4 cuff = shoulder * T(elbow) * Z(side * (-1.965f + .154f * side + 4.18f * flourish)) *
                    X(-.31f - .14f * side);
        r.draw(shop.glove, cuff);
    }
}
