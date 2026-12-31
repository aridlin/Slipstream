#include "ui.hpp"
#include <cmath>

void TouchPad::draw(HUD &ui, const Theme &p, const Game &g) const {
    // Chamfered control faces follow the stamped cargo tickets. Their
    // touch bounds extend slightly past the ink, including the corners.
    auto disc = [&](vec2 center, float size, unsigned ink, float alpha) {
        const float h = size * .76f, a = size * .47f;
        ui.quad(center + vec2(-a, -h), center + vec2(a, -h), center + vec2(h, -a), center + vec2(-h, -a), ink,
                alpha);
        ui.rect(center.x - h, center.y - a, 2 * h, 2 * a, ink, alpha);
        ui.quad(center + vec2(-h, a), center + vec2(h, a), center + vec2(a, h), center + vec2(-a, h), ink,
                alpha);
    };
    const float k = scale(ui.width);
    const vec2 pad = stick(ui.width);
    disc(pad, 151 * k, p.ink, .55f);
    for (int i = 0; i < 4; i++) {
        float a = i * 1.57079633f;
        vec2 axis(cosf(a), sinf(a)), b(-axis.y, axis.x);
        vec2 tip = pad + axis * (102.f * k);
        ui.line(tip - axis * 12.f - b * 13.f, tip, 4, p.paper);
        ui.line(tip - axis * 12.f + b * 13.f, tip, 4, p.paper);
    }
    disc(pad + thumb * (77.f * k), 56 * k, down(Move) ? p.accent : p.paper, .85f);
    buttons(ui.width, [&](int role, float x, float y, float r, std::string label) {
        bool pressed = down(role);
        if (role == Settings::Board)
            label = g.inCabin() ? "RIP" : g.run.rotary ? "GUN" : label;
        if (role == Settings::Dive && g.floor < 0)
            label = "DIVE";
        if (role == Settings::Rocket && g.rocket.active)
            label = "BURST";
        if (role == Settings::Fire && g.clinging && g.ride >= 0 && g.foes[g.ride].kind == Hornet)
            label = "RIP";
        if (role == Settings::Fire && g.mantle >= 0 && !g.weapon)
            label = "PULL";
        bool ready = role == Settings::Rocket  ? g.run.loaded || g.rocket.active
                     : role == Settings::Pulse ? g.pulseCD <= 0
                                               : true;
        bool active = pressed || (role == Settings::Contracts && ui.contracts);
        unsigned fg = active ? accentText(p) : ready ? p.paper : p.disabled;
        disc({x, y}, r + 4, p.paper, .64f);
        disc({x, y}, r, active ? p.accent : p.ink, .94f);
        if (role == Settings::Pause) {
            for (float side : {-1.f, 1.f})
                ui.line({x + side * 8, y - 14}, {x + side * 8, y + 14}, 9, fg);
        } else {
            const float size = min(22.f, r * 2.15f / label.size());
            ui.center(x, y + size * .33f, label, size, fg);
        }
        if (!ready)
            ui.line({x - .51f * r, y + .51f * r}, {x + .51f * r, y - .51f * r}, 4, p.accent);
    });
}
