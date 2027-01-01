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
        if (!visible(role, g) || !ui.school.uses(role))
            return;
        const bool pressed = down(role);
        const bool extracting = role == Settings::Board && g.onMissile() && !g.run.airburst;
        const bool launcher = role == Settings::Rocket;
        const bool drawing = g.summon > 0 || g.rocket.active;
        const bool burst = launcher && g.run.airburst && drawing && !g.airburstQueued &&
                           g.ride < 0 && g.mantle < 0;
        const bool loaded = g.run.loaded && !drawing && !g.clinging && g.mantle < 0 &&
                            !g.inCabin() && g.rocketFX < .18f;
        const bool rescue = launcher && g.run.airburst && g.fallGrace > 0 && g.velocity.y < 0 &&
                            (loaded || (burst && (!g.rocket.active || g.rocket.age <= .075f)));
        const char *above = nullptr;
        if (extracting)
            above = pressed && g.panelOpen() ? "PULL" : "HOLD";
        else if (role == Settings::Board && g.inCabin())
            label = g.captureReady() ? "FLY" : "RIP";
        else if (role == Settings::Board && g.canJoinLift())
            label = "USE";
        else if (role == Settings::Board && g.run.rotary && g.ride < 0 && g.mantle < 0) {
            bool boarding = false;
            for (const Enemy &enemy : g.foes)
                boarding |= g.inReach(enemy);
            above = boarding ? "RIDE" : "GUN";
        }
        if (role == Settings::Dive && g.floor < 0)
            label = "DIVE";
        if (burst) {
            above = rescue ? "SAVE" : "RPG";
            label = "BURST";
        } else if (rescue) {
            above = "2x TAP";
        }
        if (g.rules.peaceful && role == Settings::Fire)
            label = "GRIP";
        if (role == Settings::Fire && g.clinging && g.ride >= 0 && g.foes[g.ride].kind == Hornet)
            label = "RIP";
        if (role == Settings::Fire && g.mantle >= 0 && !g.weapon)
            label = "PULL";
        const bool left = role == Settings::Swap, right = role == Settings::RightGun;
        const bool drawn = (left && g.run.leftGun()) || (right && g.run.rightGun());
        if (left || right)
            above = drawn ? "STOW" : "DRAW";
        bool ready = launcher                  ? burst || loaded
                     : role == Settings::Pulse ? g.pulseCD <= 0
                     : role == Settings::Grab  ? g.canClimb()
                                                : true;
        bool active = pressed || drawn || rescue || (role == Settings::Contracts && ui.contracts);
        unsigned fg = active ? accentText(p) : ready ? p.paper : p.disabled;
        bool signal = extracting || burst || rescue || (launcher && g.moduleFX > 0);
        if (signal)
            disc({x, y}, r + 12, p.ink, .90f);
        disc({x, y}, r + (signal ? 9 : 4), signal ? p.accent : p.paper, signal ? 1.f : .64f);
        disc({x, y}, r, active ? p.accent : p.ink, .94f);
        if (extracting || rescue) {
            // Trace the same bevels as the control, starting at twelve.
            const float amount = extracting ? g.panelProgress : min(1.f, g.fallGrace / Game::fallWindow);
            const float h = r * .76f + 4, a = h * .62f;
            const vec2 rim[] = {{0, -h}, {a, -h}, {h, -a}, {h, a}, {a, h},
                                {-a, h}, {-h, a}, {-h, -a}, {-a, -h}, {0, -h}};
            float left = amount * (8 * a + 5.656854f * (h - a));
            for (int i = 0; i < 9 && left > .01f; ++i) {
                float length = glm::distance(rim[i], rim[i + 1]);
                vec2 end = glm::mix(rim[i], rim[i + 1], min(1.f, left / length));
                ui.line(vec2(x, y) + rim[i], vec2(x, y) + end, 5, active ? accentText(p) : p.paper);
                left -= length;
            }
        }
        if (role == Settings::Pause) {
            for (float side : {-1.f, 1.f})
                ui.line({x + side * 8, y - 14}, {x + side * 8, y + 14}, 9, fg);
        } else {
            const float size = min(22.f, r * 2.15f / label.size());
            if (above)
                ui.center(x, y - .12f * r, above, .29f * r, fg);
            ui.center(x, y + (above ? .35f * r : size * .33f), label, size, fg);
        }
        if (!ready)
            ui.line({x - .51f * r, y + .51f * r}, {x + .51f * r, y - .51f * r}, 4, p.accent);
    });
}
