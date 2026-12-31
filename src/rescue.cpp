#include "rescue.hpp"
#include "items.hpp"
#include <initializer_list>

// The locker, supply pallet and signal tower are built in carrier space.
// Meshes are uploaded once. Hinges, lift tables, the signal lamp and the
// crew animate in local space as the aircraft banks.
namespace {
constexpr vec3 Xr{1, 0, 0}, Yr{0, 1, 0}, Zr{0, 0, 1};
constexpr vec3 dark{0, 3, 0}, steel{.28f, 4, .27f}, webbing{.64f, 3, .29f}, red{.95f, 4, .28f},
    canvas{1.28f, 1, .43f}, orange{1.96f, 4, .26f}, paint{2, 4, 0}, ivory{2.84f, 1, .31f}, white{3, 5, 0};
constexpr float tau = 6.2831853f;
struct Ring {
    float h, x, y;
    vec3 ink;
};
struct Cargo {
    std::vector<Vertex> vertices;
    void seal(Mesh &m) {
        m.upload(vertices.data(), vertices.size());
        vertices.clear();
    }
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 ink) {
        vec3 n = glm::cross(b - a, c - a);
        if (glm::dot(n, n) < 1e-14f)
            n = glm::cross(c - a, d - a);
        n = glm::normalize(n);
        for (auto p : {a, b, c, a, c, d})
            vertices.push_back({p, n, ink});
    }
    // Loft octagonal pressed metal shells or rounded profiles along an axis.
    void form(vec3 p, vec3 axis, std::initializer_list<Ring> rings, bool hard = false, int count = 20) {
        vec3 z = glm::normalize(axis), x = glm::normalize(glm::cross(abs(z.y) > .9f ? Zr : Yr, z)),
             y = glm::cross(z, x);
        if (hard)
            count = 8;
        for (int i = 0; i < count; i++) {
            auto unit = [&](int k) {
                constexpr vec2 corners[] = {{1, .81},   {.81, 1},   {-.81, 1}, {-1, .81},
                                            {-1, -.81}, {-.81, -1}, {.81, -1}, {1, -.81}};
                if (hard)
                    return corners[k % 8];
                return vec2(cosf(tau * k / count), sinf(tau * k / count));
            };
            vec2 a = unit(i), b = unit(i + 1);
            vec3 l{}, r{};
            for (auto &q : rings) {
                vec3 center = p + z * q.h;
                vec3 u = center + x * (a.x * q.x) + y * (a.y * q.y),
                     w = center + x * (b.x * q.x) + y * (b.y * q.y);
                if (&q != rings.begin())
                    quad(l, r, w, u, q.ink);
                l = u;
                r = w;
            }
        }
    }
    void box(vec3 p, vec3 size, vec3 ink) {
        auto h = size * .5f;
        form(p, Zr, {{-h.z, 0, 0, ink}, {-h.z, h.x, h.y, ink}, {h.z, h.x, h.y, ink}, {h.z, 0, 0, ink}}, true);
    }
    void post(vec3 a, vec3 b, float radius, vec3 ink, int n = 10) {
        float d = glm::length(b - a);
        form(a, b - a, {{0, 0, 0, ink}, {0, radius, radius, ink}, {d, radius, radius, ink}, {d, 0, 0, ink}},
             false, n);
    }
    void cross(vec3 p, float w, vec3 ink) {
        box(p, {w, w * .33f, .012f}, ink);
        box(p + Zr * .003f, {w * .33f, w, .012f}, ink);
    }
    void locker() {
        // Ribbed pressure wall and converging cable trays.
        box({0, 2.95f, -6.59f}, {6.77f, 5.86f, .08f}, steel);
        box({0, 2.76f, -6.51f}, {5.87f, 5.42f, .08f}, webbing);
        box({0, 2.76f, -6.45f}, {5.65f, 5.23f, .08f}, dark);
        for (float side : {-1.f, 1.f}) {
            for (int i = 0; i < 6; i++) {
                float z = -.82f - .99f * i;
                box({side * 3.93f, 2.94f, z}, {.13f, 5.88f, .094f}, steel);
                post({side * 3.91f, 4.52f, z}, {side * 2.18f, 6.01f, z}, .107f, dark);
                box({side * 3.85f, 3.83f, z}, {.13f, .77f, .103f}, white);
                for (float y : {.79f, 2.71f})
                    box({side * 3.87f, y, z}, {.105f, .125f, .263f}, ivory);
            }
            for (float y : {.79f, 2.71f}) {
                box({side * 3.96f, y, -3.63f}, {.16f, .18f, 6.10f}, dark);
                box({side * 3.87f, y, -3.63f}, {.04f, .035f, 6.10f}, red);
            }
            box({side * 2.96f, 2.79f, -6.36f}, {.14f, 5.31f, .13f}, orange);
            box({side * 2.55f, 2.73f, -6.34f}, {.054f, 5.16f, .15f}, ivory);
            for (int j = 0; j < 7; j++) {
                float x = side * 3.47f;
                box({x, .57f + j * .67f, -6.33f}, {.61f, .41f, .12f}, dark);
                for (int k = -1; k <= 1; k++)
                    box({x, .57f + j * .67f + k * .092f, -6.24f}, {.48f, .033f, .06f}, webbing);
            }
            for (int j = 0; j < 11; j++)
                box({side * 3.44f, .083f, -.79f - j * .53f}, {.28f, .064f, .23f}, j % 2 ? dark : ivory);
        }
        // A winged rescue diamond painted on the rear hatch.
        vec3 hub{-.77f, 3.54f, -6.37f};
        quad(hub - Yr * .91f, hub + Xr * .91f, hub + Yr * .91f, hub - Xr * .91f, paint);
        for (float s : {-1.f, 1.f})
            for (int k = 0; k < 3; k++) {
                vec3 a = hub + vec3(s * (.67f + .21f * k), .52f - .255f * k, .022f);
                quad(a, a + Xr * s * (1.04f - .298f * k), a + vec3(s * (.857f - .298f * k), -.176f, 0),
                     a + vec3(s * .163f, -.176f, 0), ivory);
            }
    }
    void chest(vec3 p, bool medic) {
        // Individual moulded cases nest by their corner bumpers.
        p.y += .386f;
        auto shell = medic ? orange : canvas;
        box(p, {1.50f, .732f, .86f}, dark);
        box(p + Zr * .025f, {1.45f, .69f, .852f}, shell);
        box(p + Yr * .254f, {1.524f, .033f, .921f}, dark);
        for (float side : {-1.f, 1.f}) {
            float x = .625f * side;
            box(p + Xr * x, {.116f, .767f, .902f}, steel);
            for (float k : {-1.f, 1.f})
                box(p + vec3(x, k * .313f, .009f), {.221f, .13f, .945f}, dark);
            box(p + vec3(x, .202f, .482f), {.151f, .158f, .038f}, ivory);
            box(p + vec3(x, .196f, .505f), {.088f, .061f, .019f}, dark);
            box(p + vec3(x, -.25f, .485f), {.10f, .045f, .017f}, ivory);
            for (int i = 0; i < 3; i++)
                box(p + vec3(side * (.33f + .07f * i), -.019f, .46f), {.035f, .398f, .044f},
                    medic ? red : webbing);
            post(p + vec3(side * .16f, .345f, 0), p + vec3(side * .16f, .46f, 0), .026f, dark);
        }
        post(p + vec3(-.16f, .46f, 0), p + vec3(.16f, .46f, 0), .031f, dark);
        if (medic) {
            box(p + vec3(0, -.045f, .459f), {.56f, .501f, .029f}, red);
            cross(p + vec3(0, -.045f, .477f), .425f, white);
            for (float s : {-1.f, 1.f})
                box(p + vec3(s * .615f, .371f, .027f), {.118f, .029f, .913f}, ivory);
        } else {
            box(p + vec3(0, -.013f, .472f), {.47f, .24f, .033f}, steel);
            box(p + vec3(0, -.013f, .499f), {.315f, .057f, .069f}, ivory);
            box(p + vec3(0, -.226f, .48f), {.448f, .066f, .024f}, white);
        }
    }
    void bottle(vec3 p) {
        form(p, Yr,
             {{0, .21f, .21f, dark},
              {.09f, .211f, .211f, steel},
              {.14f, .198f, .198f, orange},
              {.17f, .203f, .203f, red},
              {1.31f, .203f, .203f, ivory},
              {1.37f, .201f, .201f, dark},
              {1.52f, .201f, .201f, paint},
              {1.60f, .196f, .196f, ivory},
              {1.66f, .158f, .158f, ivory},
              {1.70f, .103f, .103f, white},
              {1.73f, .063f, .063f, steel},
              {1.83f, .062f, .062f, webbing},
              {1.83f, 0, 0, dark}});
        for (float y : {.33f, 1.17f}) {
            post(p + Yr * y, p + Yr * (y + .107f), .212f, dark, 20);
            box(p + vec3(.031f, y + .053f, .206f), {.123f, .13f, .029f}, steel);
            box(p + vec3(.031f, y + .053f, .227f), {.09f, .075f, .018f}, ivory);
        }
        box(p + vec3(0, .847f, .203f), {.178f, .32f, .022f}, dark);
        cross(p + vec3(0, .889f, .224f), .126f, paint);
        for (int i = 0; i < 3; i++)
            box(p + vec3(0, .735f + .023f * i, .224f), {.123f, .008f, .016f}, white);
        post(p + vec3(0, 1.806f, 0), p + vec3(0, 1.894f, 0), .027f, ivory);
        post(p + vec3(0, 1.881f, 0), p + vec3(0, 1.92f, 0), .108f, orange);
        post(p + Yr * 1.806f, p + vec3(.16f, 1.806f, 0), .044f, steel);
        vec3 prev = p + vec3(.14f, 1.806f, 0);
        for (int i = 1; i <= 16; i++) {
            float f = i / 16.f;
            vec3 q = p + vec3(.14f + .111f * sinf(f * 3.93f), 1.806f - .862f * f, -.242f * f);
            post(prev, q, .021f, dark, 6);
            prev = q;
        }
    }
    void pack(vec3 p) {
        // Packed canopy, reinforced flap, webbing, steel buckles and ripcord.
        form(p, Yr,
             {{0, .241f, .129f, webbing},
              {.061f, .318f, .17f, steel},
              {.26f, .34f, .192f, canvas},
              {.31f, .329f, .176f, red},
              {.34f, .338f, .185f, orange},
              {.701f, .326f, .177f, canvas},
              {.803f, .285f, .161f, red},
              {.838f, .202f, .097f, canvas},
              {.847f, 0, 0, orange}},
             true);
        box(p + vec3(0, .639f, .16f), {.621f, .257f, .097f}, orange);
        box(p + vec3(0, .535f, .203f), {.517f, .033f, .034f}, red);
        post(p + vec3(-.105f, .87f, 0), p + vec3(.105f, .87f, 0), .022f, dark);
        for (float side : {-1.f, 1.f}) {
            float x = .172f * side;
            post(p + vec3(side * .105f, .87f, 0), p + vec3(side * .105f, .811f, 0), .018f, dark);
            box(p + vec3(x, .42f, .199f), {.077f, .786f, .045f}, dark);
            box(p + vec3(x, .416f, .211f), {.105f, .126f, .043f}, ivory);
            box(p + vec3(x, .414f, .222f), {.079f, .078f, .043f}, steel);
            box(p + vec3(x, .172f, .208f), {.084f, .078f, .032f}, ivory);
        }
        vec3 prev = p + vec3(.258f, .722f, .201f);
        for (int i = 1; i <= 12; i++) {
            float a = tau * i / 12;
            vec3 q = p + vec3(.303f - .045f * cosf(a), .722f + .058f * sinf(a), .201f);
            post(prev, q, .01f, white, 6);
            prev = q;
        }
        for (float s : {-1.f, 1.f}) {
            vec3 a = p + vec3(0, .689f, .217f);
            quad(a, a + vec3(s * .109f, -.083f, 0), a + vec3(s * .109f, -.133f, 0), a - Yr * .049f, white);
        }
    }
    void pallet(bool parachutes) {
        // Tie-downs and reserve bottles on the opposite wall remain visible
        // when the runner first approaches the ramp.
        chest({2.95f, .119f, -3.94f}, false);
        chest({2.95f, .93f, -3.94f}, true);
        bottle({3.37f, .09f, -2.91f});
        bottle({2.92f, .09f, -2.91f});
        // Crates and rigging stay behind the open cases. Lower stacks leave
        // a clear line of sight to the winged insignia above the load.
        for (int k = 0; k < 3; ++k) {
            vec3 p{-2.24f + 1.632f * k, .123f, -4.65f};
            int n = (parachutes || k == 1) ? 2 : 3;
            for (int j = 0; j < n; ++j)
                chest(p + Yr * (j * .802f), !parachutes && k == 0 && j == 2);
            if (parachutes) {
                pack(p + vec3(-.351f, 1.607f, 0));
                pack(p + vec3(.351f, 1.607f, 0));
            }
            for (float s : {-1.f, 1.f}) {
                vec3 a = p + vec3(.69f * s, 0, .62f), b = p + vec3(-.69f * s, n * .802f + .079f, .533f);
                if (s < 0) {
                    a.z += .021f;
                    b.z += .021f;
                }
                quad(a, a + Xr * .079f, b + Xr * .079f, b, webbing);
                quad(a + Zr * .009f + Xr * .057f, a + Zr * .009f + Xr * .065f, b + Zr * .009f + Xr * .065f,
                     b + Zr * .009f + Xr * .057f, ivory);
            }
        }
        // Oxygen rack. Protective bars wrap the necks and anchor the hoses.
        vec3 rack{-3.206f, .071f, -3.654f};
        box(rack + Yr * .077f, {1.14f, .145f, .724f}, dark);
        for (float s : {-1.f, 1.f}) {
            bottle(rack + vec3(s * .235f, .151f, 0));
            post(rack + Xr * (s * .519f), rack + vec3(s * .519f, 2.19f, 0), .043f, steel);
        }
        post(rack + vec3(-.52f, 2.19f, 0), rack + vec3(.52f, 2.19f, 0), .043f, steel);
    }
    void hatchMark(int type) {
        vec3 p{-.77f, 3.54f, -6.334f};
        if (type == 0) {
            cross(p, 1.05f, white);
        } else if (type == 1) {
            // A parafoil with five suspension lines.
            auto arch = [&](int i) {
                float angle = i * tau / 20;
                return p + vec3(.523f * sinf(angle), .454f * cosf(angle), 0);
            };
            for (int i = -5; i < 5; i++) {
                auto a = arch(i), b = arch(i + 1);
                quad(a, b, {b.x, p.y - .018f, p.z}, {a.x, p.y - .018f, p.z}, white);
            }
            for (int i = -2; i <= 2; ++i)
                post(p + vec3(.229f * i, -.013f, 0), p - Yr * .414f, .018f, white, 6);
            box(p - Yr * .454f, {.169f, .147f, .019f}, white);
        } else {
            // Encapsulated lightning mark for experimental equipment.
            auto pt = [&](float x, float y) { return p + vec3(x, y, 0); };
            quad(pt(.263f, .572f), pt(-.342f, -.076f), pt(-.092f, -.076f), pt(.065f, .081f), white);
            quad(pt(-.258f, -.574f), pt(.355f, .105f), pt(.095f, .105f), pt(-.088f, -.079f), white);
            quad(pt(-.163f, -.078f), pt(.162f, -.078f), pt(.193f, .096f), pt(-.103f, .096f), white);
        }
    }
    // A row of powered transit cases. All parts share a local floor and
    // rear hinge, so the lid can clear the telescoping tray before it lifts.
    void transitCase(int style) {
        const vec3 shell = style == 0 ? orange : style == 1 ? canvas : steel;
        box({0, .057f, 0}, {1.21f, .113f, 1.14f}, dark);
        for (float s : {-1.f, 1.f}) {
            box({s * .56f, .44f, 0}, {.097f, .86f, 1.13f}, shell);
            box({0, .44f, s * .523f}, {1.12f, .86f, .093f}, shell);
            box({s * .56f, .881f, 0}, {.102f, .062f, 1.15f}, dark);
            box({0, .881f, s * .526f}, {1.13f, .062f, .092f}, dark);
            post({s * .58f, .933f, -.534f}, {s * .238f, .933f, -.534f}, .046f, steel);
            for (float q : {-1.f, 1.f}) {
                // Impact corners, slotted clasps and inset rivets.
                float x = s * .511f, z = q * .512f;
                box({x, .444f, z}, {.164f, .91f, .156f}, dark);
                for (float h : {.085f, .785f}) {
                    box({x, h, z}, {.18f, .144f, .177f}, steel);
                    post({x, h, z + .077f * q}, {x, h, z + .101f * q}, .018f, ivory, 8);
                }
                box({s * .36f, .718f, q * .572f}, {.145f, .243f, .071f}, dark);
                box({s * .36f, .754f, q * .615f}, {.124f, .154f, .038f}, ivory);
                box({s * .36f, .75f, q * .638f}, {.071f, .063f, .021f}, steel);
            }
            // Pressed side panels and recessed lifting handles.
            for (int j = -2; j <= 2; ++j)
                box({s * .608f, .365f, j * .157f}, {.056f, .5f, .054f}, dark);
            post({s * .628f, .671f, -.2f}, {s * .628f, .671f, .2f}, .031f, steel);
            for (float end : {-1.f, 1.f})
                post({s * .59f, .671f, end * .2f}, {s * .628f, .671f, end * .2f}, .034f, ivory);
            for (int j = 0; j < 3; ++j) {
                float x = s * (.267f + .064f * j);
                if (style == 0)
                    box({x, .338f, .573f}, {.026f, .308f, .037f}, red);
                else if (style == 1)
                    box({s * .324f, .238f + j * .094f, .58f}, {.148f, .046f, .042f}, dark);
                else
                    post({x, .232f, .579f}, {x, .466f, .579f}, .021f, j == 1 ? paint : ivory, 8);
            }
            box({s * .45f, .104f, .575f}, {.225f, .042f, .063f}, style == 2 ? paint : ivory);
        }
        // Enamel number plate and locking bar below the lip.
        box({0, .411f, .589f}, {.45f, .454f, .06f}, dark);
        box({0, .411f, .62f}, {.387f, .383f, .018f}, white);
        box({0, .761f, .581f}, {.468f, .131f, .027f}, dark);
        for (int i = 0; i < 5; i++) {
            vec3 a{-.197f + .077f * i, .718f, .601f};
            quad(a, a + Xr * .041f, a + vec3(.081f, .077f, 0), a + vec3(.04f, .077f, 0),
                 style == 0 ? white : paint);
        }
    }
    void number(int i) {
        // Stencilled numerals connect each case to its matching key.
        auto stroke = [&](float x, float y, float a, float b) {
            vec3 p{x, y, 0}, q{a, b, 0};
            vec3 d = glm::normalize(q - p) * .023f, n{-d.y, d.x, 0};
            quad(p - d + n, p - d - n, q + d - n, q + d + n, dark);
        };
        if (i == 0) {
            stroke(-.067f, .058f, .01f, .122f);
            stroke(.01f, .122f, .01f, -.119f);
            stroke(-.069f, -.119f, .079f, -.119f);
        } else {
            for (float y : {-.119f, 0.f, .119f})
                stroke(-.078f, y, .078f, y);
            stroke(.078f, .119f, .078f, .002f);
            float x = i == 1 ? -.078f : .078f;
            stroke(x, -.004f, x, -.119f);
        }
    }
    void lid() {
        // Inner reflector frames even a dark product against the rear stacks.
        // Narrow webbing channels and corner pads wrap around the gasket.
        box({0, .538f, 0}, {1.207f, 1.114f, .127f}, steel);
        box({0, .538f, .053f}, {1.146f, 1.04f, .067f}, dark);
        box({0, .538f, .083f}, {1.018f, .926f, .021f}, white);
        for (float s : {-1.f, 1.f}) {
            box({s * .564f, .538f, .078f}, {.038f, .893f, .064f}, orange);
            box({s * .378f, 1.058f, .062f}, {.117f, .083f, .097f}, dark);
            box({s * .378f, 1.058f, .118f}, {.064f, .044f, .017f}, ivory);
            for (float y : {.232f, .498f, .765f})
                box({s * .533f, y, .091f}, {.061f, .111f, .029f}, steel);
            box({s * .416f, .535f, -.062f}, {.113f, 1.038f, .052f}, orange);
        }
        for (int j = -2; j <= 2; j++)
            box({j * .044f, 1.028f, .098f}, {.025f, .039f, .028f}, paint);
    }
    void tray() {
        box({0, -.066f, 0}, {.997f, .102f, .926f}, steel);
        box({0, -.023f, 0}, {.963f, .041f, .897f}, dark);
        for (float s : {-1.f, 1.f})
            box({s * .371f, -.07f, .449f}, {.176f, .035f, .051f}, white);
    }
    // The enamel collar and its indexing marks rotate underneath the item.
    void turntable() {
        form({}, Yr,
             {{-.029f, .445f, .445f, steel},
              {.011f, .445f, .445f, orange},
              {.011f, .417f, .417f, ivory},
              {.018f, .405f, .405f, dark},
              {.018f, 0, 0, dark}},
             false, 32);
        for (int i = 0; i < 8; i++) {
            float t = tau * i / 8.f;
            vec3 normal(cosf(t), 0, sinf(t)), edge(-sinf(t), 0, cosf(t));
            vec3 a = normal * .391f + Yr * .021f;
            quad(a - edge * .022f, a + edge * .022f, a + edge * .022f - normal * .067f,
                 a - edge * .022f - normal * .067f, i ? ivory : paint);
        }
    }
    void support() {
        // Lashing points and corner guards on a modular pallet.
        box({0, .15f, 0}, {4.003f, .3f, 1.238f}, steel);
        for (float x : {-1.89f, -.664f, .664f, 1.89f})
            box({x, .5f, 0}, {.207f, 1.f, 1.251f}, dark);
        box({0, .931f, 0}, {4.003f, .138f, 1.238f}, steel);
        for (float y : {.096f, .89f})
            box({0, y, 0}, {3.99f, .072f, 1.254f}, webbing);
    }
    void beacon(vec3 p) {
        // Three jack legs, polished telescoping rams and bracing struts.
        form(p, Yr,
             {{.14f, .09f, .09f, dark},
              {.36f, .135f, .135f, steel},
              {1.07f, .135f, .135f, orange},
              {1.19f, .186f, .186f, dark},
              {1.39f, .17f, .17f, webbing},
              {1.65f, .144f, .144f, ivory},
              {1.69f, .183f, .183f, dark},
              {1.74f, .511f, .511f, red},
              {1.84f, .561f, .561f, dark},
              {1.87f, .581f, .581f, white},
              {1.94f, .581f, .581f, steel},
              {1.94f, 0, 0, dark}});
        for (int i = 0; i < 3; i++) {
            float a = tau * i / 3 + .28f;
            vec3 d(sinf(a), 0, cosf(a));
            vec3 foot = p + d * .94f + Yr * .105f, apex = p + d * .129f + Yr * 1.269f;
            post(foot - Yr * .094f, foot, .139f, dark);
            post(foot, apex, .058f, ivory);
            post(foot, glm::mix(foot, apex, .24f), .085f, steel);
            post(glm::mix(foot, apex, .52f), apex, .096f, paint);
            post(glm::mix(foot, apex, .46f), glm::mix(foot, apex, .55f), .118f, dark);
            post(glm::mix(foot, apex, .71f), glm::mix(foot, apex, .76f), .099f, white);
            post(glm::mix(foot, apex, .80f), glm::mix(foot, apex, .84f), .099f, dark);
            post(p + Yr * .319f, glm::mix(foot, apex, .47f), .027f, steel);
        }
        // Stationary guard cage and cap over the revolving signal.
        for (int i = 0; i < 8; i++) {
            float a = tau * (i + .54f) / 8;
            vec3 u = p + .547f * vec3(sinf(a), 0, cosf(a));
            post(u + Yr * 1.92f, u + Yr * 2.83f, .022f, dark);
            post(u + Yr * 1.94f, u + Yr * 2.017f, .039f, ivory);
            post(u + Yr * 2.75f, u + Yr * 2.84f, .039f, ivory);
        }
        form(p, Yr,
             {{2.794f, 0, 0, dark},
              {2.794f, .563f, .563f, dark},
              {2.88f, .578f, .578f, steel},
              {2.905f, .58f, .58f, white},
              {2.948f, .514f, .514f, red},
              {3.02f, .371f, .371f, orange},
              {3.043f, .237f, .237f, red},
              {3.061f, .147f, .147f, dark},
              {3.08f, 0, 0, steel}},
             false, 28);
        post(p + Yr * 3.072f, p + Yr * 3.466f, .017f, steel);
        post(p + Yr * 3.405f, p + Yr * 3.47f, .032f, white);
    }
    void lamp() {
        form({}, Yr,
             {{-.416f, 0, 0, red},
              {-.416f, .424f, .424f, paint},
              {.416f, .424f, .424f, orange},
              {.416f, 0, 0, red}},
             false, 36);
        for (float side : {-1.f, 1.f}) {
            vec3 dir = Zr * side;
            form({}, dir,
                 {{.21f, .363f, .363f, dark},
                  {.362f, .369f, .369f, steel},
                  {.413f, .353f, .353f, webbing},
                  {.437f, .333f, .333f, dark},
                  {.443f, .298f, .298f, paint},
                  {.451f, .27f, .27f, white},
                  {.462f, .25f, .25f, paint},
                  {.478f, .208f, .208f, white},
                  {.482f, .186f, .186f, paint},
                  {.493f, .153f, .153f, white},
                  {.518f, 0, 0, white}},
                 false, 32);
            for (int i = -3; i <= 3; i++)
                box(vec3(side * .421f, i * .095f, 0), {.024f, .026f, .262f}, i ? white : dark);
        }
    }
    void crew(vec3 p, float side) {
        // Orange immersion suit, over-ear headset and dark wraparound visor.
        form(p, Yr,
             {{.806f, .179f, .139f, steel},
              {.954f, .177f, .138f, webbing},
              {1.04f, .168f, .129f, orange},
              {1.08f, .184f, .147f, steel},
              {1.33f, .211f, .141f, canvas},
              {1.43f, .236f, .138f, orange},
              {1.474f, .157f, .11f, orange},
              {1.527f, .082f, .094f, dark}},
             false, 14);
        for (float s : {-1.f, 1.f}) {
            vec3 ankle = p + vec3(s * .176f, .104f, s * .061f);
            form(
                ankle - Yr * .127f + Zr * .045f, Yr,
                {{0, 0, 0, dark}, {0, .152f, .257f, dark}, {.016f, .123f, .192f, steel}, {.016f, 0, 0, dark}},
                false, 14);
            post(ankle - Zr * .06f, ankle + Zr * .164f, .088f, dark);
            box(ankle + vec3(0, .068f, .113f), {.1f, .031f, .036f}, ivory);
            post(ankle + vec3(0, -.045f, -.06f), ankle + vec3(0, -.045f, .149f), .067f, steel);
            vec3 axis = p + Xr * (s * .096f) + Yr * .942f - ankle;
            form(ankle, axis,
                 {{0, .072f, .071f, dark},
                  {.19f, .079f, .084f, steel},
                  {.23f, .08f, .086f, white},
                  {.36f, .081f, .082f, canvas},
                  {.43f, .084f, .09f, dark},
                  {.484f, .089f, .095f, white},
                  {.63f, .107f, .108f, orange},
                  {.68f, .109f, .106f, steel},
                  {.832f, .1f, .109f, red}});
            vec3 a = p + vec3(s * .137f, 1.441f, .102f), b = p + vec3(s * .078f, 1.032f, .145f);
            quad(a - Xr * .024f, a + Xr * .024f, b + Xr * .024f, b - Xr * .024f, dark);
            box(glm::mix(a, b, .51f) + Zr * .01f, {.062f, .052f, .025f}, ivory);
        }
        box(p + vec3(0, 1.16f, .138f), {.167f, .162f, .035f}, red);
        cross(p + vec3(0, 1.16f, .159f), .131f, white);
        for (float s : {-1.f, 1.f}) {
            post(p + vec3(.183f * s, 1.414f, 0), p + vec3(.232f * s, 1.392f, 0), .098f, ivory);
            box(p + vec3(.123f * s, 1.378f, .13f), {.076f, .079f, .037f}, white);
            box(p + vec3(.111f * s, .955f, .112f), {.079f, .051f, .029f}, steel);
        }
        vec3 h = p + Yr * 1.652f;
        form(h, Yr,
             {{-.165f, .081f, .097f, dark},
              {-.117f, .124f, .13f, red},
              {-.068f, .145f, .143f, ivory},
              {.073f, .149f, .157f, white},
              {.126f, .126f, .133f, ivory},
              {.158f, .082f, .091f, ivory},
              {.177f, 0, 0, white}});
        form(h + Zr * .104f, Yr,
             {{-.083f, .085f, .046f, dark},
              {-.046f, .125f, .076f, steel},
              {.031f, .132f, .078f, dark},
              {.053f, .109f, .067f, steel},
              {.064f, 0, 0, dark}});
        for (float s : {-1.f, 1.f}) {
            post(h + Xr * .103f * s, h + Xr * .172f * s, .083f, dark);
            post(h + Xr * .159f * s, h + Xr * .186f * s, .054f, orange);
        }
        vec3 x = h + vec3(-.069f, -.028f, .194f);
        quad(x, x + vec3(.024f, 0, .002f), x + vec3(.083f, .064f, .003f), x + vec3(.064f, .064f, .003f),
             ivory);
        post(h + Xr * (side * .141f), h + vec3(side * .044f, -.113f, .19f), .008f, steel);
        post(h + vec3(side * .043f, -.113f, .19f), h + vec3(side * .006f, -.114f, .19f), .019f, webbing);
        vec3 u = p + vec3(.192f * side, 1.389f, 0), v = u + vec3(.097f * side, -.26f, 0),
             w = v + vec3(-.071f * side, -.194f, .157f);
        post(u, v, .084f, orange);
        post(glm::mix(u, v, .27f), glm::mix(u, v, .44f), .092f, ivory);
        post(v, w, .071f, canvas);
        post(w, w - Yr * .139f, .06f, dark);
        post(glm::mix(v, w, .71f), glm::mix(v, w, .84f), .073f, ivory);
    }
    void glint() {
        // Long, fine print highlights sweep across the lamp's guard as the
        // reflector turns through the line of sight.
        for (int k = 0; k < 8; k++) {
            float a = tau * k / 8.f;
            vec3 u{cosf(a), sinf(a), 0}, v{-u.y, u.x, 0};
            float len = k % 4 == 0 ? .86f : k % 2 ? .24f : .415f;
            quad(-v * .034f, u * len, v * .034f, -u * .046f, white);
        }
        form({}, Zr, {{0, .154f, .154f, white}, {.006f, .125f, .125f, white}, {.006f, 0, 0, white}});
    }
    void wave() {
        vec3 elbow{.271f, .114f, 0}, wrist{.355f, .42f, .068f};
        post({}, elbow, .085f, orange);
        post(elbow * .32f, elbow * .48f, .093f, ivory);
        post(elbow, wrist, .069f, canvas);
        post(glm::mix(elbow, wrist, .61f), glm::mix(elbow, wrist, .77f), .072f, white);
        post(glm::mix(elbow, wrist, .84f), wrist, .073f, dark);
        form(wrist, Yr,
             {{-.023f, .047f, .039f, dark},
              {.066f, .061f, .03f, ivory},
              {.103f, .061f, .026f, orange},
              {.109f, 0, 0, steel}});
        for (int k = 0; k < 4; k++) {
            vec3 a = wrist + vec3((k - 1.5f) * .025f, .09f, 0);
            vec3 b = wrist + vec3((k - 1.5f) * .044f, .19f - .01f * abs(k - 1), .012f);
            post(a, b, .013f, white);
            post(glm::mix(a, b, .71f), glm::mix(a, b, .84f), .014f, dark);
        }
        post(wrist + Yr * .051f, wrist + vec3(-.082f, .112f, .013f), .019f, ivory);
    }
};
constexpr vec3 tower{-1.57f, .118f, -2.36f};
constexpr vec3 hands[] = {{-3.18f, .084f, -2.09f}, {-.164f, .12f, -1.633f}};
struct Bay {
    Mesh locker, medical, chutes, base, signal, arm, fanfare, shine;
    Mesh marks[3], cases[3], number[3], lid, tray, turntable, pallet;
    Bay() {
        Cargo c;
        c.locker();
        c.seal(locker);
        c.pallet(false);
        c.seal(medical);
        c.pallet(true);
        c.seal(chutes);
        for (int i = 0; i < 3; i++) {
            c.hatchMark(i);
            c.seal(marks[i]);
            c.transitCase(i);
            c.seal(cases[i]);
            c.number(i);
            c.seal(number[i]);
        }
        c.lid();
        c.seal(lid);
        c.tray();
        c.seal(tray);
        c.turntable();
        c.seal(turntable);
        c.support();
        c.seal(pallet);
        c.beacon(tower);
        c.chest({-2.85f, .113f, -4.01f}, true);
        c.chest({-.841f, .113f, -4.4f}, false);
        c.crew(hands[0], -1);
        c.crew(hands[1], 1);
        c.seal(base);
        c.lamp();
        c.seal(signal);
        c.glint();
        c.seal(shine);
        c.wave();
        c.seal(arm);
        for (int i = 0; i < 57; i++) {
            float a = i * 2.399963f;
            vec3 p{-.94f + 2.62f * sinf(a), fmodf(1.1971f * i, 4.87f), -1.11f - fmodf(.3154f * i, 4.99f)};
            vec3 u{.023f * sinf(a), .018f * cosf(a), .011f}, h{.041f * cosf(a), -.051f * sinf(a), 0};
            c.quad(p, p + u, p + u + h, p + h, i % 2 ? paint : white);
        }
        c.seal(fanfare);
    }
};
void drawSupplies(Renderer &r, Bay &b, const mat4 &space, const Game &game) {
    const Run &run = game.run;
    auto choices = run.supplyChoices();
    bool air = false, medical = false;
    for (int id : choices) {
        air |= id == Run::JumpCoil || id == Run::Afterburner;
        medical |= id == Run::Dynamo || id == Run::Leech;
    }
    r.draw(b.marks[medical ? 0 : air ? 1 : 2], space);
    if (glm::distance(r.eye, vec3(space[3])) > 64.f)
        return;
    r.draw(air ? b.chutes : b.medical, space);
    // Keep all three keys in the uncovered part of the hold. A short
    // pallet sits alongside the clock on the two beacon supply flights.
    // The hold camera uses a 63-degree vertical field of view, or 661 px
    // focal length in HUD space. Leave clearance for the open case latches.
    float width = 810.f * r.w / max(1, r.h);
    float right = width - min(543.f, .475f * width) - 48.f;
    float left = run.beacon() ? width * .5f - 273.f : 20.f;
    constexpr float z = -1.85f, distance = 1.7f - z;
    // Match the pallet to the available width at its front edge. The
    // corners are 64 cm closer to the camera at full scale.
    float span = (right - left) / 661.f;
    float scale = clamp(distance * span / (4.01f + .64f * span), .32f, 1.f);
    float center = clamp((right + left - width) * .5f * (distance - .64f * scale) / 661.f, -1.34f, 0.f);
    float pedestal = 1.015f - .805f * scale;
    mat4 rack = space * T({center, .093f, z});
    r.draw(b.pallet, glm::scale(rack, {scale, pedestal, scale}));
    mat4 base = glm::scale(rack * T({0, pedestal, 0}), vec3(scale));
    std::array<mat4, 3> stands{};
    int visible = 0;
    for (int i = 0; i < 3; i++) {
        int id = choices[i], style = id < Run::Case ? 0 : id < Run::FirstTrial ? 1 : 2;
        float offset = 1.337f * (i - 1);
        mat4 item = base * T({offset, 0, 0});
        r.draw(b.cases[style], item);
        r.draw(b.number[i], item * T({0, .411f, .637f}));
        float t = game.shop ? game.shopTime - .058f * i : 0;
        float open = ease(t / .445f);
        r.draw(b.lid, item * T({0, .933f, -.534f}) * X(1.570796f - 1.752f * open));
        if (t <= .115f)
            continue;
        float lift = ease((t - .155f) / .444f);
        float h = .139f + .802f * lift;
        mat4 tray = item * T({0, h, 0});
        r.draw(b.tray, tray);
        float face = atan2f(-(center + offset * scale), distance);
        if (!r.sky.smooth())
            face += lift * .139f * sinf(t * 1.59f + i * 1.74f);
        mat4 top = tray * Y(face);
        r.draw(b.turntable, top);
        stands[visible++] = top * T({0, .018f, 0});
    }
    if (!visible)
        return;
    // A printed keyline keeps pale turbine housings and cords distinct
    // against the inner lid. Keep testing depth against the case lip.
    auto gear = [&](int i, const mat4 &pose) { drawMerchandise(r, Run::kits[choices[i]].icon, pose, .818f); };
    vec3 ink = channels(r.theme().ink);
    GLfloat rgb[] = {ink.x, ink.y, ink.z, ink.x, ink.y, ink.z, ink.x, ink.y, ink.z, ink.x, ink.y, ink.z};
    glUniform3fv(glGetUniformLocation(r.prog, "inks[0]"), 4, rgb);
    glDepthMask(GL_FALSE);
    for (int i = 0; i < visible; i++)
        for (vec3 offset : {Xr, -Xr, Yr, -Yr})
            gear(i, stands[i] * T(offset * .016f));
    glDepthMask(GL_TRUE);
    r.applyTheme();
    for (int i = 0; i < visible; i++)
        gear(i, stands[i]);
}
} // namespace
void drawRescue(Renderer &r, const Craft &carrier, float t, const Game &g) {
    static Bay b;
    mat4 space = carrier.pose.model();
    r.draw(b.locker, space);
    if (g.run.stage != stages)
        return drawSupplies(r, b, space, g);
    r.draw(b.marks[0], space);
    if (glm::distance(r.eye, carrier.pose.p) > 64.f)
        return;
    r.draw(b.base, space);
    vec3 center = tower + Yr * 2.37f;
    mat4 rotor = Y(t * 2.48f);
    auto signal = space * T(center) * rotor;
    r.draw(b.signal, signal);
    vec3 toward = carrier.pose.local(r.eye) - center;
    toward.y = 0;
    float alignment = glm::dot(toward, vec3(rotor[2])) / max(.01f, glm::length(toward));
    float power = ease((abs(alignment) - .81f) / .19f);
    if (power > .01f) {
        mat4 lens = signal * T(Zr * std::copysign(.576f, alignment));
        r.draw(b.shine, glm::scale(lens, vec3(power)));
    }
    for (int i = 0; i < 2; i++) {
        float side = i ? 1.f : -1.f;
        auto anchor = hands[i] + vec3(-side * .197f, 1.396f, 0);
        auto wave = glm::scale(T(anchor), vec3(-side, 1, 1)) * Z(.16f + .285f * sinf(t * 5.61f + i * 1.35f));
        r.draw(b.arm, space * wave);
    }
    for (float h : {0.f, 4.87f})
        r.draw(b.fanfare, space * T({.123f * cosf(t * 2), h - fmodf(t * 1.18f, 4.87f), 0}));
}
