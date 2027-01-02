#include "suit.hpp"
#include <cstring>
#include <stdexcept>
#include <array>
#include "render.hpp"
#include "runner.hpp"
#include "sova_pose.hpp"
#include "carrier.hpp"
#include "itemgeometry.hpp"
#include <glm/gtc/quaternion.hpp>
#include <initializer_list>

INCLUDE_ASSET(sovaMotion, "sova.motion");
// Geometry is built relative to the runner, avoiding precision loss in the
// small finger joints after several kilometres of world-space travel.
namespace {
constexpr vec3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, -1};
constexpr float tau = 6.28318531f;
constexpr vec3 black{0, 3, 0}, rubber{.17f, 4, .15f}, web{.45f, 3, .32f}, cloth{1.27f, 4, .55f},
    rust{.89f, 1, .26f}, flare{1.94f, 3, .25f}, stripe{2, 3, 0}, tape{2.93f, 1, .24f}, light{3, 5, 0};
vec3 unit(vec3 v, vec3 fallback = right) {
    const float d = glm::dot(v, v);
    return d > .0000001f ? v / sqrtf(d) : fallback;
}
struct Frame {
    vec3 p, x, y, z;
    vec3 at(float a, float b, float c) const { return p + x * a + y * b + z * c; }
    Frame shifted(float a, float b, float c) const { return {at(a, b, c), x, y, z}; }
};
Frame bone(vec3 a, vec3 b, vec3 across = right) {
    vec3 z = unit(b - a, up);
    vec3 y = unit(glm::cross(across, z), up);
    return {a, glm::cross(z, y), y, z};
}
// A two-bone chain. Specify which side of the joint the knee or elbow leads.
vec3 bend(vec3 start, vec3 end, float upper, float lower, vec3 pole) {
    vec3 d = end - start, z = unit(d, up);
    float reach = max(.02f, glm::length(d));
    float along = (reach * reach + upper * upper - lower * lower) / (2 * reach);
    float out = sqrtf(max(.0006f, upper * upper - along * along));
    return start + along * z + out * unit(pole - glm::dot(pole, z) * z);
}

struct Ring {
    float z, x, y;
    vec3 material;
    float dy = 0, dx = 0, sweep = 0;
};
struct Point {
    vec3 p, n;
};
struct Suit {
    // Geometry is reused between the local pilot and the other seat.
    // The print changes on each draw. Hardware and weapon inks stay stock.
    enum Design { Sova, Courier, Static, Afterimage };
    Design design = Sova;
    void dress(const Renderer &r) {
        design = r.avatar == Avatar::Sova && r.suitDesign >= Sova && r.suitDesign <= Afterimage
                     ? Design(r.suitDesign) : Sova;
    }
    static constexpr vec3 signal{1.98f, 3, .11f};
    vec3 print(vec3 base, vec3 courier, vec3 storm, vec3 echo) const {
        switch (design) {
            case Courier: return courier;
            case Static: return storm;
            case Afterimage: return echo;
            default: return base;
        }
    }
    Mesh mesh;
    std::vector<Vertex> triangles;
    RunnerPose runner;
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 upper, vec3 lower) {
        vec3 n = unit(glm::cross(b - a, c - a), up);
        for (auto p : {a, b, c})
            triangles.push_back({p, n, upper});
        for (auto p : {a, c, d})
            triangles.push_back({p, n, lower});
    }
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 ink) { quad(a, b, c, d, ink, ink); }
    // Rounded lofts, with ring offsets for toe boxes, palms and fabric folds.
    template <int N = 12> void loft(Frame f, std::initializer_list<Ring> rings, bool padded = false) {
        static const auto section = []() {
            std::array<vec2, N> points;
            for (int k = 0; k < N; k++)
                points[k] = {cosf(tau * k / N), sinf(tau * k / N)};
            return points;
        }();
        std::array<Point, N> a, b;
        const Ring *prev = nullptr;
        for (const Ring &r : rings) {
            for (int j = 0; j < N; j++) {
                vec2 p = section[j];
                float bulge = padded ? 1.f + .62f * p.x * p.x * p.y * p.y : 1.f;
                b[j] = {f.at(r.dx + p.x * r.x * bulge, r.dy + p.y * r.y * bulge,
                             r.z + r.sweep * (abs(p.x) - .5f)),
                        unit(f.x * (p.x * r.y) + f.y * (p.y * r.x), f.z)};
            }
            if (prev) {
                const float dz = r.z - prev->z;
                const float den = max(.00001f, abs(dz));
                const float slope = clamp(.48f * (prev->x + prev->y - r.x - r.y) / den, -2.8f, 2.8f);
                for (int j = 0; j < N; j++) {
                    int k = (j + 1) % N;
                    for (auto v : {a[j], a[k], b[k], a[j], b[k], b[j]})
                        triangles.push_back({v.p, unit(v.n + slope * f.z), r.material});
                }
            }
            a = b;
            prev = &r;
        }
    }
    // The pack and the knuckle guards carry the same folded wing, bolt
    // or trailing cuts. Use the curved surface axes, including on a bank.
    void emblem(Frame f, float width, float height, float falloff) {
        auto at = [&](float x, float z) {
            return f.at(x * width, -falloff * x * x, z * height);
        };
        if (design == Courier) {
            for (float s : {-1.f, 1.f}) {
                quad(at(0, .13f), at(s, .92f), at(s*.76f, .29f), at(0, -.32f), light);
                quad(at(0, -.5f), at(s*.57f, -.06f), at(s*.39f, -.6f), at(0,-.96f), light);
            }
        } else if (design == Static) {
            quad(at(-.14f,1), at(.57f,1), at(-.07f,.18f), at(-.74f,-.21f), black);
            quad(at(-.74f,-.21f), at(-.07f,.18f), at(.77f,.18f), at(.09f,-.21f), black);
            quad(at(.09f,-.21f), at(.77f,.18f), at(-.42f,-1), at(-.51f,-1), black);
        } else if (design == Afterimage) {
            for (int i = -1; i <= 1; ++i) {
                const float x = i * .58f;
                quad(at(x-.39f,-.88f), at(x-.055f,-.88f), at(x+.39f,.88f), at(x+.055f,.88f),
                     i == 1 ? light : stripe);
            }
        }
    }
    void harness(vec3 hips, vec3 chest, vec3 across = right) {
        const vec3 jacket = print(flare, signal, tape, rubber);
        const vec3 yoke = print(web, light, black, stripe);
        Frame torso = bone(hips, chest, across);
        torso.y = -torso.y;
        float d = glm::distance(chest, hips);
        loft<20>(torso,
                 {{-.10f, .04f, .04f, black},
                  {-.048f, .177f, .135f, rubber},
                  {.02f, .194f, .135f, web},
                  {.087f, .168f, .122f, rubber},
                  {.118f, .177f, .126f, print(cloth, stripe, black, rubber)},
                  {.143f, .16f, .12f, print(rust, tape, stripe, stripe)},
                  {d * .54f, .189f, .137f, jacket},
                  {d * .58f, .185f, .13f, print(rust, flare, black, stripe)},
                  {d * .64f, .199f, .14f, jacket},
                  {d * .87f, .228f, .15f, jacket},
                  {d, .218f, .123f, yoke},
                  {d + .037f, .104f, .084f, rubber},
                  {d + .042f, 0, 0, black}},
                 true);
        loft<20>(torso,
                 {{.045f, .188f, .152f, rubber},
                  {.055f, .19f, .154f, black},
                  {.110f, .184f, .147f, web},
                  {.118f, .179f, .14f, black}},
                 true);
        for (float side : {-1.f, 1.f}) {
            // Three-point shoulder webbing, steel adjusters and hip belt.
            vec3 a = torso.at(.152f * side, .052f, d + .01f), b = torso.at(.106f * side, .143f, d * .78f);
            vec3 c = torso.at(.027f * side, .164f, .088f);
            auto strap = [&](vec3 u, vec3 v) {
                float l = glm::distance(u, v);
                loft<8>(bone(u, v), {{-.012f, .026f, .009f, black}, {l + .01f, .026f, .009f, rubber}}, true);
            };
            strap(a, b);
            strap(b, c);
            vec3 adj = glm::mix(b, c, .37f);
            loft<8>(bone(adj, c),
                    {{-.035f, .034f, .015f, black},
                     {-.026f, .035f, .017f, tape},
                     {.011f, .034f, .016f, black},
                     {.02f, .034f, .016f, tape}},
                    true);
        }
        loft<8>(torso.shifted(0, .162f, .088f),
                {{-.034f, .055f, .017f, black},
                 {.025f, .055f, .018f, tape},
                 {.038f, .048f, .017f, rubber},
                 {.039f, 0, 0, web}},
                true);
    }
    void boot(vec3 foot, float side, float pitch, vec3 normal, float yaw) {
        // Project the runner's heading into the deck plane so that a planted
        // sole banks with its host instead of sliding through the skin.
        vec3 across = unit(glm::cross(mat3(Y(yaw)) * forward, normal));
        mat3 surface{across, normal, glm::cross(across, normal)};
        mat3 turn = surface * mat3(Y(-side * .108f) * X(pitch));
        Frame f{foot, turn * right * side, turn * up, turn * forward};
        loft(f,
             {{-.084f, 0, 0, rubber, -.046f},
              {-.08f, .055f, .017f, rubber, -.065f},
              {-.015f, .063f, .021f, black, -.074f},
              {.058f, .059f, .017f, black, -.074f},
              {.17f, .075f, .024f, black, -.066f},
              {.220f, .059f, .018f, black, -.052f},
              {.239f, 0, 0, black, -.045f}},
             true);
        loft(f,
             {{-.077f, 0, 0, rubber},
              {-.059f, .052f, .085f, rubber},
              {.022f, .062f, .081f, web},
              {.071f, .064f, .059f, cloth, -.004f},
              {.143f, .070f, .046f, flare, -.019f},
              {.152f, .071f, .042f, tape, -.025f},
              {.195f, .065f, .040f, rubber, -.026f},
              {.218f, .048f, .033f, rubber, -.027f},
              {.229f, 0, 0, black, -.035f}},
             true);
        for (int k = 0; k < 4; k++) {
            float u = .055f + .021f * k, j = .071f - .0145f * k;
            quad(f.at(-.035f, j, u), f.at(.035f, j + .006f, u - .01f), f.at(.035f, j, u),
                 f.at(-.035f, j - .007f, u + .01f), k % 2 ? light : black);
        }
    }
    void leg(vec3 hip, vec3 ankle, float side, float pitch, vec3 normal, float slide = 0,
             const vec3 *bakedKnee = nullptr, float yaw = 0) {
        vec3 pole = glm::mix(forward + right * side * .155f, up + right * side * .32f, slide);
        vec3 knee = bakedKnee ? *bakedKnee : bend(hip, ankle, .445f, .445f, pole);
        const vec3 trouser = print(cloth, flare, tape, rubber);
        const vec3 flash = print(stripe, light, stripe, stripe);
        Frame thigh = bone(hip, knee), calf = bone(knee, ankle);
        float a = glm::distance(knee, hip), b = glm::distance(ankle, knee);
        loft(thigh,
             {{-.062f, .072f, .071f, rubber},
              {0, .104f, .109f, web},
              {a * .23f, .112f, .110f, trouser},
              {a * .34f, .101f, .104f, print(web, stripe, light, stripe)},
              {a * .38f, .111f, .104f, trouser},
              {a * .43f, .107f, .104f, black},
              {a * .53f, .104f, .102f, rubber},
              {a * .57f, .098f, .097f, flash},
              {a * .62f, .088f, .094f, rust},
              {a * .85f, .082f, .084f, print(web, rubber, light, black)},
              {a, .082f, .074f, rubber},
              {a + .05f, .04f, .045f, web}},
             true);
        loft(calf, {{-.035f, .072f, .066f, rubber},
                    {.082f, .080f, .082f, black},
                    {b * .28f, .081f, .077f, rust},
                    {b * .43f, .077f, .074f, trouser},
                    {b * .48f, .073f, .073f, flash},
                    {b * .57f, .066f, .069f, print(web, rubber, black, stripe)},
                    {b * .62f, .07f, .068f, trouser},
                    {b * .79f, .054f, .058f, print(web, rubber, light, black)},
                    {b * .83f, .066f, .065f, tape},
                    {b * .88f, .066f, .065f, black},
                    {b, .056f, .062f, rubber}});
        Frame cap = bone(knee, knee + unit(ankle - hip));
        cap.y = -cap.y;
        loft(cap,
             {{-.097f, 0, 0, black, -.040f},
              {-.062f, .070f, .042f, black, -.056f},
              {-.036f, .077f, .048f, flare, -.060f},
              {.043f, .074f, .046f, rubber, -.057f},
              {.063f, .064f, .036f, stripe, -.061f},
              {.094f, 0, 0, black, -.048f}},
             true);
        boot(ankle, side, pitch, normal, yaw);
    }
    void sleeve(vec3 shoulder, vec3 elbow, vec3 wrist, float side) {
        const vec3 jacket = print(flare, signal, tape, rubber);
        const vec3 epaulet = print(web, light, black, stripe);
        const vec3 elbowBand = print(rust, flare, black, stripe);
        Frame upper = bone(shoulder, elbow);
        float a = glm::distance(shoulder, elbow);
        loft(upper, {{-.073f, 0, 0, black},
                     {-.07f, .024f, .025f, black},
                     {-.045f, .076f, .068f, epaulet},
                     {.023f, .09f, .089f, jacket},
                     {a * .32f, .082f, .083f, jacket},
                     {a * .37f, .085f, .085f, print(tape, light, black, stripe)},
                     {a * .46f, .079f, .078f, print(black, light, stripe, black)},
                     {a * .67f, .073f, .073f, elbowBand},
                     {a * .72f, .079f, .078f, jacket},
                     {a * .79f, .066f, .068f, elbowBand},
                     {a * .9f, .074f, .068f, cloth},
                     {a, .076f, .073f, web},
                     {a + .047f, .05f, .061f, rubber},
                     {a + .075f, 0, 0, black}});
        Frame sleeve = bone(elbow, wrist);
        float b = glm::distance(elbow, wrist);
        // Cut the bands into the same rings as the cloth. Both sides
        // share every seam through the wrist bend, even at arm's length.
        const float sweep = b * (design == Courier ? .24f : design == Static ? -.25f
                                  : design == Afterimage ? .19f : 0.f);
        const vec3 trim = print(flare, light, black, stripe);
        loft(sleeve,
             {{-.037f, .055f, .058f, rubber},
              {0, .074f, .075f, web},
              {b * .19f, .083f, .076f, print(rust, flare, tape, black), 0, 0, sweep},
              {b * .23f, .078f, .072f, print(cloth, stripe, tape, stripe), 0, 0, sweep},
              {b * .31f, .079f, .074f, jacket, 0, 0, sweep},
              {b * .39f, .075f, .07f, trim, 0, 0, sweep},
              {b * .43f, .071f, .068f, print(rust, stripe, light, black), 0, 0, sweep},
              {b * .5f, .073f, .069f, trim, 0, 0, sweep},
              {b * .64f, .068f, .063f, jacket, 0, 0, sweep*.5f},
              {b * .72f, .067f, .061f, print(tape, stripe, stripe, black)},
              {b * .75f, .062f, .057f, print(black, light, black, stripe)},
              {b * .78f, .062f, .057f, print(tape, black, light, black)},
              {b * .91f, .057f, .053f, print(rust, flare, tape, rubber)},
              {b, .051f, .042f, rubber},
              {b + .026f, .026f, .022f, black}},
             true);
        const vec3 band = print(side < 0 ? tape : rust, stripe, black, stripe);
        const vec3 cuff = print(black, light, light, black);
        loft(sleeve,
             {{b - .067f, .059f, .055f, cuff},
              {b - .061f, .063f, .058f, rubber},
              {b - .052f, .063f, .058f, cuff},
              {b - .044f, .062f, .057f, band},
              {b - .034f, .062f, .058f, cuff},
              {b - .025f, .061f, .058f, design == Afterimage ? light : band},
              {b - .011f, .059f, .054f, cuff},
              {b, .055f, .046f, rubber}},
             true);
        // The cinch rides on the arm, so it travels with the cuff
        // through a grab. Two keeper loops secure the folded webbing.
        Frame strap = breakRoll(sleeve.shifted(0, 0, b - .038f), side * .51f);
        strap = strap.shifted(0, .057f, 0);
        loft<8>(strap, {{-.026f,.012f,.004f,black}, {-.021f,.02f,.009f,black},
                        {-.018f,.02f,.011f,tape}, {.016f,.02f,.011f,web},
                        {.021f,.019f,.009f,black}, {.025f,.016f,.003f,rubber}}, true);
        for (float end : {-1.f,1.f})
            rib(strap.shifted(.012f * end, .009f, 0), .003f, .003f, -.014f, .014f, tape);
        rib(strap.shifted(0, .0105f, 0), .008f, .003f, -.012f, .012f, rust);
        rib(strap.shifted(0, .013f, 0), .009f, .002f, -.005f, -.001f, black);
    }
    void glove(Frame h, float curl, float spread, float side, bool armed = false, float squeeze = 0) {
        const vec3 guard = print(flare, signal, light, black);
        const vec3 leather = print(rubber, signal, tape, rubber);
        const vec3 fingerBand = print(rust, light, stripe, light);
        loft(h,
             {{-.029f, .030f, .026f, black},
              {-.006f, .049f, .035f, leather},
              {.017f, .051f, .037f, print(web, light, black, stripe)},
              {.058f, .057f, .033f, leather},
              {.088f, .061f, .028f, black},
              {.106f, .05f, .023f, leather},
              {.113f, 0, 0, black}},
             true);
        // Stitched dorsal guard and high contrast flight chevron.
        loft<10>(h.shifted(0, .026f, 0),
                 {{.002f, .03f, .008f, black},
                  {.012f, .042f, .013f, black},
                  {.056f, .048f, .014f, guard},
                  {.069f, .049f, .012f, guard},
                  {.076f, .04f, .008f, rust},
                  {.084f, 0, 0, black}},
                 true);
        if (design != Sova)
            emblem(h.shifted(0, .0425f, .042f), .031f, .027f, .002f);
        else
            for (float a : {-1.f, 1.f})
                quad(h.at(0, .0425f, .054f), h.at(a * .029f, .041f, .029f), h.at(a * .029f, .041f, .016f),
                     h.at(0, .0425f, .04f), black);
        // Reinforced knuckle seams. Keep a clean negative space
        // between the chevron and the two rows of tack stitching.
        for (float sign : {-1.f, 1.f}) {
            for (int row = 0; row < 3; ++row) {
                float z = .034f + row * .011f;
                quad(h.at(sign*.034f,.038f,z), h.at(sign*.037f,.037f,z),
                     h.at(sign*.038f,.037f,z+.007f), h.at(sign*.035f,.038f,z+.007f), tape);
            }
            if (design == Sova)
                quad(h.at(0,.043f,.068f), h.at(sign*.02f,.041f,.052f),
                     h.at(sign*.02f,.041f,.046f), h.at(0,.043f,.061f), tape);
        }
        for (int k = 0; k < 4; k++) {
            float radius = .0157f - k * .00083f;
            float ratio = k == 3 ? .79f : k == 2 ? .96f : k == 1 ? 1.f : .925f;
            float lateral = (k - 1.5f) * .0282f;
            float fan = (k - 1.28f) * (.043f + .119f * spread);
            vec3 straight = unit(h.z + h.x * fan), x = unit(h.x - h.z * fan);
            auto rotated = [&](vec3 start, float a) -> Frame {
                return {start, x, h.y * cosf(a) + straight * sinf(a), straight * cosf(a) - h.y * sinf(a)};
            };
            float flex = curl * (.69f + k * .15f);
            if (armed)
                flex = k == 0 ? .435f + .137f * squeeze : 1.012f + .034f * squeeze + .022f * (k - 1);
            Frame finger = rotated(h.at(lateral, 0, .098f - .009f * abs(k - 1)), flex);
            float unitLen = .046f * ratio;
            loft<8>(finger,
                    {{-.021f, .017f, .018f, black},
                     {.002f, .016f, .020f, rubber},
                     {.014f, radius, .015f, print(web, signal, tape, stripe)},
                     {unitLen * .76f, radius, radius, black},
                     {unitLen * .95f, radius * .92f, radius * .96f, fingerBand},
                     {unitLen + .008f, .009f, .009f, black}},
                    true);
            const vec3 pad = print(k == 0 ? tape : flare, light, k % 2 ? black : stripe, stripe);
            Frame knuckle = finger.shifted(0, .0165f, -.004f);
            loft<8>(knuckle,
                    {{-.019f, 0, 0, black},
                     {-.016f, .012f, .008f, rubber},
                     {-.006f, .014f, .01f, pad},
                     {.005f, .0135f, .009f, pad},
                     {.014f, .010f, .006f, rust},
                     {.015f, 0, 0, black}},
                    true);
            rib(knuckle.shifted(0, .009f, 0), .009f, .002f, -.006f, -.002f, black);
            Frame mid = rotated(finger.at(0, 0, unitLen), flex * 2.15f + .077f);
            float length = .027f * ratio;
            loft<8>(mid, {{-.01f, radius * .68f, radius * .67f, black},
                          {0, radius, radius, rubber},
                          {length * .35f, radius, radius, web},
                          {length, radius * .88f, radius * .86f, black},
                          {length + .006f, .008f, .007f, rubber}});
            Frame tip = rotated(mid.at(0, 0, length), flex * 2.9f + .13f);
            loft<8>(tip, {{-.009f, radius * .63f, radius * .64f, black},
                          {0, radius * .9f, radius * .89f, black},
                          {.012f * ratio, radius * .88f, radius * .85f, k == 0 ? stripe : print(web, tape, light, rubber)},
                          {.021f * ratio, radius * .68f, radius * .68f, rubber},
                          {.025f * ratio, .005f, .006f, black},
                          {.027f * ratio, 0, 0, black}});
        }
        vec3 root = h.at(-.035f, -.013f, .024f);
        vec3 joint = h.at(-.079f - .012f * spread, -.034f - .018f * curl, .07f);
        vec3 tip = h.at(-.082f + .051f * curl - .017f * spread, -.05f - .02f * curl, .122f - .013f * curl);
        // Oppose the three wrapped fingers across the backstrap, with
        // the thumb pad braced under the breech rather than inside it.
        if (armed) {
            root = h.at(-.022f, -.018f, .001f);
            joint = h.at(-.049f, -.078f, .016f);
            tip = h.at(-.058f - squeeze * .0035f, -.081f, .073f);
        }
        float d = glm::distance(root, joint), l = glm::distance(joint, tip);
        loft<10>(bone(root, joint, h.y * side), {{-.011f, .023f, .019f, rubber},
                                                 {.02f, .025f, .022f, print(web, stripe, tape, stripe)},
                                                 {d * .74f, .019f, .019f, leather},
                                                 {d, .018f, .018f, black},
                                                 {d + .01f, .009f, .01f, rubber}});
        loft<10>(bone(joint, tip, h.y * side), {{-.011f, .015f, .014f, rubber},
                                                {0, .018f, .018f, rubber},
                                                {l * .28f, .018f, .017f, print(flare, light, black, stripe)},
                                                {l * .38f, .018f, .017f, print(tape, stripe, stripe, light)},
                                                {l * .53f, .017f, .017f, fingerBand},
                                                {l * .8f, .016f, .016f, black},
                                                {l, .012f, .012f, rubber},
                                                {l + .005f, 0, 0, black}});
    }
    // The dial is modelled on the rear pressure regulator. Its needle
    // follows the chamber as the breech returns after a shot.
    void dial(Frame d, float pressure) {
        loft<32>(d, {{-.008f, 0, 0, tape},
                     {-.008f, .034f, .034f, light},
                     {-.010f, .036f, .036f, black},
                     {-.010f, .039f, .039f, web},
                     {-.008f, .041f, .041f, tape},
                     {-.005f, .043f, .043f, black},
                     {.017f, .043f, .043f, rubber},
                     {.02f, .034f, .034f, rust}});
        auto hand = [&](float a, float from, float to, float root, float end, float z, vec3 ink) {
            vec3 pos = d.at(0, 0, z), v = d.x * sinf(a) + d.y * cosf(a), t = d.x * cosf(a) - d.y * sinf(a);
            quad(pos + v * from - t * root, pos + v * from + t * root, pos + v * to + t * end,
                 pos + v * to - t * end, ink);
        };
        for (int k = -8; k <= 8; k++) {
            bool large = k % 2 == 0;
            float w = large ? .00145f : .00082f;
            hand(k * .25f, large ? .0225f : .026f, .0315f, w, w, -.0086f, k >= 6 ? stripe : black);
        }
        hand(std::lerp(-1.72f, 1.21f, pressure), -.009f, .028f, .0033f, .0006f, -.0093f, black);
        loft(d, {{-.012f, 0, 0, black},
                 {-.012f, .004f, .004f, stripe},
                 {-.011f, .006f, .006f, black},
                 {0, .006f, .006f, black}});
    }
    // Outline the electrical paths and the muzzle burst with camera-facing
    // ribbons so that the paper highlights remain visible against a pale deck.
    void arcs(Frame muzzle, vec3 eye, const Game &g, float scale) {
        float power = ease(g.pulseFX / .14f) * scale;
        int tick = int(g.time * 38.f);
        vec3 view = unit(eye - muzzle.p);
        vec3 x = unit(glm::cross(muzzle.y, view)), y = glm::cross(view, x);
        for (int k = 0; k < 3; k++) {
            float a = k * 1.41f + .146f + .134f * sinf(tick * 1.82f + k);
            vec3 d = x * cosf(a) + y * sinf(a), across = glm::cross(view, d);
            auto stroke = [&](vec3 p, vec3 q, float width) {
                vec3 w = unit(glm::cross(q - p, view), x) * (.0048f * width * power);
                vec3 v = unit(q - p) * (.003f * power);
                quad(p + w - v, p - w - v, q - w + v, q + w + v, black);
                vec3 inset = unit(eye - (p + q) * .5f) * .003f;
                w *= .48f;
                quad(p + w + inset, p - w + inset, q - w + inset, q + w + inset, k % 2 ? light : stripe);
            };
            vec3 p = muzzle.p + d * .021f;
            for (int i = 1; i <= 9; i++) {
                float f = i / 9.f;
                float jitter = sinf(i * 15.3f + tick * 6.84f + k * 2.4f);
                float angle = cosf(i * 15.32f + tick * 4.15f + k);
                vec3 q = muzzle.p + muzzle.z * (.136f * f * scale) +
                         d * (power * (.023f + .158f * f + .009f * angle));
                q += across * (.024f * power * jitter);
                stroke(p, q, 1.05f - .038f * i);
                if (i == 5) {
                    vec3 v = q + (.041f * across + .024f * d) * power;
                    stroke(q, v, .71f);
                    stroke(v, v + (.022f * across + .057f * d) * power, .61f);
                }
                p = q;
            }
        }
    }
    void discharge(Frame muzzle, const Game &g, vec3 eye, int kind, float shotFX) {
        float flash = ease((shotFX - .072f) / .075f);
        if (flash > 0 && kind != Shotgun) {
            // Lines leave the actual ports. A short pressure cone, then
            // separating slivers, instead of a rotating screen-facing stamp.
            const float age = sat((.16f - shotFX) / .088f);
            const float expansion = ease(age * 3);
            const bool electric = kind == ArcCaster || kind == RailLance;
            const int count = kind == Flak ? 10 : electric ? 6 : kind == Harpoon ? 4 : 7;
            const float throwLength = kind == Flak ? .36f : electric ? .31f : .226f;
            const float width = kind == Flak ? .175f : kind == RailLance ? .075f : .109f;
            const float offset = .019f + age * age * .43f;
            const float throat = flash * (kind == Flak ? .068f : .03f);
            loft<8>(muzzle, {{offset, .008f, .008f, web},
                              {offset + .06f, throat, throat, electric ? light : stripe},
                              {offset + throwLength * .73f, throat * .58f, throat * .58f, light},
                              {offset + throwLength, 0, 0, tape}});
            const float phase = g.time - (.16f - shotFX);
            for (int k = 0; k < count; ++k) {
                float a = tau * k / count + .13f * sinf(phase * 51 + 4 * k);
                const vec3 radial = muzzle.x * cosf(a) + muzzle.y * sinf(a);
                const vec3 root = muzzle.at(0, 0, offset) + radial * (throat * .42f + .134f * age * age);
                const vec3 view = unit(eye - root);
                const float taper = .82f + .29f * sinf(phase * 29 + 7.3f * k);
                const vec3 tip = root + ((.51f + expansion) * width * radial +
                                 muzzle.z * (throwLength * (k % 2 ? .46f : .85f))) * (taper * flash);
                const vec3 edge = unit(glm::cross(view, tip - root), muzzle.y) * flash *
                                  (electric ? .010f : kind == Flak ? .029f : .019f);
                const vec3 mid = glm::mix(root, tip, .39f) + (electric ? 1.6f : 0.f) * edge;
                for (int layer = 0; layer < 2; ++layer) {
                    const vec3 lift = view * (.003f * layer);
                    const vec3 rib = edge * (layer ? .61f : 1.f);
                    quad(root + lift, mid + rib + lift, tip + lift, mid - rib + lift,
                         layer ? (electric || kind == Harpoon || k % 2 ? light : stripe) : black);
                }
            }
        }
        if (shotFX > 0) {
            float head = (.16f - shotFX) * 68;
            loft<6>(muzzle, {{max(.004f, head - 1.6f), .002f, .002f, stripe},
                             {head + .07f, .013f, .013f, light},
                             {head + .15f, 0, 0, stripe}});
        }
        if (g.pulseFX > 0)
            arcs(muzzle, eye, g, 1.f);
    }
#include "doublebarrel.inc"
#include "newguns.inc"
    void tool(Frame gun, const Game &g, float recoil, vec3 eye, int kind, float shotFX, bool rotary = false,
              float cycle = 1.f, float hand = -1.f) {
        if (kind == Shotgun && !rotary) {
            float closed = 1.f;
            doubleBarrel(gun, g, eye, -1.f, shotFX, 1.f, true, closed);
            return;
        }
        // A common insulated grip and trigger guard.
        Frame grip{gun.at(0, 0, .012f), gun.x, gun.z, -gun.y};
        loft(grip,
             {{.017f, .029f, .044f, rubber},
              {.092f, .027f, .035f, web, -.005f},
              {.183f, .027f, .036f, black, -.029f},
              {.192f, .032f, .041f, tape, -.03f},
              {.203f, .03f, .039f, black, -.03f},
              {.203f, 0, 0, rubber, -.03f}},
             true);
        // Spring-loaded trigger and a single forged guard with a swept return.
        loft<8>(gun, {{.026f,.009f,.006f,black,-.093f}, {.067f,.009f,.005f,web,-.1f},
                      {.103f,.009f,.005f,tape,-.099f}, {.113f,.009f,.006f,web,-.088f},
                      {.118f,.009f,.007f,black,-.046f}, {.118f,.009f,.006f,web,-.027f}});
        Frame blade = breakPitch(grip.shifted(0,.068f,.034f), -.29f * ease((shotFX - .048f) / .059f));
        loft<8>(blade, {{0,.009f,.008f,black}, {.019f,.007f,.005f,web,-.004f},
                        {.039f,.007f,.004f,tape,-.007f}, {.049f,.006f,.005f,web},
                        {.052f,0,0,black,.005f}});
        if (rotary) {
            // Door mount stripped down to the drive, six tubes and two bearings.
            loft<14>(gun,
                     {{-.196f, .058f, .064f, web},
                      {-.175f, .091f, .1f, rubber},
                      {-.128f, .108f, .105f, flare},
                      {-.109f, .106f, .104f, web},
                      {.039f, .101f, .098f, cloth},
                      {.046f, .109f, .105f, black},
                      {.065f, .096f, .092f, tape},
                      {.081f, .086f, .084f, rubber},
                      {.151f, .085f, .083f, web},
                      {.174f, .067f, .066f, black}},
                     true);
            for (int j = 0; j < 6; ++j) {
                float a = g.spin + j * tau / 6;
                auto tube = gun.shifted(.044f * cosf(a), .044f * sinf(a), 0);
                loft<10>(tube,
                         {{.137f, .019f, .019f, web},
                          {.24f, .018f, .018f, cloth},
                          {.55f, .015f, .015f, rubber},
                          {.59f, .018f, .018f, flare},
                          {.615f, .019f, .019f, black}},
                         true);
                if (j == ((g.rotaryClock - 1) / 8) % 6 && shotFX > .043f && shotFX <= .071f)
                    loft<6>(tube,
                            {{.61f, .009f, .009f, tape}, {.67f, .047f, .048f, flare}, {.87f, 0, 0, light}},
                            true);
            }
            for (float b : {.205f, .454f, .55f})
                loft<14>(gun,
                         {{b, .072f, .072f, web},
                          {b + .013f, .073f, .073f, flare},
                          {b + .022f, .071f, .071f, black}},
                         true);
            beltDrive(gun, g);
            return;
        }
        if (kind != Riveter) {
            Frame tip = gun;
            switch (kind) {
            case RailLance:
                lance(gun, cycle);
                tip = gun.shifted(0, 0, .487f);
                break;
            case ArcCaster:
                caster(gun, cycle, hand);
                tip = gun.shifted(0, 0, .414f);
                break;
            case Harpoon:
                winch(gun, cycle, hand);
                tip = gun.shifted(0, .069f, .584f);
                break;
            case Flak:
                scatter(gun, cycle, hand);
                tip = gun.shifted(0, 0, .346f);
                break;
            default:
                return;
            }
            discharge(tip, g, eye, kind, shotFX);
            return;
        }
        collator(gun, cycle, hand);
        Frame tank = gun.shifted(0, -.056f, .083f);
        loft<16>(tank, {{.008f, 0, 0, web},
                        {.021f, .029f, .029f, black},
                        {.043f, .039f, .039f, rust},
                        {.066f, .041f, .041f, flare},
                        {.071f, .043f, .043f, black},
                        {.081f, .043f, .043f, tape},
                        {.174f, .041f, .041f, stripe},
                        {.183f, .042f, .042f, black},
                        {.203f, .034f, .034f, cloth},
                        {.217f, .014f, .014f, rubber},
                        {.217f, 0, 0, black}});
        // Two-tone die cast receiver with a reciprocating steel slide.
        loft(gun,
             {{-.079f, 0, 0, rubber},
              {-.079f, .045f, .048f, black},
              {-.067f, .054f, .055f, rubber},
              {-.058f, .057f, .055f, flare},
              {-.048f, .057f, .055f, black},
              {.062f, .057f, .055f, flare},
              {.07f, .056f, .054f, tape},
              {.088f, .055f, .05f, black},
              {.184f, .055f, .05f, rust},
              {.197f, .053f, .048f, tape},
              {.211f, .047f, .045f, black},
              {.211f, 0, 0, rubber}},
             true);
        Frame slide = gun.shifted(0, .027f, -.048f * stroke(cycle, .01f, .19f, .32f, .79f));
        rib(slide, .052f, .036f, -.032f, .174f, web);
        rib(slide.shifted(0, .033f, 0), .023f, .005f, -.023f, .164f, black);
        for (int i = 0; i < 5; i++)
            rib(slide.shifted(0, .038f, .018f * i), .019f, .004f, -.017f, -.009f, web);
        for (float side : {-1.f, 1.f}) {
            Frame plate = gun.shifted(.057f * side, .006f, 0);
            rib(plate, .006f, .023f, -.039f, .047f, black);
            for (int k = 0; k < kind; k++) {
                float z = -.014f + .019f * k;
                quad(plate.at(.0065f * side, -.014f, z - .009f), plate.at(.0065f * side, .014f, z),
                     plate.at(.0065f * side, .014f, z + .011f), plate.at(.0065f * side, -.014f, z + .002f),
                     light);
            }
            Frame bolt = slide.shifted(.053f * side, -.015f, 0);
            rib(bolt, .011f, .012f, .085f, .168f, black);
            rib(bolt, .013f, .012f, .092f, .104f, tape);
            // Rear iron sight.
            rib(gun.shifted(.016f * side, .071f, 0), .006f, .012f, -.046f, -.032f, rubber);
            rib(gun.shifted(.016f * side, .077f, 0), .003f, .003f, -.047f, -.043f, light);
        }
        dial(gun.shifted(0, 0, -.084f), 1 - sat(stroke(cycle, .005f, .18f, .31f, .90f) + g.pulseFX / .4f));
        const float length = .405f;
        Frame tube = gun.shifted(0, 0, -.021f * recoil);
        loft<16>(tube, {{.178f, .031f, .031f, web},
                        {.227f, .031f, .031f, rubber},
                        {length - .05f, .027f, .027f, cloth},
                        {length - .043f, .033f, .033f, black},
                        {length - .036f, .033f, .033f, stripe},
                        {length - .013f, .033f, .033f, rubber},
                        {length - .008f, .034f, .034f, tape},
                        {length, .032f, .032f, black},
                        {length, .021f, .021f, web}});
        constexpr int vents = 6;
        for (int k = 0; k < vents; k++) {
            float z = .207f + .022f * k;
            loft<12>(tube, {{z, .029f, .029f, black},
                            {z + .003f, .036f, .036f, black},
                            {z + .014f, .036f, .036f, web},
                            {z + .017f, .028f, .028f, black}});
        }
        rib(gun.shifted(0, .042f, 0), .006f, .019f, length - .052f, length - .038f, black);
        rib(gun.shifted(0, .058f, 0), .003f, .004f, length - .053f, length - .045f, stripe);
        discharge(tube.shifted(0, 0, length), g, eye, kind, shotFX);
    }
#include "falcon.inc"
#include "helm.inc"
#include "salvageWeapon.inc"
#include "katana.inc"
#include "talons.inc"
#include "wingsuit.inc"
    // Hinged flight yoke with two keyed grips. Its push rod stays
    // seated at the floor while the hub rolls and pitches under load.
    void flightYoke(const sova::Controls &c) {
        const vec3 pivot = c.seat * vec3(0, .018f, -.739f);
        const vec3 hinge = c.hub + c.seat * vec3(0, -.146f, -.107f);
        linkBar(pivot, hinge, .035f, web);
        linkBar(hinge, c.hub, .043f, rubber);
        const Frame dial{c.hub, c.wheel[0], c.wheel[1], -c.wheel[2]};
        loft<14>(dial, {{-.036f,0,0,tape}, {-.036f,.039f,.039f,tape}, {-.031f,.056f,.056f,black},
                        {-.023f,.066f,.066f,flare},{.011f,.068f,.068f,rubber},{.049f,.052f,.052f,web},
                        {.053f,0,0,rubber}});
        for (float s : {-1.f, 1.f}) {
            const vec3 lower = c.grip(s) - dial.y * .099f;
            linkBar(c.hub, lower, .023f, web);
            const Frame stem{lower,dial.x,dial.z,dial.y};
            loft<10>(stem, {{-.024f,0,0,black},{-.019f,.035f,.036f,web},
                            {.009f,.039f,.037f,rubber},{.02f,.026f,.027f,black},
                            {.167f,.025f,.027f,web},{.172f,.029f,.031f,tape},
                            {.189f,.032f,.033f,rubber},{.21f,.028f,.032f,black},
                            {.216f,.018f,.018f,flare},{.218f,0,0,stripe}},true);
            rib(stem.shifted(0,-.031f,.19f), .012f,.006f,-.009f,.009f,flare);
            rib(breakRoll(dial.shifted(.012f*s,0,-.038f),.65f*s),.005f,.023f,-.001f,.001f,black);
        }
    }

    // Right support grip mechanically tied to the six-barrel receiver.
    Frame secondGrip(Frame gun) {
        const vec3 p = gun.at(.355f, -.046f, -.049f);
        linkBar(gun.at(.068f, -.041f, -.046f), p, .023f, web);
        linkBar(gun.at(.069f, .006f, .124f), p, .014f, rubber);
        const Frame handle{p, gun.x, gun.z, -gun.y};
        loft<10>(handle, {{-.027f,0,0,web}, {-.027f,.035f,.037f,black},
                          {.012f,.037f,.041f,web}, {.028f,.026f,.032f,rubber},
                          {.156f,.026f,.032f,black},{.164f,.033f,.036f,tape},
                          {.178f,.031f,.036f,black}, {.179f,0,0,web}}, true);
        return {p + .021f * gun.y, gun.x, gun.y, gun.z};
    }

    static float bodyYaw(const Game &g) {
        float focus = g.panelFocus();
        return focus ? g.yaw + focus * std::remainder(g.foes[g.ride].yaw - g.yaw, tau) : g.yaw;
    }
    void build(Renderer &r, const Game &g, float gait, float u, float vault) {
        bool sonic = runnerSelected(r.avatar) && r.form > 0;
        float form = sonic ? 0.f : ease(r.form);
        const float focus = g.panelFocus();
        const mat3 turn = mat3(Y(bodyYaw(g))), inverse = glm::transpose(turn);
        const bool third = r.following, chasePilot = third && !sonic;
        const float touchdown = chasePilot ? sova::landing(g) : 0;
        const bool station = g.flyingLift() || g.onRail();
        const bool winching = g.aboard() && !station;
        const float slash = g.aboard() ? 1.f : sova::cutProgress(g);
        const bool canSpread = !g.aboard() && !sonic && form < .01f && g.ride < 0 && g.mantle < 0 && (!chasePilot || g.floor < 0);
        const float spreadWing = canSpread ? ease(g.wingPose) * (1 - touchdown) * ease((slash - .8f) / .2f) : 0.f;
        const mat3 view(X(g.pitch) * Z(.5f * g.roll));
        vec3 eye = third ? vec3(0, g.eyeHeight(), 0) : inverse * (r.eye - g.p);
        float phase = gait * tau / 4.7f;
        float run = ease(g.speed / 12.f);
        float dash = ease(g.dashFX / .34f), dashFold = g.floor >= 0 ? dash : 0;
        const float slide = !sonic && form < .01f ? g.slidePose : 0;
#ifdef SLIPSTREAM_VR
        if(r.stereo && !third) eye=inverse*(r.stereo->center-g.p);
#endif
        const float chatter = .006f * sinf(g.time * 47.f + phase) * run;
        float air = g.airborne;
        float glide = !sonic && form < .01f ? spreadWing : g.gliding ? ease(.42f - g.velocity.y * .34f) : 0;
        float dive = g.diving ? ease(.4f - g.velocity.y * .075f) : 0;
        bool grab = g.mantle >= 0;
        bool riding = g.ride >= 0 && !g.clinging;
        // Low lips are stepped over. For a deep catch the fingers plant
        // first, then the palms release as the shoulders pass over the lip.
        float lock = grab ? (g.pulling ? 1 - ease((u - .26f) / .41f) : 1.f) : 0;
        float high = ease((-g.pitch - .24f) * 1.6f);
        float breath = .006f * sinf(g.time * 3.2f);
        float duck = max(0.f, 1.63f - eye.y);
        vec3 hips{.015f * run * sinf(phase), .934f - duck * .86f - .09f * air,
                  .109f + .046f * high + .105f * dashFold};
        vec3 chest = eye + vec3(0, -.265f, .205f + .079f * high);
        chest.y += breath;
        if (!third) {
            hips.y -= .105f * g.weight;
            chest += vec3(.034f * g.lean, -.042f * g.weight, .032f * g.rush);
        }
        if (riding) {
            hips.y = min(hips.y, .714f + .027f * sinf(g.rideTime * 14.1f));
            hips.z = .149f;
        }
        // Roll onto the hip while the legs swing ahead. Counter-rotate the
        // shoulder line to keep the weapon independent of the lower body.
        hips = glm::mix(hips, vec3(-.042f + .024f * g.lean, .275f + chatter, -.178f), slide);
        chest = glm::mix(chest, vec3(.048f + .033f * g.lean, .607f + breath, .078f), slide);
        runner.firstPerson = !third;
        sova::Pose pilot;
        if (chasePilot || station) {
            pilot = sova::solve(g, inverse, spreadWing, slide, touchdown);
            hips = pilot.hips;
            chest = pilot.chest;
            if (chasePilot)
                flightRig(pilot, spreadWing);
            if (spreadWing > .01f) {
                // Both seams share the actual leg anchors as the pilot
                // banks. Bow only the free hem between the boots.
                auto tail = [&](float t, float v) {
                    const auto &a = pilot.left, &b = pilot.right;
                    vec3 root = glm::mix(a.hip, b.hip, t);
                    vec3 tip = glm::mix(a.ankle, b.ankle, t);
                    const float bow = sinf(t * tau * .5f) * v * spreadWing;
                    return glm::mix(root, tip, v * spreadWing) +
                           pilot.sailNormal * (bow * (.058f + .016f * sinf(g.time * 24.f + t * 5.f)));
                };
                for (int n = 0; n < 8; ++n) {
                    float a = n * .125f, b = a + .125f;
                    vec3 cell = n == 3 || n == 4 ? rust : n == 1 || n == 6 ? tape : flare;
                    cell = print(cell, n == 0 || n == 7 ? light : stripe,
                                 n == 3 || n == 4 ? black : light, n == 1 || n == 6 ? stripe : black);
                    quad(tail(a, 0), tail(b, 0), tail(b, .958f), tail(a, .958f), cell);
                    quad(tail(a, .958f), tail(b, .958f), tail(b, 1), tail(a, 1), web);
                }
            }
        } else if (third) {
            // Compress into landings and pitch the centre of mass ahead of
            // the planted shoe. The head follows the gaze independently.
            const float stride = run * (1 - air);
            float crouch = .078f * g.slam + .11f * dashFold + .085f * air + (riding ? .115f : 0);
            float lean = -.10f - .37f * run - .19f * glide - .21f * dash - .44f * dive;
            runner.centre = {.029f * stride * sinf(phase),
                             .647f + breath + .034f * stride * sinf(2 * phase) - crouch,
                             -.066f * run - .038f * dash};
            runner.body = mat3(X(lean) * Z(.58f * g.roll) * Y(.19f * stride * sinf(phase))) * 1.5f;
            runner.head = mat3(X(.43f * g.pitch + .29f * lean) * Z(.79f * g.roll)) * 1.5f;
        } else if (sonic) {
            runner.centre = glm::mix(hips, chest, .43f);
            runner.body = glm::mat3_cast(glm::quat(up, unit(chest - hips))) * 2.14f;
        } else
            harness(hips, chest);
        if (form > .01f)
            breastplate(hips, chest, form);
        if (g.flyingLift())
            flightYoke(sova::controls(g, inverse));
        Frame supportGrip{};
        const bool launcherVisible = !g.aboard() && (g.summon > 0 || g.rocketFX > 0) && !g.clinging && !grab;
        const bool rotary = g.onRail() ||
            (!g.aboard() && g.rotorHeat > .01f && !g.inCabin() && !grab && !launcherVisible);
        const int rightKind = !g.aboard() && g.weapon ? g.run.rightGun() : 0;
        const int left = !g.aboard() && (!rightKind || g.run.leftGun()) ? g.weapon : 0;
        // Build the armed side first so a free hand can reach the exact
        // shell rims on either side. No cached pose to go stale after a rewind.
        ShellLoad assist{};
        const bool canLoad = !third && !sonic && !grab && !riding && !g.clinging && !rotary &&
                             !launcherVisible && slash >= 1 && form < .01f &&
                             ((left == Shotgun && !rightKind) || (!left && rightKind == Shotgun));
        const float first = canLoad && rightKind ? 1.f : -1.f;
        for (float s : {first, -first}) {
            const bool reachHand = g.leftReach() ? s < 0 : s > 0;
            const bool braceHand = g.rightOnly() ? s < 0 : s > 0;
            const bool launcherHand = launcherVisible && s < 0;
            const int kind = s < 0 ? left : rightKind;
            const bool sword = s > 0 && slash >= .056f && slash < .862f;
            const bool armed = !sword && (launcherHand || (rotary ? s < 0 : kind > 0)) &&
                               !g.clinging && focus < .05f && !g.dead && !g.won &&
                               (!grab || (g.hands == (s < 0 ? 2 : 1) && !g.pulling));
            Frame gun{};
            float gripStrength = 1.f, squeeze = 0.f;
            if (armed) {
                const float shotFX = s > 0 && left ? g.altShotFX : g.shotFX;
                // Obtain the live camera axes after bob, bank and pitch. The bore
                // converges with the reticle 16 metres out from the eye.
                mat4 rows = glm::transpose(r.vp);
                vec3 x = inverse * unit(vec3(rows[0])), y = inverse * unit(vec3(rows[1])),
                     f = inverse * unit(vec3(rows[3]));
                // The observer can orbit a partner without steering their
                // barrel. Aim and recoil stay in the firing pilot's frame.
                if (chasePilot) {
                    const mat3 aim = inverse * mat3(Y(g.yaw) * X(g.pitch));
                    x = aim[0];
                    y = aim[1];
                    f = -aim[2];
                }
                const float age = .16f - shotFX;
                const bool twin = kind == Shotgun && !launcherHand && !rotary;
                const float push = stroke(age, 0, .018f, .022f, .116f);
                const float settle = stroke(age, .07f, .113f, .117f, .16f);
                const float strength = r.sky.smooth() && !third ? .5f : 1.f;
                const float kick = rotary ? sova::rotaryKick(g)
                             : launcherHand ? ease((g.rocketFX - .245f) / .175f)
                             : third ? (kind == Riveter ? push : ease(shotFX / .16f))
                             : twin ? 0.f : strength * (push - .16f * settle);
                squeeze = rotary ? g.rotorHeat : launcherHand ? kick : ease((shotFX - .048f) / .059f);
                vec3 origin;
                if (!third) {
                    const vec3 offset = gripOffset(r, twin, s);
                    origin = eye + x * (offset.x - .014f * run * sinf(phase) + .035f * g.lean) +
                             y * (offset.y + breath - .17f * vault + .011f * run * cosf(phase * 2) + .015f * kick) +
                             f * (-offset.z - (rotary ? .054f : kind == Riveter ? .069f : .031f) * kick);
                    origin += y * (.052f * g.weight - .051f * g.rush - .032f * g.tuck) +
                              f * (.032f * g.lean - .05f * g.rush);
                    if (g.hitCue.remaining > 0 && r.rewindPhase < 0) {
                        const float deflect = g.hitCue.flinch() * (r.sky.smooth() ? .42f : 1.f);
                        const float side = glm::dot(g.hitCue.direction, unit(vec3(rows[0])));
                        origin -= (x * (.056f * side) + y * .081f + f * .037f) * deflect;
                    }
                    if (grab)
                        origin -= f * .104f + y * .04f;
                } else
                    origin = chaseWeapon(g, sonic, s) + y * (.024f * kick) - f * ((rotary ? .081f : .04f) * kick);
                const float stow = s < 0 ? stroke(slash, 0, .13f, .58f, .94f)
                                         : stroke(slash, 0, .056f, .862f, 1);
                origin += (x * (.132f * s) - y * .422f - f * .156f) * stow;
                if (launcherHand && !g.summon)
                    origin -= y * .42f * (1 - ease(g.rocketFX / .13f));
                vec3 bore = unit(eye + f * 16.f - origin +
                                 y * ((rotary ? .79f : kind == 1 && !launcherHand ? 1.52f : .47f) * kick));
                vec3 transverse = unit(glm::cross(bore, y));
                gun = {origin, transverse, glm::cross(transverse, bore), bore};
                if (stow)
                    gun = breakPitch(gun, -.93f * stow);
                if (launcherHand)
                    gun = launcher(gun, g, eye, third);
                else if (kind == Shotgun && !rotary) {
                    const float cycle = 1.f - sat((s > 0 ? g.altCool : g.cool) / g.primaryDuration(kind));
                    doubleBarrel(gun, g, eye, s, shotFX, cycle, third, gripStrength,
                                 canLoad ? &assist : nullptr, strength);
                }
                else {
                    const float cycle = rotary ? 1.f :
                        1.f - sat((s > 0 ? g.altCool : g.cool) / g.primaryDuration(kind));
                    if (!rotary) {
                        if (!third) {
                            // Fast rear impulse, then rise at the wrist. The action
                            // cycles independently and can carry over into recovery.
                            const float arc = strength * (stroke(age, .006f, .036f, .041f, .137f)
                                                        - .11f * stroke(age, .099f, .139f, .143f, .16f));
                            const float weight = kind == Flak ? .159f : kind == RailLance ? .136f :
                                                 kind == Harpoon ? .098f : kind == ArcCaster ? .055f : .024f;
                            gun = breakPitch(breakRoll(gun, -s * weight * arc * .42f), weight * arc);
                            gun.p -= gun.z * (.209f * weight * kick);
                        }
                        gun = handle(gun, kind, cycle, s, third);
                    }
                    else
                        gun = breakRoll(gun, .065f * g.rotorHeat * sinf(g.spin));
                    tool(gun, g, kick, eye, kind, shotFX, rotary, cycle, s);
                    if (g.onRail())
                        supportGrip = secondGrip(gun);
                }
            }
            const auto &limb = s < 0 ? pilot.left : pilot.right;
            const float leader = s * sinf(phase + .47f);
            float push = 0, angle;
            vec3 hip = hips + right * s * .105f, ankle, support = up;
            if (chasePilot || station) {
                hip = limb.hip;
                ankle = limb.ankle;
                angle = limb.pitch;
                support = limb.support;
                if (riding) {
                    const auto &mount = g.foes[g.ride];
                    support = inverse * mat3(Y(mount.yaw) * X(mount.pitch) * Z(mount.bank)) * up;
                }
            } else {
                // Planted phase travels the same distance as the runner. The rear leg
                // folds beneath the seat while the leading boot comes over a gap.
                float p = gait / 4.7f + (s > 0 ? 0 : .5f);
                p -= floorf(p);
                float swing = clamp((p - .18f) / .82f, 0.f, 1.f);
                push = sinf(3.141593f * swing);
                float z = std::lerp(.5f, -.346f, ease(swing)) + .22f * sinf(swing * tau);
                if (p < .18f)
                    z = -.346f + p * 4.7f;
                ankle = {s * .143f, .098f, -.145f + s * .054f};
                ankle = glm::mix(
                    ankle, vec3(s * .121f, .098f + push * (.323f + .117f * cosf(swing * 3.141593f)), z), run);
                angle = run * push * std::lerp(-.82f, .08f, ease((swing - .36f) / .38f));
                float tuck = 1 - sat(-g.velocity.y * .13f);
                vec3 flying{s * (.19f + .09f * glide), .21f + .24f * tuck + .145f * leader,
                            .067f - .37f * leader + .25f * dive};
                ankle = glm::mix(ankle, flying, air);
                angle = std::lerp(angle, -.48f + leader * .41f, air);
                ankle = glm::mix(ankle, vec3(s * .146f, .117f, -.55f - s * .085f), dashFold);
                if (slide > 0) {
                    // Extend the right heel first, then absorb the load through
                    // the bent left knee. Rotate the toes up clear of the deck.
                    float extend = ease(slide * (s > 0 ? 1.32f : 1.f));
                    vec3 heel = s > 0 ? vec3(.213f, .111f, -1.013f) : vec3(-.247f, .11f, -.789f);
                    heel.x += .027f * g.lean;
                    heel.y += chatter * s + (.083f + .043f * s) * sinf(slide * tau * .5f);
                    ankle = glm::mix(ankle, heel, extend);
                    angle = std::lerp(angle, (s > 0 ? 1.19f : .91f) + 2 * chatter, extend);
                }
                if (riding) {
                    // A staggered low stance, front foot turned slightly out.
                    auto &mount = g.foes[g.ride];
                    support = inverse * mat3(Y(mount.yaw) * X(mount.pitch) * Z(mount.bank)) * up;
                    ankle = {s * .102f, 0, -.044f + s * .215f};
                    ankle.y = (.093f - glm::dot(support, ankle)) / max(.6f, support.y);
                    angle = 0;
                }
            }
            if (!chasePilot && !station && g.floor >= 0) {
                auto &m = g.fleet[g.floor].pose;
                vec3 local = m.local(g.p + turn * vec3(ankle.x, 0, ankle.z));
                float h = roof(g.fleet[g.floor].hull(), local.x, local.z);
                if (h > -5) {
                    support = inverse * m.rot[1];
                    float y = (h - local.y) / max(.6f, support.y);
                    ankle.y += clamp(y, -.125f, .125f);
                }
            }
            auto &side = s < 0 ? runner.left : runner.right;
            if (sonic) {
                side.hip = hip;
                float scale = 1.43f;
                side.shoe =
                    glm::mat3_cast(glm::quat(up, unit(support, up))) * mat3(Y(-s * .084f) * X(angle)) * scale;
                // The imported ankle sits 13 cm above the sole in bind space.
                side.ankle = ankle + support * (scale * .13f - .098f) + right * (.028f * s);
                if (third) {
                    side.hip = runner.centre + runner.body * vec3(s * .0526f, -.1094f, 0);
                    if (g.floor >= 0) {
                        side.ankle.z += .116f * (1 - run);
                        side.ankle.y += .052f * push * run;
                    }
                    if (air > 0 && !riding) {
                        vec3 reach = side.ankle - side.hip;
                        side.ankle = glm::mix(side.ankle,
                                              side.hip + unit(reach) * min(.407f, glm::length(reach)), air);
                    }
                    side.knee = bend(side.hip, side.ankle, .143f, .176f, forward + right * s * .17f);
                } else
                    side.knee = bend(hip, side.ankle, .35f, .43f, forward + right * s * .21f);
            } else if (form > .01f)
                talonLeg(hip, ankle, s, angle, support, form);
            else if (chasePilot || station) {
                vec3 knee = bend(hip, ankle, .445f, .445f, limb.kneePole);
                leg(hip, ankle, s, angle, support, slide, &knee, limb.toeYaw);
            } else
                leg(hip, ankle, s, angle, support, slide);
            // The leading arm opposes the leading knee. Tuck the wrists for
            // speed and spread the fingers at the apex of a glide.
            float pump = s * sinf(phase + .63f);
            vec3 shoulder = chest + right * (s * .218f) + vec3(0, -.035f, -.055f);
            vec3 wrist = eye + vec3(s * .408f, -.509f + breath + s * .009f, -.417f);
            vec3 sprint = eye + vec3(s * (.339f - .055f * pump), -.49f + .139f * pump, -.271f - .221f * pump);
            wrist = glm::mix(wrist, sprint, run);
            vec3 leap =
                eye + vec3(s * (.418f + .139f * glide), -.405f + .052f * leader, -.445f - .054f * leader);
            wrist = glm::mix(wrist, leap, air);
            wrist = glm::mix(wrist, eye + vec3(s * .286f, -.342f, -.544f), dive);
            wrist = glm::mix(wrist, eye + vec3(s * .351f, -.377f + .055f * s, -.446f - .082f * s), dash);
            wrist += vec3(.023f * s, -.062f, .11f) * vault;
            wrist += vec3(.046f * s, -.085f, .096f) * high;
            vec3 direction =
                unit(vec3(s * (-.26f + .33f * glide), -.12f + .21f * pump * run + .12f * air, -1));
            vec3 normal = unit(vec3(s * (.25f + .54f * run) * (1 - .9f * air), 1, 0));
            if (riding) {
                wrist =
                    eye + vec3(s * .481f, -.411f + sinf(g.rideTime * 11.3f) * .021f * s, -.388f + s * .081f);
                direction = unit(vec3(s * .17f, .03f, -1));
                normal = up;
            }
            if (chasePilot || station) {
                shoulder = limb.shoulder;
                wrist = limb.wrist;
                direction = limb.fingers;
                normal = limb.knuckles;
                if (reachHand && !grab && !riding && !g.clinging) {
                    float offer = g.readyHand * (1 - spreadWing);
                    wrist = glm::mix(wrist, shoulder + vec3(s * .072f, .091f, -.575f), offer);
                    direction = unit(glm::mix(direction, vec3(-s * .12f, .27f, -1), offer));
                    normal = unit(glm::mix(normal, up, offer));
                }
            }
            if (slide > 0) {
                // Support the slide with the empty palm. Preserve both
                // firing shoulders while dual-wielding.
                if (braceHand && !armed) {
                    vec3 brace(s * .442f + .04f * g.lean, .051f + abs(chatter), -.408f + chatter * 3);
                    vec3 n = up;
                    if (const auto ground = sova::footprint(g, inverse, brace); ground.found) {
                        n = ground.normal;
                        brace = ground.point + n * brace.y;
                    }
                    shoulder += slide * vec3(0, -.071f, -.084f);
                    float plant = ease((slide - .12f) / .88f);
                    wrist = glm::mix(wrist, brace, plant);
                    vec3 drag = forward + right * (s * .29f);
                    direction = unit(glm::mix(direction, drag - n * (glm::dot(drag, n) + .071f), plant));
                    normal = unit(glm::mix(normal, n, plant));
                } else if (!armed) {
                    wrist = glm::mix(wrist, eye + vec3(s * .426f, -.313f + chatter, -.419f), slide);
                    direction = unit(glm::mix(direction, vec3(-s * .13f, .24f, -1.f), slide));
                    normal = unit(glm::mix(normal, vec3(s * .45f, .77f, 0), slide));
                }
            }
            float pulse = braceHand && !armed && !grab && !g.dead && !g.won
                              ? ease(g.pulseFX / .14f) * ease((.42f - g.pulseFX) / .095f)
                              : 0;
            wrist = glm::mix(wrist, eye + vec3(s * .311f, -.341f, -.522f), pulse);
            direction = unit(glm::mix(direction, vec3(s * .143f, .31f, -1.f), pulse));
            normal = unit(glm::mix(normal, vec3(-s * .154f, 1, .28f), pulse));
            wrist += form * (1 - pulse) * vec3(-s * (.050f + .065f * glide), .076f + .064f * glide, -.07f);
            if (chasePilot) {
                wrist = glm::mix(wrist, shoulder + vec3(s * .061f, .039f, -.57f), pulse);
            } else if (third && sonic) {
                shoulder = runner.centre + runner.body * vec3(s * .094f, .0646f, 0);
                vec3 idle(s * .152f, -.264f + breath, -.031f);
                vec3 drive(s * .152f, -.105f + .069f * pump, .027f - .34f * pump);
                vec3 flyingArm(s * (.299f + .075f * glide), -.058f + .071f * leader, .12f + .078f * leader);
                vec3 sweep = glm::mix(glm::mix(idle, drive, run), flyingArm, air);
                if (riding)
                    sweep = {s * .341f, -.03f, s * .155f};
                sweep = glm::mix(sweep, vec3(s * .138f, -.07f, .299f), max(dash, dive));
                wrist = shoulder + glm::mix(sweep, vec3(-s * .052f, .025f, -.355f), pulse);
                direction = unit(wrist - shoulder + up * (.33f * run * (1 - air) * pump));
                normal = unit(right * s * .8f + up * .35f + forward * .55f);
                if (abs(glm::dot(normal, direction)) > .94f)
                    normal = abs(direction.y) > .9f ? forward : up;
            } else if (sonic) {
                float deploy = ease(r.form);
                wrist += (1 - pulse) * vec3(-s * (.077f + .052f * glide),
                                            .092f + .05f * glide - .21f * (1 - deploy), -.065f);
            }
            // The leading glove opens before the fingers take weight.
            if (!third && !grab) {
                wrist += vec3(-.038f * g.lean, .10f * g.weight + .058f * g.tuck, -.045f * g.weight);
                if (reachHand && !g.clinging) {
                    float offer = g.readyHand;
                    wrist = glm::mix(wrist, eye + mat3(X(g.pitch)) * vec3(s * .267f, -.176f, -.516f), offer);
                    direction = unit(glm::mix(direction, mat3(X(g.pitch)) * vec3(-s * .19f, .32f, -1.f), offer));
                    normal = unit(glm::mix(normal, vec3(.54f * s, .8f, 0), offer));
                }
            }
            if (spreadWing > 0) {
                const vec3 target = third ? limb.wingTip : eye + view * vec3(s * .522f, -.174f, -.549f);
                const float deploy = spreadWing * (1 - pulse);
                wrist = glm::mix(wrist, target, deploy);
                direction = unit(glm::mix(direction, third ? s * pilot.across + forward * .18f
                                                           : view * vec3(s * .59f, .084f, -1), deploy));
                normal = unit(glm::mix(normal, third ? pilot.sailNormal : view * up, deploy));
            }
            float reach = (g.pulling || (g.hands & (s > 0 ? 2 : 1))) ? lock : 0;
            if (grab) {
                const Pose &m = g.fleet[g.mantle].pose;
                vec3 contact = inverse * (m.world(g.lip) - g.p);
                if (g.rung > 0 && !g.pulling) {
                    float u = 1.f - g.shiftTime / Game::handTime;
                    if (g.hands & (s > 0 ? 2 : 1))
                        contact = inverse * (m.world(glm::mix(g.lastLip, g.lip, ease(u * 1.65f))) - g.p);
                    else if (!chasePilot && !armed) {
                        float floatHand = ease((u - .18f) * 1.3f);
                        wrist = glm::mix(wrist, eye + vec3(s * .32f, -.36f + .28f * floatHand, -.34f), .92f);
                        direction = unit(vec3(-s * .21f, .54f, -.83f));
                    }
                }
                vec3 aim = g.haul - (chasePilot ? g.lip : g.hook);
                aim.y = 0;
                vec3 edgeForward = inverse * m.rot * unit(aim, forward);
                vec3 edgeUp = inverse * m.rot[1];
                vec3 tangent = unit(glm::cross(edgeForward, edgeUp));
                vec3 planted = contact + tangent * (s * .237f) - edgeForward * .082f + edgeUp * .042f;
                if (chasePilot) {
                    // The view can turn freely. Keep the glove on the same
                    // lip in deck space until the shoulder passes over it.
                    const bool transfer = sova::changesRail(g);
                    if (g.rung)
                        planted += .064f * edgeUp;
                    if (transfer) {
                        // The trailing hand bears weight until the reaching
                        // hand passes it. Keep the glove on the moving rail,
                        // even as both hips rise a full rung.
                        const float shift = g.pulling ? 2.45f * u : 1 - g.shiftTime / Game::handTime;
                        const float pass = ease((shift - .045f) / .52f);
                        if (!(g.hands & (s > 0 ? 2 : 1)) && !g.weapon) {
                            planted = inverse * (m.world(g.lastLip) - g.p) +
                                      tangent * (s * .237f) - edgeForward * .082f + edgeUp * .106f;
                            reach = 1 - pass;
                        } else if (!g.weapon)
                            reach *= pass;
                    } else if (g.rung)
                        reach *= ease(g.gripAge / .085f);
                    if (transfer && g.pulling) {
                        // Press the palm down through the top-out, then
                        // let go as the shoulder moves over the rim.
                        reach *= 1 - ease((u - .31f) / .21f);
                    } else
                        reach *= 1 - ease((u - .17f) / .27f);
                    shoulder += reach * (.046f * edgeForward + .068f * edgeUp);
                } else {
                    // In the eye view a turn along the rail can put the
                    // forearm across the reticle and the opposite gun.
                    // Keep the palm on the rail, then fold the wrist away
                    // as the anchor passes out of view.
                    if (!third && g.weapon) {
                        float across = max(0.f, .118f - s * planted.x) / max(.4f, tangent.x);
                        planted += tangent * (s * min(.32f, across));
                        reach *= ease((s * planted.x + .14f) / .22f);
                    }
                    reach *= ease((-planted.z - .032f) / .15f) * ease((-edgeForward.z + .05f) / .62f);
                    shoulder += reach * edgeForward * .121f;
                }
                vec3 delta = planted - shoulder;
                float len = glm::length(delta);
                // Keep elbow reach bounded. Deep catches can begin out of reach
                // while the player is still flying toward the edge.
                if (!chasePilot)
                    reach *= g.rung ? .98f : 1 - .67f * ease((len - .81f) / .33f);
                if (len > .682f)
                    planted = shoulder + delta * (.682f / len);
                wrist = glm::mix(wrist, planted, reach);
                direction = unit(
                    glm::mix(direction, edgeForward + edgeUp * .06f - tangent * s * .095f, reach), forward);
                normal = unit(glm::mix(normal, edgeUp, reach), up);
            }
            bool snatch = reachHand && g.lootFX > 0 && !grab;
            if ((g.clinging && (reachHand || g.tearing)) || snatch) {
                float amt = snatch ? ease(g.lootFX / .25f) : 1.f;
                if (!third)
                    shoulder += vec3(0, .098f, -.168f) * amt;
                vec3 delta =
                    inverse * ((snatch ? g.lootPoint : g.grabPoint) - g.p) + right * s * .04f - shoulder;
                vec3 dir = unit(delta, forward);
                wrist = glm::mix(
                    wrist, shoulder + dir * clamp(glm::length(delta) - .075f, .22f, third && sonic ? .34f : .61f),
                    amt);
                direction = unit(glm::mix(direction, dir, amt), forward);
                normal = unit(glm::mix(normal, right * s + .24f * up, amt), up);
            }
            if (focus > 0) {
                const Enemy &dart = g.foes[g.ride];
                mat3 deck = inverse * mat3(Y(dart.yaw) * X(dart.pitch) * Z(dart.bank));
                const float sign = g.clinging ? -1.f : 1.f;
                const float take = ease((g.panelProgress - .55f) / .45f);
                const float pry = sinf(ease((g.panelProgress - .31f) / .26f) * tau * .5f);
                const bool pulling = s == sign;
                const float lift = pulling ? .18f + .115f * pry + .205f * take : .072f;
                vec3 anchor = inverse * (g.missilePanel() - g.p) +
                              deck * vec3(s * (pulling ? .064f : .156f), sign * lift, pulling ? .016f : .245f);
                vec3 delta = anchor - shoulder;
                vec3 dir = unit(delta, forward);
                float limit = third && sonic ? .34f : .625f;
                wrist = glm::mix(wrist, shoulder + dir * clamp(glm::length(delta) - .105f, .2f, limit), focus);
                direction = unit(glm::mix(direction, dir, focus), forward);
                normal = unit(glm::mix(normal, deck[0] * s + .24f * deck[1], focus), up);
            }
            // Keep the glove on the shells until release. A simultaneous
            // pulse radiates from this hand, a real ledge grab pre-empts it.
            const float loading = !armed ? assist.weight : 0.f;
            if (loading > 0) {
                wrist = glm::mix(wrist, assist.wrist, loading);
                direction = unit(glm::mix(direction, assist.fingertips, loading));
                normal = unit(glm::mix(normal, assist.dorsal, loading));
            }
            bool hold = armed;
            float close = launcherHand ? launcherGrip(g) : gripStrength;
            bool handle = hold && close > .55f;
            if (hold) {
                wrist = gun.at(.043f * s, -.111f, -.044f);
                direction = gun.z;
                normal = gun.x * s;
            }
            if (g.flyingLift()) {
                wrist = limb.wrist;
                direction = limb.fingers;
                normal = limb.knuckles;
                hold = true;
            } else if (g.onRail() && s > 0 && !g.dead && !g.won) {
                wrist = supportGrip.at(.043f, -.111f, -.044f);
                direction = supportGrip.z;
                normal = supportGrip.x;
                hold = true;
            } else if (winching) {
                // Both hands take the strain along the incoming line.
                vec3 eyelet = vec3(0, 1.11f, 0) + inverse * g.sight() * .54f;
                vec3 to = inverse * (g.peerPos + g.team.seat.rail() + vec3(0,1.27f,0) - g.p);
                vec3 rope = unit(to - eyelet, up);
                vec3 grip = eyelet + (.065f + .062f * s) * rope;
                vec3 pull = grip - shoulder;
                wrist = shoulder + unit(pull) * clamp(glm::length(pull) - .08f, .12f, .635f);
                normal = unit(glm::cross(rope, forward), right) * -s;
                direction = unit(rope - normal * .17f);
                hold = true;
            }
            if (sword) {
                const mat3 space = third ? mat3(sonic ? .67f : 1.f) : view;
                const vec3 base = third ? shoulder - space[0] * .19f : eye;
                Frame hilt = drawCut(slash, base, space, third);
                katana(hilt);
                slashWake(slash, base, space, third);
                // Across the metacarpals, between the fingertips and the
                // heel of the palm. The guard clears the index finger.
                wrist = hilt.at(.042f, -.072f, 0);
                direction = hilt.y;
                normal = hilt.x;
                hold = true;
                handle = false;
                close = 1.f;
            } else if (slash < 1 && s < 0 && !armed) {
                const float counter = stroke(slash, 0, .19f, .52f, .93f);
                wrist = glm::mix(wrist, shoulder + vec3(-.442f, -.242f, .207f), counter);
                direction = unit(glm::mix(direction, vec3(-.65f, -.4f, .29f), counter));
            }
            if (spreadWing > .01f) {
                if (third) {
                    // A sprung batten maintains the wing when the firing
                    // hand tucks forward. Its tip stays attached to the sail.
                    vec3 tip = wrist;
                    if (hold) {
                        tip = limb.wingTip;
                        vec3 cap = glm::mix(shoulder, tip, spreadWing);
                        float d = glm::distance(shoulder, cap);
                        loft<8>(bone(shoulder, cap, up), {{0,.033f,.027f,web},
                            {.8f*d,.025f,.025f,black},{.96f*d,.019f,.019f,tape},{d,0,0,stripe}});
                    }
                    airfoil(shoulder, tip, hip, ankle, pilot.sailNormal, spreadWing, g.time, s, true);
                } else {
                    // Show the inflated leading edges below the wrists without
                    // clipping the eye when the player looks straight down.
                    auto at = [&](float x, float y, float z) { return eye + view * vec3(x * s, y, z); };
                    airfoil(at(.207f,-.29f,-.359f), hold ? at(.596f,-.22f,-.56f)
                                           : glm::mix(wrist, at(.596f,-.22f,-.56f), loading), at(.129f,-.387f,-.177f),
                            at(.617f,-.658f,-.434f), view * up, spreadWing, g.time, s);
                }
            }
            // The original forearm pole flips at the back of a stride.
            // Pull free elbows aft, while braced and aiming arms stay low.
            vec3 elbowPole = right * (s * .62f) - up - forward * .17f;
            if (sword)
                elbowPole = vec3(.82f, -.72f, .47f);
            else if (chasePilot && !armed)
                elbowPole = glm::mix(limb.elbowPole, elbowPole, max(reach, slide));
            vec3 elbow = third && sonic
                             ? bend(shoulder, wrist, .153f, .199f, right * s * .45f - up - forward * .65f)
                             : bend(shoulder, wrist, .337f, .301f, elbowPole);
            if (sonic) {
                side.shoulder = shoulder;
                side.elbow = elbow;
                side.wrist = wrist;
                side.fingers = unit(direction - normal * (hold ? .24f : .07f));
                side.gloveScale = hold ? .79f : third ? 1.38f : 1.03f;
                side.knuckles = normal;
                if (hold)
                    side.wrist -= direction * .078f;
            } else
                sleeve(shoulder, elbow, wrist, s);
            vec3 x = unit(glm::cross(direction, normal));
            Frame palm{wrist, x * s, glm::cross(x, direction), direction};
            float curl = std::lerp(.38f + .52f * run, .17f - .125f * glide, air);
            float spread = glide * .86f + .12f;
            if (riding) {
                spread = .81f;
                curl = .14f;
            }
            curl = std::lerp(curl, braceHand ? .089f : .21f, slide);
            spread = std::lerp(spread, braceHand ? .85f : .47f, slide);
            curl = std::lerp(curl, .068f, max(pulse, reach));
            if (reachHand && !grab) {
                curl = std::lerp(curl, .05f, g.readyHand);
                spread = max(spread, g.readyHand * .81f);
            }
            if (g.rung && reach > .2f)
                curl = .55f;
            else if (chasePilot && grab)
                curl = std::lerp(curl, .34f, reach);
            if (g.clinging && (reachHand || g.tearing))
                curl = .86f;
            curl = std::lerp(curl, .49f + .37f * ease((g.panelProgress - .47f) / .16f), focus);
            curl = std::lerp(curl, assist.curl, loading);
            spread = std::lerp(spread, .07f, loading);
            if (sonic)
                side.curl = hold ? .13f + close * 1.33f : std::lerp(.17f, 1.38f, curl);
            else
                glove(palm, hold ? .06f + .87f * close : curl,
                      hold ? 1.f - close : max(spread, pulse * (1 - loading)), s, handle, squeeze);
            if (form > .01f) {
                pinions(elbow, wrist, s, .05f + .91f * glide, form, g.time, false);
                falconHand(palm, form, hold || grab);
            }
            if (pulse > 0)
                arcs(palm.shifted(0, .01f, .16f), eye, g, .75f * pulse);
        }
    }
};
} // namespace
glm::vec3 gripOffset(const Renderer &r, bool twin, float side) {
    // The FOV slider changes the real projection, including the portrait lift.
    // Bring elbows in on a narrow film gate. Keep the muzzle below the horizon
    // and the diameters unchanged instead of squeezing the weapon mesh.
    const mat4 rows = glm::transpose(r.vp);
    const float narrow = ease((1.08f - 1.f / glm::length(vec3(rows[0]))) / .62f);
    const float tight = ease((.72f - 1.f / glm::length(vec3(rows[1]))) / .27f);
    return {side * (.29f - .113f * narrow),
            (twin ? -.173f : -.155f) + .049f * tight - .045f * narrow,
            (twin ? -.488f : -.509f) - .058f * narrow - .033f * tight};
}
float barrelLength(int kind) {
    return kind == Shotgun ? Suit::breechZ + Suit::tubes : kind == RailLance ? .487f : kind == Harpoon ? .584f :
           kind == Flak ? .346f : kind == ArcCaster ? .414f : .405f;
}
vec3 chaseWeapon(const Game &g, bool sonic, float side) {
    if (sonic)
        return vec3(-side * chaseGun.x, chaseGun.y, chaseGun.z);
    // Carry the break action clear of the helmet in chase view. Tuck
    // the elbow back as the wrist moves sideways to preserve arm length.
    const int kind = side > 0 ? g.run.rightGun() : g.weapon;
    const bool twin = !g.aboard() && kind == Shotgun && g.rotorHeat <= .01f && g.mantle < 0;
    const vec3 anchor(side * (twin ? .505f : .275f), 1.35f - .69f * g.slidePose - .082f * g.airborne, -.07f);
    const mat3 pitch(X(g.pitch));
    vec3 origin = anchor + pitch * vec3(0, .056f, twin ? -.358f : -.416f);
    if (g.mantle >= 0) {
        // The torso faces the rail while the head tracks the target.
        // Tuck the firing elbow outside the ribs and retract just enough
        // to keep the muzzle on the near side of the hull.
        const auto &deck = g.fleet[g.mantle].pose;
        const mat3 inverse = glm::transpose(mat3(Y(g.yaw)));
        const vec3 lip = inverse * (deck.world(g.lip) - g.p);
        vec3 into = g.haul - g.lip;
        into.y = 0;
        into = inverse * deck.rot * unit(into, forward);
        const vec3 along = glm::cross(into, inverse * deck.rot[1]);
        origin += along * (side * max(0.f, .39f - side * glm::dot(origin, along)));
        const float reach = barrelLength(kind) * max(0.f, glm::dot(pitch * forward, into));
        origin -= into * max(0.f, glm::dot(origin - lip, into) + reach + .072f);
    }
    return origin;
}
void drawSuit(Renderer &r, const Game &g) {
    static Suit suit;
    suit.triangles.clear();
    suit.triangles.reserve(45000);
    suit.dress(r);
    suit.build(r, g, g.gait, sat(g.grip / max(.02f, g.gripDuration)), sat(g.vaultFX / .26f));
    const mat4 model = T(g.p) * Y(Suit::bodyYaw(g));
    if (!suit.triangles.empty()) {
        // Keep the gun and pulse effects in the same depth buffer as the hands.
        suit.mesh.upload(suit.triangles.data(), suit.triangles.size(), true);
        GLint feet = glGetUniformLocation(r.prog, "feet");
        glUniform3f(feet, 0, 200, 0);
        r.draw(suit.mesh, model);
        glUniform3fv(feet, 1, glm::value_ptr(g.p));
    }
#if SLIPSTREAM_HAS_RUNNER
    if (runnerSelected(r.avatar) && r.form > 0)
        drawRunner(r, suit.runner, model);
#endif
}
void drawFalcon(Renderer &r, float t, float fov) {
    static Suit suit;
    suit.triangles.clear();
    suit.triangles.reserve(75000);
    suit.falconPose(t);
    suit.mesh.upload(suit.triangles.data(), suit.triangles.size(), true);
    float u = ease(r.form), ratio = float(r.w) / r.h;
    float extent = 1.57f, z = extent / tanf(glm::radians(fov) * .5f);
    vec3 centre{extent * ratio * (.40f + 1.6f * (1 - u)), .14f + .044f * sinf(t * 1.9f), -z};
    mat4 m = T(centre) * Y(2.61f + .065f * sinf(.61f * t)) *
             Z(-.13f - .34f * (1 - u) + .046f * sinf(t * 1.4f)) * T({0, -.89f, 0});
    r.draw(suit.mesh, m);
}
#include "opening.inc"
std::vector<Vertex> shopWeapon(int kind) {
    Suit suit;
    Game g;
    g.weapon = kind;
    suit.tool({{}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, g, 0, {0, 0, 2}, kind, 0);
    return std::move(suit.triangles);
}
