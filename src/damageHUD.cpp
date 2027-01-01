#include "ui.hpp"

namespace {
// One continuous silhouette, with a matching empty socket and a lightning
// cut when it breaks. The same stamps are used beside the sight and on the HUD.
void stamp(HUD &ui, vec2 p, float size, unsigned color, bool plate = false) {
    auto at = [&](float x, float y) { return p + vec2(x, y) * size; };
    if (plate) {
        ui.quad(at(-.87f, -.64f), at(0, -.96f), at(.87f, -.64f), p, color);
        ui.quad(at(-.87f, -.64f), at(.87f, -.64f), at(.72f, .42f), at(-.72f, .42f), color);
        ui.quad(at(-.72f, .42f), at(.72f, .42f), at(0, 1.04f), at(0, 1.04f), color);
        return;
    }
    vec2 prev = at(0, -.3f);
    for (int j = 1; j <= 48; j++) {
        float a = j * .130899694f, s = sinf(a);
        vec2 next = at(s * s * s, -.06f * (13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)));
        ui.quad(p, prev, next, p, color);
        prev = next;
    }
}
void fracture(HUD &ui, vec2 p, float size, unsigned ink) {
    auto at = [&](float x, float y) { return p + vec2(x, y) * size; };
    ui.quad(at(.14f, -1.02f), at(.38f, -1.02f), at(.03f, -.14f), at(-.32f, .11f), ink);
    ui.quad(at(-.32f, .11f), at(.03f, -.14f), at(.33f, -.09f), at(-.04f, .16f), ink);
    ui.quad(at(-.04f, .16f), at(.33f, -.09f), at(-.12f, 1.02f), at(-.26f, 1.02f), ink);
}
} // namespace

void HUD::vitals(const Game &g, const Theme &t) {
    const auto &c = g.run;
    const auto &hit = g.hitCue;
    float x = width - 255, y = 104;
    unsigned mark = legibleAccent(t);
    rect(x, 82, 225, 45, t.ink);
    bool critical = c.hearts == 1 && !c.shields;
    if (critical)
        rect(x, 82, 5, 45, mark);
    if (c.shields) {
        stamp(*this, {x + 18, y}, 10, t.paper, true);
        text(x + 33, y + 6, std::to_string(c.shields), 17, t.paper);
    } else {
        text(x + 13, y + 6, critical ? "1 HP" : "HP", 16, critical ? mark : t.paper);
    }
    float step = min(32.f, 158.f / c.capacity);
    for (int i = 0; i < c.capacity; ++i) {
        vec2 p(x + 204 - i * step, y);
        bool broken = hit.remaining > .27f && i >= c.hearts && i < c.hearts + hit.lost;
        if (broken) {
            stamp(*this, p, 11 + 3 * hit.flinch(), t.paper);
            fracture(*this, p, 11 + 3 * hit.flinch(), t.ink);
        } else if (i < c.hearts) {
            if (critical)
                stamp(*this, p, 14, t.paper);
            stamp(*this, p, 11, mark);
        } else {
            stamp(*this, p, 11, t.disabled);
            stamp(*this, p, 8, t.ink);
        }
    }
}

void HUD::damageHUD(const Game &g, const Renderer &r) {
    auto &hit = g.hitCue;
    const auto &t = r.theme();
    const float cx = width * .5f;
    const unsigned mark = legibleAccent(t), color = hit.armor ? t.paper : mark;
    const float age = hit.age(), out = ease(hit.remaining / .16f);
    const bool calm = r.sky.smooth();
    const bool fatal = g.dead || r.rewindPhase >= 0;
    // Compass bearing follows mouse look even when the attacking drone has
    // disintegrated. A shot from behind points down, not towards the nose.
    vec3 incoming = glm::transpose(mat3(Y(g.yaw))) * hit.direction;
    vec2 dir(incoming.x, incoming.z);
    const bool bearing = glm::length(dir) > .035f;
    if (bearing)
        dir = glm::normalize(dir);
    else
        dir = vec2(0);
    // Ink bleeds in from the frame, strongest on the struck side. No full
    // screen tint, rapidly changing noise or extra flash on a second hit.
    float pressure = 1 - ease(age / (calm ? .32f : .45f));
    if (pressure > 0 && !fatal) {
        auto startRow = rows.size();
        for (int i = 0; i < 4; ++i) {
            vec2 outward(i == 0 ? -1 : i == 2 ? 1 : 0, i == 1 ? -1 : i == 3 ? 1 : 0);
            vec2 tangent(outward.y, -outward.x);
            vec2 edge = vec2(cx, 405) + vec2(cx, 405 + extra) * outward;
            float span = i % 2 ? cx : 405 + extra;
            float facing = max(0.f, glm::dot(outward, dir));
            float depth = (calm ? 9 : 26) * (.8f + 2.55f * facing) * pressure * (hit.armor ? .72f : 1.f);
            auto at = [&](float u, float v) { return edge + tangent * (span * u) - outward * depth * v; };
            quad(at(-1, 0), at(1, 0), at(1, .24f), at(-1, .24f), t.ink, pressure);
            if (calm)
                continue;
            for (int j = 0; j < 9; ++j) {
                float start = -1 + j * (2.f / 9), end = start + 2.f / 9;
                float height = .28f + ((j * 7 + i * 2) % 9) * .088f;
                vec2 tip = at((start + end) * .43f, height);
                quad(at(start, 0), at(end, 0), tip, tip, t.ink, pressure * .88f);
                vec2 bar = at((start + end) * .45f, height * .73f);
                quad(at(start + .03f, 0), at(end, 0), bar, bar, color, pressure);
            }
        }
        std::rotate(rows.begin(), rows.begin() + startRow, rows.end());
    }
    // The ink is behind the instruments. The compass and loss readout
    // are in front so enemy lock brackets cannot hide either of them.
    if (bearing && !fatal) {
        // A tapered crescent and a solid point form a separate ring beyond
        // the outgoing weapon hit marks.
        vec2 origin(cx, 405), tangent(-dir.y, dir.x);
        float radius = 65 + (calm ? 0 : 11 * pressure);
        for (int pass = 0; pass < 2; ++pass) {
            float pad = pass ? 0.f : 3.2f;
            unsigned ink = pass ? color : t.ink;
            auto edge = [&](float k, float sign) {
                float a = k * (.69f + pad * .021f);
                float thick = (1.f - k * k) * 6 + pad;
                return origin + (dir * cosf(a) + tangent * sinf(a)) * (radius + thick * sign);
            };
            for (int j = 0; j < 24; j++) {
                float a = (j - 12) / 12.f, b = (j - 11) / 12.f;
                quad(edge(a, -1), edge(a, 1), edge(b, 1), edge(b, -1), ink, out);
            }
            vec2 base = origin + dir * (radius + 3), tip = base + dir * (15 + 1.6f * pad);
            quad(base - tangent * (13 + 2 * pad), base + tangent * (13 + 2 * pad), tip, tip, ink, out);
        }
    }

    // One short typographic hit above the sight. Leave the crosshair, hands
    // and the line of travel unobstructed during a jump.
    size_t first = rows.size();
    float y = 273 - (calm ? 0 : 9 * hit.flinch() + 14 * (1 - out));
    float half = hit.armor ? 148 : 117;
    float left = cx - half, right = cx + half;
    quad({left + 8, y - 25}, {right + 8, y - 25}, {right - 7, y + 25}, {left - 7, y + 25}, t.ink);
    quad({left + 5, y + 21}, {right - 6, y + 21}, {right - 8, y + 26}, {left + 3, y + 26}, color);
    vec2 symbol(left + 30, y - 2);
    stamp(*this, symbol, 17, color, hit.armor);
    fracture(*this, symbol, 17, t.ink);
    std::string amount = hit.armor ? "PLATE LOST" : "-" + std::to_string(hit.lost) + " HP";
    text(left + 55, y + 9, amount, 30, color, true);
    center(right - 54, y + 4, Enemy::nameOf(hit.source), 17, t.paper);
    for (size_t j = first; j < rows.size(); j++)
        rows[j].col.a *= out;
}
