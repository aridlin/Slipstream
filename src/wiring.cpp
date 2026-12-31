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
    h.rows.clear();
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
    h.center(x, 661, "ESC   BACK TO LEDGE", 15, paper);
}

void drawPanel(Renderer &r, const Game &g) {
    if (g.shop || g.fleet.empty() || g.fleet[0].wreck >= 0 || glm::distance(g.p, g.fleet[0].pose.p) > 52)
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
        // Recessed power cabinet, upper grab rail and four insulated sockets.
        slab({1.84f, -.89f, 0}, {.4f, 1.19f, 1.52f}, .12f);
        slab({2.055f, -.89f, 0}, {.039f, 1.05f, 1.37f}, 2.f);
        slab({2.08f, -.89f, 0}, {.045f, .8f, 1.24f}, .3f);
        for (float s : {-1.f, 1.f})
            slab({1.76f, -.28f, .61f * s}, {.69f, .12f, .09f}, .77f);
        slab({2.11f, -.24f, 0}, {.107f, .104f, 1.43f}, 2.1f);
        for (int j = 0; j < 4; j++) {
            slab({2.117f, -.736f, j * .25f - .375f}, {.06f, .24f, .105f}, 3);
            slab({2.142f, -.94f, j * .25f - .375f}, {.077f, .12f, .106f}, 2);
        }
        // Deck marking above the cabinet.
        for (int j = -3; j <= 3; ++j)
            slab({1.12f, -.284f, j * .232f}, {.22f, .13f, .073f}, 2);
        box.upload(v.data(), v.size());
    }
    r.draw(box, g.fleet.front().pose.model() * T({0, 0, Game::boxZ}));
}
