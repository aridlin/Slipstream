#include "items.hpp"
#include "itemgeometry.hpp"

namespace {
using namespace market;
constexpr Ink enamel(1.98f, .25f, 3), alloy(2.84f, .37f, 1), rubber(.25f, .19f, 3);

struct StockModel : Sculpture {
    // Chamfered metal cases and inset bezels. The silhouette is a single
    // loop, including the radius through every corner.
    void casework(vec3 p, vec3 extent, float bevel, Ink k) {
        auto edge = [&](int i, float side) {
            float a = tau * (i / 4) * .25f + tau * (i % 4) / 12;
            vec3 c((i / 4 == 0 || i / 4 == 3) ? 1.f : -1.f, i < 8 ? 1.f : -1.f, 0);
            return p + c * (extent * .5f - vec3(bevel)) +
                   vec3(bevel * cosf(a), bevel * sinf(a), extent.z * .5f * side);
        };
        for (int i = 0; i < 16; ++i) {
            int j = (i + 1) % 16;
            panel(edge(i, -1), edge(j, -1), edge(j, 1), edge(i, 1), k);
            for (float s : {-1.f, 1.f})
                tri(p + vec3(0, 0, s * extent.z * .5f), edge(i, s), edge(j, s), k);
        }
    }
    void circle(vec3 c, float r, float gauge, Ink k, int n = 28) {
        auto at = [&](int i, int j) {
            float a = i * tau / n, b = j * tau / 8;
            return c + vec3(cosf(a), sinf(a), 0) * (r + gauge * cosf(b)) + vec3(0, 0, gauge * sinf(b));
        };
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < 8; ++j)
                panel(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), k);
    }
    void jets() {
        casework({0, .15f, 0}, {.46f, .61f, .28f}, .093f, soot);
        for (float s : {-1.f, 1.f}) {
            vec3 p(s * .243f, 0, 0);
            loft(p,
                 {{-.34f, .192f, .192f},
                  {-.245f, .185f, .185f},
                  {-.108f, .109f, .109f},
                  {.015f, .18f, .18f},
                  {.305f, .18f, .18f},
                  {.435f, .15f, .15f},
                  {.472f, .084f, .084f},
                  {.472f, 0, 0}},
                 rubber);
            band(p, {-.024f, .19f, .19f}, {.321f, .19f, .19f}, enamel);
            for (float y : {.005f, .264f})
                band(p, {y, .196f, .196f}, {y + .041f, .196f, .196f}, alloy);
            band(p, {-.29f, .19f, .19f}, {-.24f, .19f, .19f}, brass);
            rod(p + vec3(0, -.343f, 0), p + vec3(0, -.352f, 0), .165f, .165f, soot, 16);
            loft(p, {{-.338f, .132f, .132f}, {-.431f, .086f, .086f}, {-.59f, 0, 0}}, enamel);
            loft(p, {{-.345f, .081f, .077f, .07f}, {-.455f, 0, 0, .083f}}, chalk);
        }
    }
    void capacitor() {
        casework({}, {.587f, .837f, .32f}, .108f, soot);
        casework({0, 0, .165f}, {.53f, .78f, .046f}, .075f, alloy);
        casework({0, 0, .191f}, {.42f, .66f, .02f}, .034f, rubber);
        for (float s : {-1.f, 1.f}) {
            vec3 p(.147f * s, .413f, 0);
            rod(p, p + vec3(0, .097f, 0), .068f, .068f, brass);
            rod(p + vec3(0, .085f, 0), p + vec3(0, .12f, 0), .08f, .08f, soot);
        }
        panel({.06f, .284f, .21f}, {.177f, .284f, .21f}, {.019f, .05f, .21f}, {-.161f, .05f, .21f}, enamel);
        panel({-.161f, .05f, .21f}, {.173f, .05f, .21f}, {.098f, -.044f, .21f}, {-.198f, -.044f, .21f},
              enamel);
        tri({-.012f, -.044f, .21f}, {.098f, -.044f, .21f}, {-.144f, -.298f, .21f}, enamel);
    }
    void grapnel() {
        circle({0, .455f, 0}, .081f, .034f, brass);
        rod({0, .388f, 0}, {0, -.35f, 0}, .053f, .066f, rubber, 12);
        for (int i = 0; i < 4; i++) {
            float y = .325f - .049f * i;
            rod({0, y, 0}, {0, y - .029f, 0}, .068f, .068f, enamel, 12);
        }
        rod({0, -.212f, 0}, {0, -.397f, 0}, .093f, .082f, brass, 12);
        for (int i = 0; i < 3; i++) {
            float phi = tau * i / 3 + .26f;
            vec3 v(cosf(phi), 0, -sinf(phi));
            auto hook = [&](float a, float r) {
                return v * (.146f + cosf(a) * r) + vec3(0, -.125f + r * sinf(a), 0);
            };
            for (int j = 0; j < 11; j++) {
                float a = float(j) * .187f - 1.96f, b = a + .187f;
                vec3 l = hook(a, .223f), h = hook(b, .223f);
                rod(l, h, .053f, .053f, soot);
                oval(h, {.053f, .053f, .053f}, soot, 8);
            }
            vec3 p = hook(.097f, .224f);
            rod(p, p + vec3(0, .117f, 0) - v * .034f, .096f, .008f, alloy);
            rod(p - vec3(0, .038f, 0), p, .081f, .098f, enamel);
        }
    }
    void sails() {
        // Ribbed parafoil. Sewn cells intentionally alternate ink colours.
        auto wing = [&](float t, float depth, float bulge) {
            float a = 1.30f * t;
            float radius = .51f + bulge;
            return vec3(radius * sinf(a), radius * cosf(a) + .045f * (1 - depth * depth), depth * .242f);
        };
        for (int i = 0; i < 7; i++) {
            Ink col = i % 2 ? alloy : i == 3 ? rubber : enamel;
            auto at = [&](int j, float z) {
                return wing(2 * (i + j * .25f) / 7.f - 1, z, .037f * sinf(j * tau / 8));
            };
            for (int j = 0; j < 4; j++) {
                for (float s : {-1.f, 0.f})
                    panel(at(j, s), at(j + 1, s), at(j + 1, s + 1), at(j, s + 1), col);
                panel(at(j, 1), at(j + 1, 1), at(j + 1, 1) - vec3(0, .076f, 0), at(j, 1) - vec3(0, .076f, 0),
                      i % 2 ? cotton : wood);
            }
        }
        for (float s : {-1.f, 1.f}) {
            for (float t : {.143f, .714f, 1.f})
                rod(wing(s * t, .9f, 0) - vec3(0, .043f, 0), {s * .062f, -.253f, 0}, .008f, .013f, soot, 5);
            rod(wing(s, -.9f, 0), {s * .063f, -.251f, 0}, .009f, .012f, soot, 5);
        }
        casework({0, -.32f, 0}, {.23f, .192f, .176f}, .026f, rubber);
        casework({0, -.32f, .082f}, {.094f, .197f, .041f}, .019f, enamel);
    }
    void turbine() {
        rod({0, 0, -.278f}, {0, 0, .07f}, .337f, .371f, soot, 24);
        for (float d : {-.263f, -.185f, -.11f})
            rod({0, 0, d}, {0, 0, d + .052f}, .363f, .369f, enamel, 24);
        circle({0, 0, .071f}, .369f, .067f, alloy);
        for (int i = 0; i < 9; i++) {
            auto at = [&](float radius, float offset, float z) {
                float a = tau * (i + offset) / 9;
                return vec3(radius * cosf(a), radius * sinf(a), z);
            };
            panel(at(.074f, 0, .125f), at(.292f, .37f, .117f), at(.302f, .99f, .072f), at(.081f, .84f, .104f),
                  enamel);
        }
        rod({0, 0, .109f}, {0, 0, .166f}, .127f, .106f, soot, 14);
        rod({0, 0, .167f}, {0, 0, .244f}, .086f, .022f, alloy, 14);
    }
    void radio() {
        casework({0, -.132f, 0}, {.55f, .725f, .274f}, .065f, rubber);
        casework({0, -.097f, .139f}, {.482f, .54f, .03f}, .045f, enamel);
        casework({0, .066f, .166f}, {.4f, .136f, .035f}, .02f, soot);
        for (int i = 0; i < 5; ++i) {
            casework({0, -.085f - .049f * i, .163f}, {.363f, .032f, .037f}, .014f, rubber);
            float h = .017f + .017f * i;
            casework({-.136f + i * .056f, .032f + h * .5f, .19f}, {.036f, h, .017f}, .006f, alloy);
        }
        rod({-.167f, .211f, 0}, {-.167f, .59f, 0}, .038f, .032f, soot);
        oval({-.167f, .584f, 0}, {.045f, .048f, .045f}, enamel);
        rod({.124f, .22f, 0}, {.124f, .329f, 0}, .078f, .078f, alloy);
        rod({.124f, .243f, 0}, {.124f, .292f, 0}, .081f, .081f, enamel);
    }
    void armour() {
        // Convex sections of a breastplate, hook fasteners and impact bars.
        for (float s : {-1.f, 1.f}) {
            casework({.205f * s, .348f, 0}, {.137f, .295f, .133f}, .046f, soot);
            auto plate = [&](float a, float b, float depth, Ink k) {
                panel({0, a, .132f + depth}, {s * .333f, a, .046f + depth}, {s * .333f, b, .046f + depth},
                      {0, b, .132f + depth}, k);
            };
            plate(.34f, -.21f, 0, rubber);
            panel({0, -.21f, .132f}, {s * .333f, -.21f, .046f}, {s * .206f, -.352f, .073f}, {0, -.46f, .113f},
                  rubber);
            for (float y : {.175f, .018f, -.139f})
                panel({0, y, .147f}, {s * .255f, y + .108f, .084f}, {s * .255f, y + .004f, .084f},
                      {0, y - .104f, .147f}, y > 0 ? enamel : alloy);
            rod({s * .338f, .334f, .041f}, {s * .338f, -.216f, .041f}, .036f, .037f, alloy);
            rod({s * .338f, -.213f, .041f}, {0, -.456f, .112f}, .037f, .031f, soot);
        }
    }
    void rescue() {
        circle({}, .326f, .133f, soot, 40);
        circle({0, 0, .03f}, .326f, .131f, enamel, 40);
        for (int i = 0; i < 4; i++) {
            auto at = [&](int j, int k) {
                float a = i * tau * .25f + j * .14f, b = k * tau / 10;
                return vec3(cosf(a), sinf(a), 0) * (.326f + .137f * cosf(b)) +
                       vec3(0, 0, .03f + .137f * sinf(b));
            };
            for (int j = -2; j < 2; j++)
                for (int k = 0; k < 10; k++)
                    panel(at(j, k), at(j + 1, k), at(j + 1, k + 1), at(j, k + 1), cotton);
            auto rope = [&](int j) {
                float a = i * tau * .25f + j * tau * .05f;
                return vec3(cosf(a), sinf(a), 0) * (.452f + .085f * sinf(j * tau * .1f));
            };
            for (int j = 0; j < 5; j++)
                rod(rope(j), rope(j + 1), .018f, .018f, soot);
        }
    }
    void medic() {
        for (float s : {-1.f, 1.f}) {
            casework({s * .185f, .355f, 0}, {.081f, .224f, .14f}, .024f, rubber);
            casework({s * .289f, .29f, 0}, {.114f, .114f, .206f}, .017f, alloy);
        }
        casework({0, .435f, 0}, {.431f, .081f, .128f}, .038f, rubber);
        casework({}, {.956f, .637f, .349f}, .097f, soot);
        casework({0, 0, .074f}, {.928f, .595f, .308f}, .087f, enamel);
        for (float s : {-1.f, 1.f})
            casework({s * .321f, .016f, .168f}, {.074f, .615f, .16f}, .025f, rubber);
        casework({0, 0, .24f}, {.149f, .452f, .064f}, .012f, alloy);
        casework({0, 0, .245f}, {.452f, .149f, .063f}, .012f, alloy);
    }
    void booster() {
        // Brass pressure flasks from the right-hand sales counter.
        for (float s : {-1.f, 1.f}) {
            vec3 q(.166f * s, 0, 0);
            loft(q,
                 {{0, .126f, .126f},
                  {.062f, .144f, .144f},
                  {.301f, .144f, .144f},
                  {.342f, .097f, .097f},
                  {.49f, .107f, .107f},
                  {.57f, .039f, .039f},
                  {.57f, 0, 0}},
                 brass);
            band(q, {.089f, .15f, .15f}, {.278f, .15f, .15f}, soot);
            for (float side : {-1.f, 1.f})
                panel(q + vec3(0, .173f, .156f), q + vec3(0, .247f, .156f),
                      q + vec3(.09f * side, .188f, .14f), q + vec3(.09f * side, .12f, .14f), enamel);
            rod(q + vec3(0, .347f, 0), q + vec3(0, .427f, 0), .112f, .116f, alloy);
        }
    }
    void arc() {
        // A flexible, braided capacitor sleeve with two compression bands.
        for (float y : {-.388f, .25f}) {
            rod({0, y, 0}, {0, y + .137f, 0}, .305f, .305f, soot, 16);
            band({}, {y + .029f, .308f, .308f}, {y + .095f, .308f, .308f}, enamel, 16);
        }
        rod({0, -.27f, 0}, {0, .269f, 0}, .232f, .232f, rubber, 16);
        for (float side : {-1.f, 1.f}) {
            float r = side < 0 ? .25f : .282f;
            for (int i = 0; i < 7; i++) {
                auto p = [&](int j) {
                    float a = tau * i / 7 + side * .191f * j;
                    return vec3(r * sinf(a), -.267f + j * .067f, r * cosf(a));
                };
                for (int j = 0; j < 8; j++)
                    rod(p(j), p(j + 1), .016f, .016f, side < 0 ? enamel : alloy, 6);
            }
        }
        rod({0, .38f, 0}, {0, .391f, 0}, .214f, .214f, brass, 16);
    }
    mat4 build(int id) {
        switch (id) {
        case Scatter:
        case Rail:
            v = shopWeapon(id == Scatter ? 2 : 3);
            return Z(.49f) * X(.33f) * Y(-.46f);
        case JumpJets:
            jets();
            return Z(-.31f) * X(-.36f) * Y(-.38f);
        case Capacitor:
            capacitor();
            return Z(-.24f) * X(.27f) * Y(-.3f);
        case LongReach:
            grapnel();
            return Z(-.54f) * X(.37f);
        case Sails:
            sails();
            return Z(.21f) * Y(.23f) * X(.23f);
        case Overclock:
            turbine();
            return Y(.53f) * X(-.216f);
        case Bloodhound:
            radio();
            return Z(.16f) * X(.25f) * Y(-.37f);
        case Shield:
            armour();
            return Z(-.14f) * Y(.23f) * X(.1f);
        case Rescue:
            rescue();
            return Z(.47f) * X(.29f) * Y(.47f);
        case Repair:
            medic();
            return Z(.12f) * X(.22f) * Y(-.42f);
        case Booster:
            booster();
            return Z(.16f) * X(.2f) * Y(-.27f);
        case Insulator:
            arc();
            return Z(-.62f) * X(.32f);
        }
        return mat4(1);
    }
};
struct Product {
    Mesh mesh;
    float foot = 0;
};
Product &product(int id) {
    static std::array<Product, Count> goods{};
    Product &part = goods[id];
    if (!part.mesh.vao) {
        StockModel model;
        mat3 turn(model.build(id));
        vec3 lo(100), hi(-100);
        for (auto &vertex : model.v) {
            vertex.p = turn * vertex.p;
            vertex.n = turn * vertex.n;
            lo = glm::min(lo, vertex.p);
            hi = glm::max(hi, vertex.p);
        }
        vec3 center = .5f * (lo + hi);
        float extent = max(hi.x - lo.x, hi.y - lo.y);
        for (auto &vertex : model.v)
            vertex.p = (vertex.p - center) / extent;
        part.foot = (center.y - lo.y) / extent;
        model.flush(part.mesh);
    }
    return part;
}
} // namespace

void drawMerchandise(Renderer &r, int upgrade, mat4 stand, float size) {
    if (upgrade < 0 || upgrade >= Count)
        return;
    auto &part = product(upgrade);
    r.draw(part.mesh, stand * T({0, size * part.foot, 0}) * glm::scale(mat4(1), vec3(size)));
}

void drawItemIcon(Renderer &r, int upgrade, float cx, float cy, float size) {
    if (upgrade < 0 || upgrade >= Count || size <= 0)
        return;
    auto &mesh = product(upgrade).mesh;
    auto uniform = [&](const char *name) { return glGetUniformLocation(r.prog, name); };
    float scale = float(r.h) / 810.f;
    int side = max(1, int(roundf(scale * size)));
    int x = int(roundf(cx * scale - .5f * side)), y = int(roundf(r.h - cy * scale - .5f * side));
    glViewport(x, y, side, side);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, side, side);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(r.prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r.plate);
    mat4 vp = glm::ortho(-.545f, .545f, -.545f, .545f, .01f, 7.f) * T({0, 0, -3});
    glUniformMatrix4fv(uniform("vp"), 1, GL_FALSE, glm::value_ptr(vp));
    glUniform3f(uniform("camera"), 0, 0, 3);
    glUniform3f(uniform("feet"), 0, 200, 0);
    glUniform1f(uniform("pixel"), 1);
    // Expand a constant-ink silhouette before the lit pass. Tiny gear
    // remains distinct on both the highlight and the unselected paper.
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(mesh.vao);
    glDisableVertexAttribArray(2);
    glVertexAttrib3f(2, 0, 3, 0);
    for (int j = 0; j < 8; ++j) {
        float a = tau * j / 8;
        r.draw(mesh, T(vec3(cosf(a), sinf(a), 0) * (.019f)));
    }
    glEnableVertexAttribArray(2);
    glEnable(GL_DEPTH_TEST);
    r.draw(mesh, mat4(1));
    glBindVertexArray(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, r.w, r.h);
    glUniformMatrix4fv(uniform("vp"), 1, GL_FALSE, glm::value_ptr(r.vp));
    glUniform3fv(uniform("camera"), 1, glm::value_ptr(r.eye));
    glUniform1f(uniform("pixel"), r.h >= 970 ? 2 : 1);
}
