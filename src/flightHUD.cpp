#include "ui.hpp"

void HUD::flightHUD(Game &g, Renderer &r) {
    const auto &t = r.theme();
    const auto &c = g.run;
    const auto ink = t.ink, paper = t.paper, mark = legibleAccent(t);
    const auto key = [&](auto id) { return settings.label(id); };
    const auto grip = key(Settings::Grab), jump = key(Settings::Jump);
    const float cx = width / 2;
    auto ribbon = [&](float x, float y, std::string str, bool highlight = false) {
        float half = 11 + str.size() * 4.86f;
        x = clamp(x, half + 8, width - half - 8);
        rect(x - half, y - 16, half * 2, 32, ink);
        center(x, y + 5, str, 16, highlight ? mark : paper);
    };
    auto project = [&](vec3 at) {
        auto q = r.vp * glm::vec4(at, 1);
        if (q.w < .04f)
            return vec2(-999);
        return vec2(cx + cx * q.x / q.w, 405 - 405 * q.y / q.w);
    };

    // Cut the hearts and armour from one outline each. Their dark keylines
    // survive bright cloud cover, including a white custom accent.
    if (g.weapon) {
        float w = width - 30;
        rect(w - 12 - c.capacity * 32, 82, 12 + c.capacity * 32, c.shields ? 52 : 33, ink);
        for (int i = 0; i < c.capacity; i++) {
            const vec2 p(w - 22 - i * 32, 98);
            vec2 prev = p + vec2(0, -3.2f);
            for (int j = 1; j <= 48; j++) {
                float a = j * .130899694f;
                vec2 next =
                    p + vec2(11 * powf(sinf(a), 3.f),
                             -(13 * cosf(a) - 5 * cosf(a * 2) - 2 * cosf(a * 3) - cosf(a * 4)) * .64f);
                quad(p, prev, next, p, i < c.hearts ? mark : t.shadow);
                prev = next;
            }
        }
        for (int j = 0; j < c.shields; j++) {
            vec2 a(w - 22 - j * 32, 114);
            quad(a + vec2(-8, 1), a + vec2(8, 1), a + vec2(7, 9), a + vec2(-7, 9), paper);
            quad(a + vec2(-7, 9), a + vec2(7, 9), a + vec2(0, 15), a + vec2(0, 15), paper);
        }
    }

    const float topRow = g.weapon ? (c.shields ? 141.f : 120.f) : 83.f;
    float lifeX = width - 165;
    rect(lifeX, topRow, 135, 28, ink);
    for (int j = 0; j < 2; j++) {
        vec2 p{lifeX + 11 + j * 11, topRow + 14};
        quad(p, p + vec2(10, -7), p + vec2(10, 7), p, c.lives ? mark : t.shadow);
    }
    text(lifeX + 41, topRow + 19, "REWIND " + std::to_string(c.lives), 15, paper);

    bool expanded = contracts || (!g.started && g.mantle < 0);
    float y = (g.weapon && g.floor >= 0 && g.fleet[g.floor].weak()) ? 120.f : 84.f;
    float w = expanded ? 355 : 214;
    rect(30, y, w, expanded ? 142 : 33, ink, .96f);
    text(43, y + 22, key(Settings::Contracts) + "  CONTRACTS", 15, paper);
    int total = __builtin_popcount(unsigned(c.completed));
    text(30 + w - 46, y + 22, std::to_string(total) + "/3", 15, mark);
    if (expanded) {
        auto job = [&](int row, Run::Job id, std::string title) {
            float top = y + 50 + row * 34;
            bool paid = c.completed & id;
            if (paid) {
                line({43, top - 5}, {47, top - 1}, 3, mark);
                line({47, top - 1}, {55, top - 12}, 3, mark);
            }
            std::string price = paid ? "PAID" : "+" + c.money(c.bounty(id));
            text(61, top, title, 15, paid ? mark : paper);
            text(30 + w - 15 - price.size() * 9, top, price, 15, mark);
        };
        job(0, Run::Express, "Board by " + timeText(g.goal() * 1.5f));
        job(1, Run::Mission,
            std::string(c.mission()) + " " + std::to_string(min(c.objective(), c.progress(g.perfects))) +
                "/" + std::to_string(c.objective()));
        job(2, Run::Power, "Rewire first plane");
    }
    const float row = g.weapon ? 706 : 756;
    rect(width - 282, row - 19, 252, 39, ink);
    text(width - 267, row + 6, key(Settings::Rocket) + (g.rocket.active ? "  BURST" : "  RPG"), 16, paper);
    auto label = g.reloadFX > 0 ? "RELOADED" : c.loaded ? "READY" : std::to_string(c.scrap) + "/3 SCRAP";
    text(width - 143, row + 6, label, 16, mark);
    if (g.lootFX > 0)
        ribbon(cx, 495 - 75 * (.42f - g.lootFX), "+" + std::to_string(g.lootAmount) + " SCRAP", true);

    if (!g.last && g.floor == 0 && !(c.completed & Run::Power)) {
        const auto &m = g.fleet[0].pose;
        auto at = project(m.world({1.47f, .36f, g.boxZ}));
        if (g.nearBox())
            ribbon(cx, 520, grip + "  HANG AT POWER BOX", true);
        else if (at.x > 15 && at.x < width - 15 && at.y > 185 && at.y < 572) {
            for (float s : {-1.f, 1.f})
                line(at + vec2(s * 9, -9), at, 5, ink);
            ribbon(at.x, at.y - 29, "POWER", true);
        }
    }
    if (g.mantle >= 0 && !g.pulling) {
        bool repair = g.atBox && !(c.completed & Run::Power);
        std::string action = repair ? key(Settings::Board) + "  REWIRE"
                                    : (g.hands == 1 ? grip : key(Settings::Fire)) + "  PULL UP";
        if (g.atBox && !repair)
            action = "POWER RESTORED";
        ribbon(cx, 584, action + "     " + jump + "  VAULT     RELEASE  DROP", true);
        rect(cx - 104, 606, 208, 10, ink);
        rect(cx - 101, 609, 202 * sat(1 - g.gripAge / 6.f), 4, mark);
    } else if (g.clinging && g.ride >= 0) {
        auto desc = g.foes[g.ride].kind == Hornet ? key(Settings::Fire) + "  RIP APART     " : "";
        ribbon(cx, 576, desc + jump + "  LAUNCH     RELEASE  DROP", true);
    } else if (g.floor < 0 && g.ride < 0 && g.mantle < 0) {
        bool reachable = false;
        for (auto &p : g.parts)
            if (p.age < 3.f) {
                vec2 at = project(p.pos);
                bool can = g.recoverable(p);
                if (at.x < 20 || at.x > width - 20 || at.y < 115 || at.y > 686)
                    continue;
                for (float x : {-1.f, 1.f})
                    for (float y : {-1.f, 1.f}) {
                        line(at + vec2(12 * x, 0), at + vec2(0, 12 * y), 6, ink);
                        line(at + vec2(12 * x, 0), at + vec2(0, 12 * y), 3, can ? mark : paper);
                    }
                reachable |= can;
            }
        if (reachable)
            ribbon(cx, 558, grip + "  SCAVENGE", true);
        else
            for (auto &e : g.foes)
                if (g.grabbable(e)) {
                    ribbon(cx, 558, grip + "  GRAB " + e.name(), true);
                    break;
                }
    }
}

void HUD::rewindHUD(Game &g, Renderer &r) {
    rows.clear();
    auto &t = r.theme();
    auto mark = legibleAccent(t);
    const float cx = width / 2, u = r.rewindPhase, wave = sinf(3.14159265f * u);
    // Opposing blades close over the edges like a film shutter. Skip the
    // streaks and lens movement when the player chose the smooth sky.
    if (!r.sky.smooth) {
        for (int i = 0; i < 78; i++) {
            float a = 2.399963f * i;
            vec2 dir{cosf(a), sinf(a)}, normal{-dir.y, dir.x};
            float extent = min(cx / max(.001f, abs(dir.x)), 405 / max(.001f, abs(dir.y)));
            float age = fmodf(i * .731f + ease(u) * 1.6f, 1.f);
            vec2 p = vec2(cx, 405) + dir * extent * (1.09f - .51f * age);
            vec2 v = dir * (62 + 95.f * age) * wave;
            vec2 n = normal * (.9f + 3 * (1 - age));
            quad(p, p + v - n, p + 1.23f * v, p + v + n, i % 4 == 0 ? t.accent : t.paper, wave * .62f);
        }
    }
    float blade = 22 + 38 * wave;
    quad({0, 0}, {width, 0}, {width, blade * .52f}, {0, blade}, t.ink);
    quad({0, 810}, {width, 810}, {width, 810 - blade}, {0, 810 - blade * .52f}, t.ink);
    quad({cx - 234, 593}, {cx + 252, 593}, {cx + 228, 694}, {cx - 258, 694}, t.ink);
    for (int i = 0; i < 2; i++) {
        vec2 origin(cx - 202 + i * 28, 630);
        quad(origin, origin + vec2(25, -18), origin + vec2(25, 18), origin, mark);
    }
    text(cx - 132, 646, "REWIND", 47, t.paper, true, -.04f);
    text(cx + 44, 632, "-" + timeText(ease(u) * r.rewindSeconds), 21, mark);
    text(cx + 44, 654, std::to_string(g.run.lives) + " REMAINING", 14, t.paper);
    for (int k = 0; k <= 60; k++) {
        float x = cx + 199 - k * 6.8f;
        rect(x, 665, 2.7f, k % 5 ? 7 : 15, (k / 60.f <= ease(u)) ? mark : t.paper);
    }
}
