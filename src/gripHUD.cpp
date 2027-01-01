#include "ui.hpp"
#include <cstdio>

namespace {
void ring(HUD &ui, vec2 p, float radius, float stroke, unsigned color, float fraction = 1) {
    auto point = [p](float angle, float r) { return p + vec2(sinf(angle), -cosf(angle)) * r; };
    int segments = radius > 10 ? 48 : 16;
    float angle = 6.283185307f * fraction / segments;
    for (int j = 0; j < segments; ++j) {
        float a = j * angle, b = a + angle;
        ui.quad(point(a, radius), point(b, radius), point(b, radius - stroke), point(a, radius - stroke),
                color);
    }
}
void disc(HUD &ui, vec2 p, float radius, unsigned color) {
    ring(ui, p, radius, radius, color);
}

// The marker is a mirrored glove silhouette. Join round fingertips to a
// tapered palm, oppose the thumb and leave the cuff separated by a seam.
void glove(HUD &ui, vec2 center, float size, bool right, unsigned color) {
    auto at = [&](float x, float y) { return center + vec2(right ? x : -x, y) * size; };
    auto finger = [&](vec2 a, vec2 b, float radius) {
        ui.line(a, b, radius * size * 2, color);
        disc(ui, a, radius * size, color);
        disc(ui, b, radius * size, color);
    };
    finger(at(-6.5f, 1), at(-7.3f, -11.8f), 2.1f);
    finger(at(-1.3f, 1), at(-1.6f, -15.f), 2.15f);
    finger(at(3.9f, 1), at(4.3f, -13.1f), 2.05f);
    finger(at(8.7f, 1), at(9.8f, -8.7f), 1.85f);
    finger(at(-6.f, 9), at(-14.6f, -1.7f), 2.55f);
    ui.quad(at(-8.6f, -3.3f), at(10.7f, -2.f), at(10, 6), at(-8.5f, 6), color);
    ui.quad(at(-8.5f, 5.9f), at(10, 5.9f), at(7.5f, 12), at(-5.4f, 12), color);
    ui.quad(at(-5.8f, 13.8f), at(7.9f, 13.8f), at(7.9f, 17.1f), at(-5.8f, 17.1f), color);
}

void hanging(HUD &ui, const Game &g, const Theme &theme) {
    const auto ink = theme.ink, paper = theme.paper, mark = legibleAccent(theme);
    const auto key = [&](Settings::Bind id) {
        return ui.key(id);
    };
    const auto jump = key(Settings::Jump);
    const int hand = g.rung && g.stepHand ? g.stepHand : g.hands;
    const auto other =
        ui.pad.enabled && hand != 1 ? std::string("PULL") : key(hand == 1 ? Settings::Grab : Settings::Fire);
    std::string action;
    if (g.atBox) {
        action = g.run.completed & Run::Power ? "POWER RESTORED" : key(Settings::Board) + " REWIRE";
        action += "    " + jump + " VAULT";
    } else if (g.weapon && !ui.pad.enabled)
        action = "TAP " + ui.gripKey(g) + " / " + jump + (g.rung ? " CLIMB" : " VAULT") +
                 "   " + ui.triggerKey(g) + " FIRE";
    else if (g.rung > 0)
        action = (g.weapon ? jump : other + " / " + jump) + "   CLIMB";
    else
        action = (g.weapon         ? ""
                  : ui.pad.enabled ? other + "   /   "
                                   : other + " PULL UP    ") +
                 jump + " VAULT";
    const float left = std::max(0.f, 6.f - g.gripAge);
    char detail[64];
    std::snprintf(detail, sizeof(detail), "%s   %.1fs   RELEASE TO DROP",
                  hand == 1   ? "LEFT"
                  : hand == 2 ? "RIGHT"
                              : "BOTH",
                  left);
    float span = std::max(258.f, std::min(400.f, action.size() * 10.8f));
    vec2 p{ui.width * .5f - span * .5f - 12, 586};
    float x = p.x + 49, y = p.y, right = x + span + 15;
    ui.quad(p + vec2(0, -29), {right + 9, y - 29}, {right - 7, y + 29}, p + vec2(0, 29), ink);
    disc(ui, p, 39, ink);
    ring(ui, p, 34, 4, theme.shadow);
    ring(ui, p, 34, 4, left > 1.5f ? mark : paper, sat(left / 6.f));
    glove(ui, p, 1.22f, hand != 1, mark);
    ui.text(x, y - 3, action, min(18.f, span / (action.size() * .6f)), paper);
    ui.text(x, y + 18, detail, 14, left > 1.5f ? paper : mark);
    if (g.rung > 0) {
        for (int i = 1; i <= g.fleet[g.mantle].climb; ++i) {
            vec2 q = p + vec2(-47.f, (i - (g.fleet[g.mantle].climb + 1) * .5f) * 16.f);
            disc(ui, q, 8, ink);
            disc(ui, q, 5, i <= g.rung ? mark : paper);
        }
    }
}
} // namespace

void HUD::resetMeter(Renderer &r) {
    auto &t = r.theme();
    auto accent = legibleAccent(t);
    vec2 p(width * .5f, 405.f);
    disc(*this, p, 37, t.ink);
    ring(*this, p, 32, 5, t.shadow);
    ring(*this, p, 32, 5, accent, sat(resetProgress));
    auto key = pad.enabled ? std::string("RESET") : this->key(Settings::Restart);
    center(p.x, p.y + 6, key, min(22.f, 80.f / key.size()), t.paper);
    quad(p + vec2(-99, 42), p + vec2(107, 42), p + vec2(98, 73), p + vec2(-108, 73), t.ink);
    center(p.x, p.y + 64, "HOLD FOR FULL RESET", 16, t.paper);
}

void HUD::gripHUD(Game &g, Renderer &r) {
    if (g.pulling || g.ride >= 0 || g.nearBox())
        return;
    if (g.mantle >= 0) {
        hanging(*this, g, r.theme());
        return;
    }
    // Preview the next raised load using the same rail as the contact
    // resolver. A bright palm is reserved for an immediately usable hold.
    const auto hold = g.nextHold();
    if (hold.craft < 0 || hold.craft >= int(g.fleet.size()) || hold.craft == g.floor)
        return;
    const auto &d = g.fleet[hold.craft];
    if (d.wreck >= 0 || (g.floor >= 0 && !d.climb))
        return;
    auto world = d.pose.world(hold.edge);
    float dist = glm::distance(world, g.p);
    if (dist > 24)
        return;
    const auto &t = r.theme();
    auto clip = r.vp * glm::vec4(world, 1);
    float cx = width / 2;
    vec2 target{cx, 479};
    if (clip.w > .04f)
        target = {cx + cx * clip.x / clip.w, 405 - (405 + extra) * clip.y / clip.w};
    bool visible =
        clip.w > .04f && target.x > 14 && target.x < width - 14 && target.y > 110 - extra && target.y < 692 + extra;
    if (!visible && !hold.ready)
        return;
    // Keep the glove off the aiming point. The leader ends on the grabbable
    // rail even when the aircraft banks or the next rung moves sideways.
    auto grab = gripKey(g);
    std::string hint =
        hold.ready ? "HOLD " + grab
                   : grab + (pad.enabled ? "   " : " GRIP  ") + std::to_string(int(ceilf(dist))) + "M";
    float edge = hint.size() * 4.6f + 9;
    float direction = target.x > cx + 130 ? -1.f : 1.f;
    float x = visible ? clamp(target.x + direction * max(70.f, edge + 23.f), 140.f, width - 140.f) : cx;
    float y = visible ? clamp(target.y - 48, 158.f - extra, 577.f + extra) : 533.f;
    if (x < 540 && y < 285 - extra)
        y = 295 - extra;
    if (abs(x - cx) < 65 && abs(y - 405) < 65)
        y = 326;
    if (pad.enabled && y >= 270) {
        float margin = 370 * TouchPad::scale(width) + edge;
        x = clamp(x, min(cx, margin), max(cx, width - margin));
    }
    vec2 p{x, y};
    unsigned bright = legibleAccent(t), color = hold.ready ? bright : t.paper;
    if (visible && glm::distance(p, target) > 1.f) {
        line(p, target, 5, t.ink);
        line(p, target, 2, color);
        disc(*this, target, 6, t.ink);
        disc(*this, target, 3, color);
    }
    float radius = hold.ready ? 27.f : 22.f;
    disc(*this, p, radius + 2, t.ink);
    ring(*this, p, radius - 1, hold.ready ? 3.f : 1.f, color);
    glove(*this, p, hold.ready ? 1.02f : .84f, true, color);
    float base = y + radius + 7;
    quad({x - edge, base}, {x + edge + 6, base}, {x + edge, base + 24}, {x - edge - 6, base + 24}, t.ink);
    center(x, base + 17, hint, 15, color);
}
