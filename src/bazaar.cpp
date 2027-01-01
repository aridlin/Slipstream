#include "bazaar.hpp"
#include "arsenal.hpp"
#include "itemgeometry.hpp"
#include "items.hpp"

namespace {
using namespace market;
// A gun counter that folds into the freight rails. The same
// lettering and logo also appear on Pat's badge and the checkout shutters.
struct FloorMart : Sculpture {
    Mesh shell, stock, pat, helmet, arm, reader;
    static constexpr float spacing = .88f;
    static float slot(int i) { return -1.725f + spacing * (i - 1); }

    // Oblique, round-shouldered lettering in the station's enamel.
    void sign(vec3 c, const char *name, float height, Ink paint) {
        auto word = std::string(name);
        float start = -.45f * word.size() + .11f;
        for (char letter : word) {
            auto h = [&](float x, float y) {
                return c + height * vec3(start + x + .113f * (y - .5f), y - .5f, 0);
            };
            auto stroke = [&](float x, float y, float u, float v) {
                vec2 d = glm::normalize(vec2(v - y, x - u + .113f * (y - v))) * .102f;
                vec3 normal(d.x * height, d.y * height, 0);
                vec3 a = h(x, y), b = h(u, v);
                panel(a - normal, a + normal, b + normal, b - normal, paint);
            };
            auto arc = [&](float x, float y, float r, float a, float b) {
                auto p = [&](float t, float radius) { return h(x + cosf(t) * radius, y + sinf(t) * radius); };
                for (int i = 0; i < 10; ++i) {
                    float l = tau * (a + (b - a) * i / 10), m = tau * (a + (b - a) * (i + 1) / 10);
                    panel(p(l, r - .105f), p(m, r - .105f), p(m, r + .105f), p(l, r + .105f), paint);
                }
            };
            if (letter == 'O') {
                for (float x : {.06f, .62f})
                    stroke(x, .26f, x, .74f);
                arc(.34f, .72f, .28f, 0, .5f);
                arc(.34f, .28f, .28f, .5f, 1);
            } else if (letter == 'A') {
                stroke(.041f, -.08f, .30f, 1.08f);
                stroke(.64f, -.08f, .38f, 1.08f);
                stroke(.14f, .29f, .54f, .29f);
            } else if (letter == 'T') {
                stroke(-.05f, 1, .73f, 1);
                stroke(.34f, -.099f, .34f, 1);
            } else {
                stroke(.06f, -.1f, .06f, 1.1f);
                if (letter == 'M') {
                    stroke(.62f, -.1f, .62f, 1.1f);
                    stroke(.06f, 1.05f, .34f, .41f);
                    stroke(.62f, 1.05f, .34f, .41f);
                    stroke(.244f, .47f, .436f, .47f);
                } else if (letter == 'L') {
                    stroke(.06f, 0, .675f, 0);
                } else if (letter == 'F') {
                    stroke(.06f, 1, .69f, 1);
                    stroke(.06f, .51f, .57f, .51f);
                } else {
                    stroke(.06f, 1, .386f, 1);
                    arc(.36f, .74f, .26f, -.25f, .25f);
                    stroke(.06f, .48f, .386f, .48f);
                    if (letter == 'R')
                        stroke(.39f, .48f, .65f, -.071f);
                }
            }
            start += .9f;
        }
    }

    // Winged shopping trolley, including the two trailing axle lights.
    void mark(vec3 c, float s, Ink k) {
        auto v = [&](float x, float y) { return c + s * vec3(x, y, 0); };
        panel(v(-.53f, .36f), v(.65f, .36f), v(.39f, -.21f), v(-.29f, -.21f), k);
        panel(v(-.47f, .37f), v(-.69f, .56f), v(-.87f, .56f), v(-.57f, .31f), k);
        for (float x : {-.21f, .31f})
            rod(v(x, -.417f) - vec3(0, 0, .01f * s), v(x, -.417f), s * .12f, s * .12f, k, 12);
        for (float d : {-1.f, 1.f})
            for (int i = 0; i < 3; i++) {
                float y = .29f - i * .183f, x = .67f - i * .07f, end = x + .74f - i * .163f;
                panel(v(x * d, y), v(end * d, y + .12f), v((end - .12f) * d, y - .03f),
                      v((x - .04f) * d, y - .13f), k);
            }
    }

    void station() {
        // Broad enamel lightbox with a suspended rail at either end.
        vec3 face(-1.61f, 2.95f, -2.31f);
        box(face, {3.99f, .87f, .32f}, soot);
        box(face + vec3(0, 0, .16f), {3.88f, .76f, .048f}, 2);
        box(face + vec3(0, 0, .187f), {3.81f, .69f, .028f}, 3);
        sign(face + vec3(.366f, 0, .21f), "FLOORMART", .354f, 0);
        mark(face + vec3(-1.50f, 0, .21f), .276f, 2);
        for (float side : {-1.f, 1.f}) {
            float x = face.x + 1.6f * side;
            rod({x, 3.37f, -2.31f}, {x, 4.21f, -2.31f}, .036f, .036f, soot);
            box({x, 3.52f, -2.31f}, {.16f, .16f, .2f}, 2);
            x = 3.63f * side;
            box({x, 1.91f, -2.86f}, {.18f, 3.82f, .16f}, soot);
            box({x, 1.92f, -2.77f}, {.11f, 3.82f, .05f}, 2);
            for (int i = 0; i < 8; i++)
                box({x, .32f + .4f * i, -2.739f}, {.038f, .19f, .021f}, 0);
        }
        // Three recessed product cradles and an enamel service counter.
        box({0, .566f, -2.26f}, {6.96f, 1.116f, .81f}, Ink(1.95f, .30f));
        box({0, .53f, -1.84f}, {6.91f, .624f, .04f}, 3);
        box({0, .977f, -1.827f}, {6.99f, .124f, .076f}, 0);
        box({0, 1.093f, -2.26f}, {7.045f, .157f, .967f}, Ink(.25f, .44f));
        box({0, .153f, -1.8f}, {6.96f, .065f, .119f}, 0);
        box({0, 1.178f, -2.26f}, {7, .023f, .914f}, 3);
        for (float i : {-3.f, -1.f, 1.f, 3.f})
            box({slot(1) + i * spacing * .5f, .526f, -1.805f}, {.021f, .609f, .04f}, 1);
        for (int i = 0; i < 3; i++) {
            float x = slot(i);
            box({x, 1.224f, -2.035f}, {.83f, .059f, .37f}, 0);
            box({x, 1.258f, -2.035f}, {.76f, .019f, .3f}, 2);
            for (float s : {-1.f, 1.f}) {
                float u = x + s * .188f;
                box({u, 1.303f, -2.012f}, {.058f, .086f, .16f}, 0);
            }
            mark({x, .608f, -1.807f}, .216f, 2);
            for (int j = 0; j < 21; j++) {
                float w = .0075f * (1 + ((j * 7 + 3 * i) % 3));
                box({x + (j - 10) * .024f, .334f, -1.809f}, {w, .088f, .012f}, 0);
            }
        }
        for (float x : {.1f, 1.68f}) {
            for (int i = 0; i < 6; i++)
                box({x, .316f + .081f * i, -1.805f}, {.68f, .036f, .045f}, 0);
        }
        // Checkerboard tiles clipped to the hold and non-slip service markings.
        for (int i = 0; i < 14; i++)
            for (int j = 0; j < 7; j++) {
                vec3 c((i - 6.5f) * .51f, .049f, -1.48f + j * .51f);
                panel(c + vec3(-.25f, 0, -.25f), c + vec3(-.25f, 0, .25f), c + vec3(.25f, 0, .25f),
                      c + vec3(.25f, 0, -.25f), (i + j) % 2 ? 3 : 0);
            }
        for (float side : {-1.f, 1.f}) {
            float x = side * 2.85f;
            box({x, .054f, -.08f}, {.172f, .008f, 3.38f}, 2);
        }
        flush(shell);
    }

    void shelves() {
        // A stepped service portal frames the clerk. The side bays use
        // interchangeable shelves on slotted steel uprights.
        box({0, 1.8f, -5.20f}, {7.14f, 3.7f, .13f}, 1);
        vec3 iris(-2.089f, 1.951f, -4.91f);
        for (int i = 0; i < 5; i++) {
            float radius = 1.27f - .068f * i;
            vec3 c = iris + vec3(0, 0, .026f * i);
            int k = i == 0 || i == 3 ? 0 : i == 2 ? 2 : 3;
            rod(c - vec3(0, 0, .021f), c, radius, radius, k, 36);
            if (i == 2)
                for (int j = 0; j < 20; j++) {
                    vec3 d(sinf(tau * j / 20), cosf(tau * j / 20), 0);
                    vec3 a = c + d * (radius - .036f);
                    rod(a, a + vec3(0, 0, .01f), .017f, .017f, 0, 6);
                }
        }
        for (int bay = 0; bay < 4; bay++) {
            int nx = bay == 0 ? 1 : bay == 1 ? 2 : 3;
            float x0 = bay == 0 ? -3.43f : bay == 1 ? -.61f : bay == 2 ? .59f : 2.08f;
            float w = bay == 0 ? .58f : bay == 1 ? 1.12f : 1.44f;
            // The final two bays share a post where the uprights met.
            if (bay != 3)
                box({x0, 1.68f, -4.77f}, {.071f, 3.36f, .61f}, 0);
            if (bay == 2)
                box({2.055f, 1.68f, -4.77f}, {.121f, 3.36f, .61f}, 0);
            else
                box({x0 + w, 1.68f, -4.77f}, {.071f, 3.36f, .61f}, 0);
            for (int row = 0; row < 4; row++) {
                float y = .775f * row + .59f;
                box({x0 + .5f * w, y, -4.74f}, {w, .096f, .61f}, 0);
                box({x0 + .5f * w, y, -4.424f}, {w, .046f, .024f}, 3);
                float unit = w / nx;
                for (int i = 0; i < nx; i++) {
                    vec3 loc(x0 + unit * (i + .5f), y + .052f, -4.792f);
                    int n = (i + bay * 2 + row) % 3;
                    if (n == 0) {
                        for (float side : {-1.f, 1.f}) {
                            vec3 p = loc + vec3(side * .109f, 0, .023f);
                            loft(p,
                                 {{0, .088f, .088f},
                                  {.06f, .096f, .096f},
                                  {.42f, .096f, .096f},
                                  {.493f, .049f, .049f},
                                  {.55f, .054f, .054f},
                                  {.55f, 0, 0}},
                                 Ink(2, .52f), 8);
                            band(p, {.103f, .099f, .099f}, {.28f, .099f, .099f}, 3, 8);
                            band(p, {.35f, .099f, .099f}, {.395f, .099f, .099f}, 0, 8);
                        }
                    } else {
                        float h = n == 1 ? .543f : .417f;
                        vec3 p = loc + vec3(0, h * .5f, 0);
                        box(p, {unit - .081f, h, .44f}, Ink(n == 1 ? .65f : 2.21f, .54f, 5));
                        box(p + vec3(0, .15f, .224f), {unit - .07f, .082f, .025f}, 0);
                        box(p + vec3(0, -.045f, .224f), {unit * .53f, .137f, .023f}, 3);
                        mark(p + vec3(0, -.045f, .242f), .077f, 0);
                    }
                }
            }
        }
        // Counter scanner on its hinged mount, two stacks of nested baskets.
        vec3 scale(-2.973f, 1.19f, -2.16f);
        box(scale + vec3(0, .057f, 0), {.569f, .11f, .508f}, soot);
        rod(scale, scale + vec3(0, .605f, 0), .059f, .064f, brass);
        box(scale + vec3(0, .546f, 0), {.642f, .45f, .114f}, 0);
        box(scale + vec3(0, .546f, .067f), {.579f, .381f, .034f}, 2);
        mark(scale + vec3(0, .548f, .095f), .186f, 3);
        for (float x : {.415f, 1.383f}) {
            for (int j = 0; j < 3; j++) {
                vec3 p(x, 1.19f + .077f * j, -2.20f);
                box(p, {.664f, .034f, .475f}, 0);
                for (float s : {-1.f, 1.f}) {
                    box(p + vec3(0, .31f, .29f * s), {.824f, .049f, .052f}, 2);
                    box(p + vec3(.385f * s, .31f, 0), {.063f, .049f, .574f}, 2);
                    for (int i = -4; i <= 4; i++)
                        rod(p + vec3(i * .077f, 0, .228f * s), p + vec3(i * .094f, .31f, .289f * s), .02f,
                            .02f, 2, 4);
                }
            }
        }
        flush(stock);
    }

    // Pat wears the flight-line version of the service uniform. The
    // neck, ear protectors and boom turn together to follow the check-out.
    void associate() {
        loft({},
             {{.16f, .19f, .15f},
              {1.08f, .23f, .16f},
              {1.47f, .24f, .18f},
              {1.63f, .325f, .165f},
              {1.724f, .235f, .138f},
              {1.75f, .099f, .093f}},
             0, 16);
        rod({0, 1.68f, 0}, {0, 1.87f, 0}, .097f, .081f, skin);
        loft({}, {{1.56f, .201f, .198f}, {1.647f, .195f, .164f}, {1.676f, .099f, .116f}}, 3, 16);
        // Bib, reflective tape, garment facings and fasteners.
        panel({-.216f, 1.52f, .188f}, {.216f, 1.52f, .188f}, {.274f, 1.01f, .19f}, {-.274f, 1.01f, .19f}, 2);
        for (float x : {-1.f, 1.f}) {
            panel({x * .112f, 1.485f, .205f}, {x * .208f, 1.48f, .205f}, {x * .222f, 1.72f, .113f},
                  {x * .132f, 1.731f, .124f}, 2);
            panel({x * .141f, 1.49f, .211f}, {x * .163f, 1.49f, .211f}, {x * .179f, 1.73f, .124f},
                  {x * .158f, 1.73f, .124f}, 3);
            rod({x * .151f, 1.475f, .201f}, {x * .151f, 1.475f, .22f}, .018f, .018f, 0, 8);
        }
        box({0, 1.218f, .196f}, {.47f, .039f, .009f}, 3);
        box({-.057f, 1.387f, .203f}, {.237f, .13f, .017f}, 0);
        box({-.057f, 1.387f, .217f}, {.218f, .11f, .013f}, 3);
        sign({-.057f, 1.387f, .231f}, "PAT", .067f, 0);
        mark({.154f, 1.387f, .201f}, .06f, 0);
        flush(pat);

        // Hard shell, swept brim and raised centre rib over dark curls.
        loft({},
             {{-.116f, .065f, .081f, .059f},
              {-.077f, .129f, .115f, .047f},
              {.026f, .178f, .165f, .035f},
              {.164f, .198f, .171f, .011f},
              {.265f, .157f, .148f},
              {.312f, 0, 0}},
             skin, 18);
        for (float s : {-1.f, 1.f}) {
            oval({.139f * s, .024f, -.062f}, {.101f, .154f, .137f}, 0, 12);
            rod({.175f * s, .064f, .001f}, {.246f * s, .064f, .001f}, .104f, .114f, 0, 14);
            rod({.247f * s, .064f, .001f}, {.27f * s, .064f, .001f}, .088f, .07f, 2, 14);
            rod({.152f * s, .319f, 0}, {.227f * s, .083f, 0}, .019f, .017f, 0);
        }
        loft({},
             {{.158f, .228f, .224f},
              {.197f, .24f, .23f},
              {.299f, .218f, .213f},
              {.372f, .149f, .153f},
              {.391f, .064f, .088f},
              {.392f, 0, 0}},
             Ink(2, .36f), 24);
        loft({}, {{.157f, .251f, .296f, .061f}, {.18f, .255f, .301f, .061f}, {.194f, .23f, .242f, .021f}}, 2,
             24);
        band({}, {.146f, .242f, .294f, .063f}, {.16f, .255f, .302f, .061f}, 0, 24);
        oval({0, .333f, 0}, {.044f, .078f, .199f}, 2, 16);
        rod({0, .264f, .219f}, {0, .264f, .248f}, .064f, .06f, 0, 16);
        mark({0, .264f, .254f}, .043f, 3);

        // Rubber eyecups with big domed lenses, bridge and streak reflections.
        for (float s : {-1.f, 1.f}) {
            vec3 c(.107f * s, .052f, .192f);
            rod(c - vec3(0, 0, .06f), c + vec3(0, 0, .034f), .11f, .112f, 0, 20);
            rod(c + vec3(0, 0, .036f), c + vec3(0, 0, .055f), .096f, .092f, 2, 20);
            rod(c + vec3(0, 0, .056f), c + vec3(0, 0, .068f), .078f, .072f, 0, 20);
            for (int i = 0; i < 2; i++) {
                vec3 a = c + vec3(-.055f + .025f * i, -.023f - .015f * i, .072f);
                rod(a, a + vec3(.077f, .074f, 0), i ? .005f : .011f, i ? .005f : .011f, 3, 6);
            }
        }
        box({0, .072f, .22f}, {.05f, .042f, .043f}, 0);
        for (int i = 0; i < 8; i++) {
            auto smile = [](float x) {
                return vec3(.05f * x, -.075f + .022f * x * x, .173f - .018f * x * x);
            };
            rod(smile(i * .25f - 1), smile(i * .25f - .748f), .006f, .006f, 0, 6);
        }
        rod({.202f, .03f, .008f}, {.209f, -.073f, .155f}, .011f, .011f, 0);
        rod({.209f, -.073f, .155f}, {.116f, -.083f, .216f}, .011f, .011f, 0);
        oval({.105f, -.083f, .22f}, {.043f, .025f, .021f}, 0);
        flush(helmet);

        oval({}, {.108f, .121f, .116f}, 0);
        rod({0, 0, 0}, {0, -.319f, .053f}, .113f, .091f, 0);
        rod({0, -.18f, .028f}, {0, -.229f, .037f}, .109f, .106f, 2);
        oval({0, -.32f, .053f}, {.094f, .098f, .093f}, 0);
        rod({0, -.324f, .046f}, {0, -.409f, .351f}, .092f, .083f, Ink(2, .38f));
        rod({0, -.391f, .28f}, {0, -.403f, .338f}, .095f, .089f, 0);
        oval({0, -.414f, .407f}, {.089f, .081f, .112f}, 3);
        for (int i = 0; i < 4; i++)
            oval({i * .033f - .049f, -.443f, .465f}, {.023f, .038f, .049f}, 3, 8);
        flush(arm);

        // The hand-held barcode reader shares the moving forearm pivot.
        rod({0, -.473f, .43f}, {0, -.276f, .415f}, .034f, .038f, 0);
        box({0, -.258f, .431f}, {.169f, .132f, .206f}, 0);
        box({0, -.258f, .54f}, {.132f, .071f, .023f}, 3);
        box({0, -.258f, .557f}, {.111f, .032f, .012f}, 2);
        flush(reader);
    }

    FloorMart() {
        station();
        shelves();
        associate();
    }

    void draw(Renderer &r, const mat4 &base, float t, const Game &g) {
        r.draw(shell, base);
        r.draw(stock, base);
        auto pose = base * T({-1.541f, .262f, -2.942f}) * Y(.28f);
        r.draw(pat, pose);
        float scan = .5f + .5f * sinf(t * 1.41f);
        auto gaze = pose * T({0, 1.811f, 0}) * Y(.041f + .18f * scan) * X(.062f + .16f * scan);
        r.draw(helmet, gaze);
        for (float side : {-1.f, 1.f}) {
            mat4 hand = pose * T({side * .291f, 1.599f, 0}) * Z(.133f * side) * Y(-.33f * side);
            if (side > 0) {
                hand = hand * X(-.29f + .12f * scan) * Y(.5f * scan - .21f);
                r.draw(reader, hand);
            }
            r.draw(arm, hand);
        }
        // Show the actual incoming order on approach. At the final stop
        // the centre cradle holds the gun you are taking into flight 30.
        auto rack = g.run;
        if (!g.shop) {
            rack.reshuffles = 0;
            rack.restock();
        }
        for (int i = 0; i < 3; ++i) {
            int gun = rack.marketGun(i);
            if (rack.pendingGun || rack.stage == 29)
                gun = i == 1 ? (rack.pendingGun ? rack.pendingGun : rack.gun) : 0;
            if (gun <= 0)
                continue;
            mat4 stand = base * T({slot(i), 1.409f, -2.035f}) * Y(.31f) * Z(-.31f);
            drawMarketGun(r, gun, stand, .718f);
        }
    }
};

struct Bazaar : Sculpture {
    Mesh stall, goods, chandelier, trader, head, eyes, sleeve, glove, thigh, boot, hat;
    // A flat weave lives in its own plane so the same motifs work on floor and counter.
    void kilim(vec3 p, vec3 u, vec3 w, int nx, int ny, float step) {
        vec3 e = glm::cross(u, w) * .0024f;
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
                    gem(x + s * .222f * step, y, .155f * step, .069f * step, 8, 2);
                    gem(x, y + s * .222f * step, .069f * step, .155f * step, 8, 2);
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
            vec3 c = p + u * (i / 13.f - a - .13f) - w * (b + .18f);
            float len = .064f + .036f * cosf(.86f * i);
            if (w.y > 0)
                len = min(len, c.y - .147f); // clear the highest thread of the floor rug
            panel(c - u * .022f, c + u * .022f, c - w * len + u * .013f, c - w * len - u * .006f,
                  i % 4 ? 3 : 2);
        }
    }

    void tent() {
        kilim({-.15f, .12f, -.2f}, {1, 0, 0}, {0, 0, -1}, 7, 5, .86f);
        box({-1.785f, .064f, -3.22f}, {1.08f, .132f, .87f}, wood);
        // One continuous cap and lip span all three cabinets.
        box({-.075f, .99f, -2.36f}, {7.01f, .143f, 1}, wood);
        box({-.075f, .926f, -2.36f}, {7.03f, .023f, 1.016f}, 2);
        box({-.075f, 1.063f, -2.36f}, {6.984f, .015f, .977f}, 1);
        auto counter = [&](float x, float width, int n) {
            box({x, .51f, -2.36f}, {width, .96f, .86f}, hide);
            kilim({x, .57f, -1.919f}, {1, 0, 0}, {0, 1, 0}, n, 1, n == 4 ? .398f : .47f);
        };
        counter(-3.04f, 1, 1);
        counter(-1.48f, 2.01f, 4);
        counter(1.49f, 3.8f, 7);
        // The trays have a recessed well and a rim of turned brass.
        for (int i = 0; i < 3; i++) {
            vec3 p(-2.123f + .643f * i, 1.073f, -2.175f);
            loft(p,
                 {{0, .24f, .24f},
                  {.025f, .26f, .26f},
                  {.041f, .255f, .255f},
                  {.047f, .236f, .236f},
                  {.047f, .222f, .222f},
                  {.033f, .215f, .215f}},
                 brass, 24);
            rod(p + vec3(0, .01f, 0), p + vec3(0, .034f, 0), .218f, .218f, soot, 24);
        }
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
                panel(edge(s, 0), edge(f, 0), hem(f, .06f), hem(s, .06f), i % 2 ? 1 : 0);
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
        // The woven arch frames the merchant's silhouette.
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
        rod({0, 1.52f, 0}, {0, 1.713f, .024f}, .088f, .078f, skin);
        loft({},
             {{.89f, .219f, .151f},
              {1.31f, .247f, .17f},
              {1.5f, .292f, .189f},
              {1.594f, .257f, .138f},
              {1.646f, .105f, .088f}},
             Ink(.29f, .42f, 5), 16);
        panel({-.113f, 1.58f, .192f}, {.113f, 1.58f, .192f}, {.024f, 1.17f, .187f}, {-.018f, 1.17f, .187f},
              cotton);
        for (float s : {-1.f, 1.f}) {
            panel({s * .115f, 1.63f, .107f}, {s * .203f, 1.585f, .15f}, {s * .098f, 1.396f, .209f},
                  {s * .044f, 1.43f, .207f}, wood);
            panel({s * .045f, 1.43f, .214f}, {s * .157f, 1.48f, .19f}, {s * .02f, 1.162f, .199f},
                  {s * .015f, 1.27f, .198f}, brass);
        }
        for (int i = 0; i < 3; i++)
            oval({.001f, 1.23f - i * .068f, .19f}, {.014f, .014f, .012f}, brass);
        loft({}, {{1.56f, .079f, .19f}, {1.607f, .151f, .176f}, {1.675f, .133f, .117f}, {1.67f, .086f, .08f}},
             Ink(2, .5f));
        oval({-.066f, 1.577f, .174f}, {.065f, .052f, .05f}, wood);
        panel({-.083f, 1.583f, .204f}, {-.037f, 1.561f, .219f}, {-.16f, 1.334f, .221f},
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
            vec3 q = p + vec3(s * .157f, .393f, .246f);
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

void drawBazaar(Renderer &r, const Craft &carrier, float t, const Game &g) {
    // A long run can place the hold kilometres from the world origin.
    // Cancel its translation once, before projecting millimetre details
    // such as the weave, clothing and goggles. Retain the hull's rotation.
    vec3 origin = carrier.pose.p;
    mat4 base(carrier.pose.rot);
    vec3 feet = g.shop ? vec3(0, 200, 0) : g.p;
    auto view = [&](vec3 eye, vec3 foot) {
        glUniform3fv(glGetUniformLocation(r.prog, "camera"), 1, glm::value_ptr(eye));
        glUniform3fv(glGetUniformLocation(r.prog, "feet"), 1, glm::value_ptr(foot));
    };
    const bool far = glm::length(origin - r.eye) > 64.f;
    if (g.run.floormart()) {
        static FloorMart store;
        if (far) {
            r.draw(store.shell, carrier.pose.model());
            return;
        }
        view(r.eye - origin, feet - origin);
        store.draw(r, base, t, g);
        view(r.eye, feet);
        return;
    }
    static Bazaar shop;
    if (far) {
        r.draw(shop.stall, carrier.pose.model());
        return;
    }
    view(r.eye - origin, feet - origin);
    r.draw(shop.stall, base);
    r.draw(shop.goods, base);
    int index = 0;
    for (vec3 p : {vec3(-2.75f, 3.54f, -1.89f), vec3(-.47f, 3.63f, -2.52f), vec3(2.94f, 3.6f, -2.06f),
                   vec3(1.47f, 3.85f, -3.26f)}) {
        float phase = 1.94f * t + index++ * 1.72f;
        r.draw(shop.chandelier,
               base * T(p) * Z(.102f * sinf(phase)) * X(.08f * cosf(phase * .83f)) * Y(.245f * cosf(phase)));
    }

    // The feet stay planted. The gloves rest at the counter's far edge.
    mat4 stance = base * T({-1.785f, .142f, -3.16f}) * Y(.22f);
    mat4 chest = stance * T({0, .91f, 0}) * X(.104f) * T({0, -.91f, 0});
    r.draw(shop.trader, chest);
    mat4 head = chest * T({0, 1.682f, .037f}) * Y(.13f) * X(.058f);
    r.draw(shop.head, head);
    r.draw(shop.hat, head);
    if (fmodf(t + 1.91f, 4.87f) > .106f)
        r.draw(shop.eyes, head);
    for (float side : {-1.f, 1.f}) {
        mat4 leg = stance * T({side * .139f, .91f, 0}) * Y(.12f * side) * Z(side * .097f);
        r.draw(shop.thigh, leg);
        r.draw(shop.boot, leg * T({0, -.42f, 0}));
        mat4 shoulder = chest * T({side * .258f, 1.509f, 0});
        mat4 sleeve = Z(side * .32f) * X(-.37f - .19f * side);
        r.draw(shop.sleeve, shoulder * sleeve);
        vec3 elbow = mat3(sleeve) * vec3(0, -.33f, 0);
        mat4 cuff = shoulder * T(elbow) * Y(-side * .65f) * X(-1.08f - .12f * side);
        r.draw(shop.glove, cuff);
    }
    for (int i = 0; i < 3; i++) {
        int id = g.shop ? g.run.offers[i] : std::array<int, 3>{JumpJets, Rail, Booster}[i];
        if (id >= 0)
            drawMerchandise(r, id, base * T({-2.123f + .643f * i, 1.107f, -2.175f}) * Y(.29f), .451f);
    }
    view(r.eye, feet);
}
