#include "ui.hpp"
#include <random>

namespace {
constexpr float pitch = 88;
vec2 socket(float w, int j, bool right) {
    return {w / 2 + (right ? 211 : -211), 286 + pitch * j};
}
void dot(HUD &h, vec2 p, float radius, unsigned c) {
    for (int k = 0; k < 24; k++) {
        float a = k * .26179939f, b = a + .26179939f;
        h.quad(p, p + radius * vec2(cosf(a), sinf(a)), p + radius * vec2(cosf(b), sinf(b)), p, c);
    }
}
} // namespace
void Wiring::begin(unsigned seed) {
    *this = {};
    open = true;
    order = {0, 1, 2, 3};
    std::mt19937 rng(seed ^ 0x92be4d1U);
    do
        std::shuffle(order.begin(), order.end(), rng);
    while (order[0] == 0 || order[1] == 1 || order[2] == 2 || order[3] == 3);
}
void Wiring::close(Game &g) {
    open = false;
    g.repairGrace = 1.2f;
    lead = -1;
}
void Wiring::pointer(Game &g, vec2 point, float width, bool down) {
    if (!open)
        return;
    if (down) {
        lead = wrong = -1;
        for (int i = 0; i < 4; i++)
            if (!(connected & (1 << i)) && glm::distance(point, socket(width, i, false)) < 35)
                lead = i;
    } else if (lead >= 0) {
        for (int i = 0; i < 4; i++)
            if (glm::distance(point, socket(width, i, true)) < 35) {
                if (order[i] == lead)
                    connected |= 1 << lead;
                else
                    wrong = i;
            }
        lead = -1;
        if (connected == 15) {
            g.run.settle(Run::Power);
            close(g);
        }
    }
}
void Wiring::draw(HUD &h, Renderer &r) {
    float x = h.width * .5f;
    auto &p = r.theme();
    unsigned ink = p.ink, paper = p.paper, mark = legibleAccent(p);
    // Keep the live contract readout visible behind the isolated wiring screen.
    h.hot = None;
    h.rect(0, 0, h.width, 810, ink, .47f);
    h.rect(x - 297, 121, 594, 574, ink);
    h.rect(x - 294, 124, 588, 568, paper);
    h.rect(x - 291, 127, 582, 562, ink);
    h.text(x - 256, 187, "POWER BUS", 56, paper, true, -.035f);
    h.text(x + 144, 184, std::to_string(__builtin_popcount(connected)) + " / 4", 23, mark);
    h.center(x, 226, "Drag each lead to the matching letter", 18, paper);
    constexpr unsigned wire[] = {0xff8754, 0x68dcd6, 0xc4adff, 0xd3e481};
    auto cable = [&](vec2 a, vec2 b, int id) {
        for (int i = 0; i < 2; ++i) {
            vec2 prev = a;
            for (int j = 1; j <= 34; ++j) {
                float u = j / 34.f;
                vec2 next = glm::mix(a, b, u);
                next.y += sinf(u * 3.14159265f) * (24 + id * 8);
                if (glm::distance(next, prev) > .01f)
                    h.line(prev, next, i ? 7 : 13,
                           i ? (r.themeIndex == 4 && !r.customActive ? paper : wire[id]) : ink);
                prev = next;
            }
        }
    };
    for (int i = 0; i < 4; ++i)
        if (connected & (1 << order[i]))
            cable(socket(h.width, order[i], false), socket(h.width, i, true), order[i]);
    if (lead >= 0)
        cable(socket(h.width, lead, false), {h.mouseX, h.mouseY}, lead);
    for (int i = 0; i < 4; ++i)
        for (bool right : {false, true}) {
            vec2 s = socket(h.width, i, right);
            int k = right ? order[i] : i;
            unsigned col = r.themeIndex == 4 && !r.customActive ? paper : wire[k];
            bool done = connected & (1 << k);
            dot(h, s, 29, done ? paper : right && wrong == i ? 0xff6547 : col);
            dot(h, s, 24, ink);
            if (!right || done)
                dot(h, s, 20, col);
            h.center(s.x, s.y + 8, std::string(1, 'A' + k), 23, !right || done ? ink : paper);
        }
    h.center(x, 625, wrong >= 0 ? "MISMATCH    /    TRY AGAIN" : "SERVICE LINE LOCKED", 17, mark);
    h.center(x, 661, h.pad.enabled ? "BACK TO LEDGE" : "[ESC] BACK TO LEDGE", 15, paper);
}

void drawPanel(Renderer &r, const Game &g) {
    if (g.shop || g.run.sideJob() != Run::Rewire || g.boxCraft < 0 || g.boxCraft >= int(g.fleet.size()) ||
        g.fleet[g.boxCraft].wreck >= 0 || glm::distance(g.p, g.panel()) > 98)
        return;
    static Mesh box;
    if (!box.vao) {
        std::vector<Vertex> v;
        auto slab = [&](vec3 at, vec3 size, float tint) {
            for (int i = 0; i < 3; i++) {
                vec3 normal(0), u(0), w(0);
                normal[i] = 1;
                u[(i + 1) % 3] = size[(i + 1) % 3] * .5f;
                w[(i + 2) % 3] = size[(i + 2) % 3] * .5f;
                for (float s : {-1.f, 1.f}) {
                    vec3 a = at + normal * s * size[i] * .5f;
                    for (vec3 p : {a - u - w, a + u - w, a + u + w, a + u + w, a - u + w, a - u - w})
                        v.push_back({p, normal * s, {tint, 3, .18f}});
                }
            }
        };
        // Coaxial porcelain sockets and metal locking rings on the outer face.
        auto port = [&](float x, float y, float z, float radius, float tone) {
            vec3 c{x, y, z}, n{1, 0, 0};
            auto at = [&](int j) {
                float a = j * .392699082f;
                return c + vec3(0, cosf(a), sinf(a)) * radius;
            };
            for (int j = 0; j < 16; ++j)
                for (vec3 p : {c, at(j), at(j + 1)})
                    v.push_back({p, n, {tone, 3, .04f}});
        };
        slab({1.84f, -.89f, 0}, {.4f, 1.19f, 1.52f}, .12f);
        slab({2.055f, -.89f, 0}, {.039f, 1.05f, 1.37f}, 2.f);
        slab({2.08f, -.89f, 0}, {.045f, .8f, 1.24f}, .3f);
        for (float s : {-1.f, 1.f}) {
            slab({1.76f, -.28f, .61f * s}, {.69f, .12f, .09f}, .77f);
            slab({2.085f, -.89f, .695f * s}, {.10f, .92f, .048f}, .84f);
            for (float y : {-.42f, -1.36f})
                port(2.081f, y, .59f * s, .035f, .04f);
        }
        slab({2.11f, -.24f, 0}, {.107f, .104f, 1.43f}, 2.1f);
        for (int j = 0; j < 4; j++) {
            float z = j * .27f - .405f;
            port(2.109f, -.723f, z, .101f, 3);
            port(2.114f, -.723f, z, .078f, 1);
            port(2.119f, -.723f, z, .057f, 0);
            port(2.124f, -.723f, z, .025f, 2);
            slab({2.142f, -.94f, z}, {.080f, .109f, .112f}, 2);
            slab({2.133f, -1.11f, z}, {.072f, .124f, .04f}, 3);
            slab({2.098f, -.234f, z}, {.142f, .12f, .085f}, .16f);
        }
        // Raised chevrons visible from the aircraft's upper walking surface.
        for (int j = -3; j <= 3; ++j) {
            float z = j * .232f;
            slab({1.18f, -.222f, z}, {.25f, .161f, .107f}, .2f);
            vec3 a{1.05f, -.139f, z - .035f}, b{1.30f, -.139f, z + .023f};
            for (vec3 p : {a, b, b + vec3(0, 0, .068f), a, b + vec3(0, 0, .068f), a + vec3(0, 0, .068f)})
                v.push_back({p, {0, 1, 0}, {2, 3, 0}});
        }
        box.upload(v.data(), v.size());
    }
    r.draw(box, g.fleet[g.boxCraft].pose.model() * T(g.boxBase));
}
