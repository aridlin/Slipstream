#include "ui.hpp"

namespace {
// Short perspective view down the launcher. Leave the muzzle empty until
// the third scrap piece chambers a new round.
void launcher(HUD &ui, vec2 origin, bool loaded, const Theme &t) {
    auto p = [&](float x, float y) { return origin + vec2(x, y - .185f * x); };
    auto face = [&](vec2 a, vec2 b, vec2 c, vec2 d, unsigned color) { ui.quad(a, b, c, d, color); };
    auto bright = legibleAccent(t);
    // Bell, tube, wooden sleeve, sight, guard and swept pistol grip.
    face(p(0, -6), p(13, -3), p(13, 3), p(0, 5), t.paper);
    face(p(2, -3), p(5, -2), p(5, 2), p(2, 3), t.ink);
    face(p(12, -3), p(55, -4), p(55, 4), p(12, 3), t.paper);
    face(p(11, -4), p(29, -4), p(31, 4), p(12, 4), bright);
    face(p(10, 0), p(54, 0), p(54, 2), p(11, 2), t.shadow);
    face(p(31, 3), p(38, 3), p(35, 12), p(29, 11), t.paper);
    face(p(45, 3), p(50, 3), p(49, 10), p(45, 10), t.paper);
    ui.line(p(34, 8), p(41, 7), 2, t.paper);
    ui.line(p(41, 7), p(42, 3), 2, t.paper);
    face(p(30, -3), p(31, -8), p(40, -8), p(37, -3), t.paper);
    ui.line(p(48, -4), p(48, -10), 2, t.paper);
    if (!loaded)
        return;
    face(p(56, -2), p(63, -6), p(67, 0), p(56, 2), bright);
    face(p(63, -6), p(70, -6), p(84, 0), p(65, 0), bright);
    face(p(56, 2), p(65, 0), p(84, 0), p(65, 6), t.paper);
    ui.line(p(69, -5), p(67, 4), 2, t.ink);
    ui.line(p(82, 0), p(87, 0), 2, bright);
}
void scrapPiece(HUD &ui, vec2 p, const Theme &t, bool filled) {
    unsigned c = filled ? legibleAccent(t) : t.shadow;
    // A folded skin fragment, with a rivet hole and a torn lower edge.
    auto pt = [&](float x, float y) { return p + vec2(x, y); };
    ui.quad(pt(-8, -5), pt(2, -10), pt(6, 0), pt(-5, 5), c);
    ui.quad(pt(-5, 5), pt(6, 0), pt(1, 8), pt(-2, 6), c);
    ui.quad(pt(2, -10), pt(7, -6), pt(8, 4), pt(6, 0), filled ? t.paper : c);
    ui.quad(pt(-3, -4), pt(-1, -5), pt(0, -3), pt(-2, -2), t.ink);
}
} // namespace

void HUD::flightHUD(Game &g, Renderer &r) {
    const auto &t = r.theme();
    const auto &c = g.run;
    const auto ink = t.ink, paper = t.paper, mark = legibleAccent(t);
    const auto key = [&](auto id) { return pad.enabled ? pad.label(id) : settings.label(id); };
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

    if (g.weapon)
        vitals(g, t);
    const float topRow = g.weapon ? 132.f : 83.f;
    const float lifeX = width - 255;
    const auto slow = key(Settings::TimeSlip);
    const bool airborne = g.floor < 0 && g.mantle < 0 && g.ride < 0;
    const bool canEcho = airborne && !g.extra && !g.charged && c.stage >= 6 && g.echoReady && g.yb >= .25f;
    rect(lifeX, topRow, 225, 69, ink);
    for (int j = 0; j < 2; ++j) {
        vec2 p{lifeX + 11 + j * 11, topRow + 14};
        quad(p, p + vec2(10, -7), p + vec2(10, 7), p, j < c.lives ? mark : t.shadow);
    }
    text(lifeX + 41, topRow + 19, "REWIND " + std::to_string(c.lives) + "/2", 14, paper);
    std::string destination = c.sector() == 6 ? "EXIT 30"
                                              : "BEACON " + std::string(c.sector() == 1 ? "0" : "") +
                                                    std::to_string(c.sector() * interval);
    text(lifeX + 140, topRow + 19, destination, 14, c.beacon() ? mark : paper);
    text(lifeX + 10, topRow + 55, "Yb", 27, mark, true);
    const std::string slowHint = canEcho
                                     ? (g.slowed ? "" : slow + " + ") + key(Settings::Dash) + " ECHO BURST"
                                 : g.slowed  ? "TIME SLOWED"
                                 : g.yb <= 0 ? "LAND TO RECHARGE"
                                 : airborne  ? "HOLD " + slow + " TO SLOW TIME"
                                             : "IN AIR   /   HOLD " + slow;
    text(lifeX + 45, topRow + 42, slowHint, min(14.f, 279.f / slowHint.size()),
         g.slowed || canEcho ? mark : paper);
    for (int k = 0; k < 4; ++k) {
        float a = lifeX + 45 + k * 43.f;
        auto fill = [&](float n, unsigned col) {
            if (n > 0)
                quad({a + 3, topRow + 50}, {a + 3 + 39 * n, topRow + 50}, {a + 39 * n, topRow + 60},
                     {a, topRow + 60}, col);
        };
        fill(1, t.shadow);
        fill(sat(4 * g.yb - k), g.slowed ? paper : mark);
    }

    if (c.kit != Run::Empty) {
        const auto &gear = Run::kits[c.kit];
        const float y = topRow + 74;
        rect(lifeX, y, 225, contracts ? 55 : 30, ink);
        rect(lifeX, y, 4, 30, mark);
        text(lifeX + 13, y + 20, "KIT", 14, mark);
        text(lifeX + 53, y + 20, gear.title, 16, paper);
        if (contracts) {
            std::string effect(gear.desc);
            float span = min(width * .43f, 18.f + float(effect.size()) * 9.f);
            rect(width - 30 - span, y + 30, span, 25, ink);
            text(width - 21 - span, y + 47, effect, min(15.f, (span - 18) / (.61f * effect.size())), paper);
        }
    }

    // Each contract keeps a compact objective and live progress even when
    // the payout column is folded. Numbers follow the route from aircraft 1.
    const int deck = g.boxCraft;
    const bool rewire = c.sideJob() == Run::Rewire;
    const bool panel = rewire && deck >= 0 && deck < int(g.fleet.size());
    const bool lost = !panel || g.fleet[deck].wreck >= 0;
    const bool wing = panel && g.fleet[deck].style == 3;
    const bool sideDone = c.completed & Run::Power;
    const auto number = "#" + std::to_string(deck + 1);
    const float y = (g.weapon && g.floor >= 0 && g.fleet[g.floor].weak()) ? 120.f : 84.f;
    float w = contracts ? 446.f : 287.f;
    rect(30, y, w, contracts ? 168 : 122, ink, .95f);
    text(43, y + 21, "CONTRACTS  " + std::to_string(__builtin_popcount(unsigned(c.completed))) + "/3", 15,
         paper);
    auto hint = pad.enabled ? std::string(contracts ? "JOBS  -" : "JOBS  +")
                            : "[" + key(Settings::Contracts) + "] " + (contracts ? "LESS" : "MORE");
    float hintSize = min(14.f, (w - 162.f) / (.6f * hint.size()));
    text(30 + w - 12 - hint.size() * .6f * hintSize, y + 21, hint, hintSize, mark);
    rect(43, y + 30, w - 26, 1, paper, .38f);
    auto job = [&](int row, Run::Job id, std::string title, std::string progress, bool failed = false) {
        float top = y + 54 + row * 28;
        bool paid = c.completed & id;
        if (paid) {
            line({42, top - 5}, {47, top - 1}, 3, mark);
            line({46, top - 1}, {55, top - 13}, 3, mark);
        } else if (failed) {
            line({43, top - 11}, {53, top - 1}, 2, paper);
            line({43, top - 1}, {53, top - 11}, 2, paper);
        } else {
            vec2 p(48, top - 6);
            quad(p + vec2(0, -5), p + vec2(5, 0), p + vec2(0, 5), p + vec2(-5, 0), mark);
        }
        text(63, top, title, 16, paid ? mark : paper);
        text(303 - progress.size() * 9.6f, top, progress, 16, failed ? paper : mark);
        if (contracts) {
            std::string pay = paid ? "PAID" : failed ? "-" : "+" + c.money(c.bounty(id));
            text(30 + w - 13 - pay.size() * 9.f, top, pay, 15, paid ? mark : paper);
        }
    };
    float left = g.goal() * 1.5f - g.elapsed;
    job(0, Run::Express, "Board cargo in", left < 0 ? "EXPIRED" : timeText(left), left < 0);
    job(1, Run::Mission, c.mission(),
        std::to_string(min(c.objective(), c.progress(g.perfects))) + "/" + std::to_string(c.objective()));
    int progress = c.sideProgress(g.climbed, g.grabs, g.springs, g.dashes, g.reserves);
    std::string side = c.sideName();
    if (panel)
        side += std::string(wing ? " wing " : " plane ") + number;
    bool missed = rewire && lost && !sideDone;
    job(2, Run::Power, side,
        missed ? "LOST" : std::to_string(progress) + "/" + std::to_string(c.sideTarget()), missed);
    if (contracts) {
        rect(43, y + 122, w - 26, 1, paper, .38f);
        std::string help;
        switch (c.sideJob()) {
        case Run::Rewire:
            help = lost ? "The aircraft was destroyed."
                        : std::string(wing ? "Right wingtip" : "Right side near nose") + "   " + grip +
                              " hang   " + key(Settings::Board) + " repair";
            break;
        case Run::ClimbCargo:
            help = "Climb the cargo hanging under helicopters.";
            break;
        case Run::LaunchDeck:
            help = "Jump from a spring deck or air taxi.";
            break;
        case Run::CatchLedge:
            help = "Hold " + grip + " to catch an edge in midair.";
            break;
        case Run::BurstRun:
            help = "Use " + key(Settings::Dash) + " to burst. Land to recharge.";
            break;
        case Run::Reserve:
            help = g.extra ? "Use the spare burst, then refill the flow bar."
                           : "Chain fast landings to fill the flow bar.";
            break;
        }
        if (sideDone)
            help = rewire ? "Power restored." : "Contract paid.";
        text(43, y + 150, help, min(15.f, 695.f / help.size()), paper);
    }
    // The marker is centered over the matching node of the route strip.
    if (panel && width > 1030 && g.fleet.size() > 1) {
        float x = cx - 156 + 312.f * deck / (g.fleet.size() - 1);
        rect(x - 22, 10, 44, 23, ink);
        quad({x - 8, 32}, {x + 8, 32}, {x, 42}, {x, 42}, ink);
        center(x, 27, number, 16, sideDone || lost ? paper : mark);
        if (lost && !sideDone)
            line({x - 15, 28}, {x + 15, 14}, 2, paper);
        else if (sideDone) {
            line({x - 5, 52}, {x, 57}, 4, ink);
            line({x - 1, 57}, {x + 6, 47}, 4, ink);
        } else
            rect(x - 3, 46, 6, 14, mark);
    }
    // The two vanes meet at the audible catch, then lift toward the
    // reticle. The jump window is readable even when effects are muted.
    if (g.pitch < -1.02f && g.floor >= 0 && g.summon > 0 && !g.hitCue.remaining) {
        float close = ease((Game::summonTime - g.summon) / (Game::summonTime - .18f));
        bool ready = g.summon <= .18f;
        float lift = ease(1 - g.summon / .18f);
        for (int j = 0; j < 2; ++j) {
            vec2 tip(cx, 449 + j * 13 + (1 - close) * 22 - lift * 12);
            float span = 15 + (1 - close) * 21;
            for (float pad : {3.f, 0.f}) {
                float half = span + pad;
                auto top = tip - vec2(0, pad);
                auto inside = tip + vec2(0, 6 + pad);
                auto a = tip + vec2(-half, 10), b = tip + vec2(half, 10);
                auto color = pad ? ink : ready ? mark : paper;
                quad(top, b, b + vec2(0, 7 + pad), inside, color);
                quad(top, inside, a + vec2(0, 7 + pad), a, color);
            }
        }
    }
    const float row = g.weapon ? 706 : 756;
    const float launcherX = width - 342;
    rect(launcherX, row - 20, 312, 40, ink);
    launcher(*this, {launcherX + 11, row + 6}, c.loaded || g.summon > 0, t);
    std::string action = key(Settings::Rocket) + (g.rocket.active ? " BURST"
                                                  : !c.loaded     ? " RPG SCRAP"
                                                                  : " RPG");
    if (pad.enabled)
        action = g.rocket.active ? "AIRBURST" : c.loaded ? "RPG" : "RPG SCRAP";
    text(launcherX + 107, row + 6, action, min(17.f, 153.f / action.size()), paper);
    std::string status = g.summon > 0 ? "DRAWING" : g.reloadFX > 0 ? "RELOADED" : c.loaded ? "READY" : "";
    if (!status.empty())
        center(launcherX + 254, row + 6, status, 16, mark);
    else {
        for (int k = 0; k < 3; ++k)
            scrapPiece(*this, {launcherX + 211 + 20.f * k, row}, t, c.scrap > k);
        text(launcherX + 266, row + 6, std::to_string(c.scrap) + "/3", 16, paper);
    }
    if(c.rotary && !g.inCabin()) {
        const int tenth = (c.belt*10+143)/144;
        const std::string ammo = std::to_string(c.scrap + tenth/10) + "." + std::to_string(tenth%10) + " S";
        rect(launcherX,row-63,312,39,ink);
        for (int j=-1;j<2;++j) {
            vec2 a(launcherX+12,row-38+5*j);
            line(a,a+vec2(48,-10),3, j==0?mark:paper);
        }
        line({launcherX+20,row-49},{launcherX+24,row-33},6,mark);
        line({launcherX+49,row-55},{launcherX+53,row-39},5,mark);
        text(launcherX+76,row-38,(pad.enabled ? std::string("GUN") : key(Settings::Board))+"  MINIGUN",16,paper);
        text(launcherX+219,row-38,(c.scrap||c.belt)?ammo:"SCRAP",16,mark);
    }
    if (g.lootFX > 0)
        ribbon(cx, 495 - 75 * (.42f - g.lootFX), "+" + std::to_string(g.lootAmount) + " SCRAP", true);

    if (!lost && !sideDone && !g.atBox && g.mantle < 0) {
        const auto &m = g.fleet[deck].pose;
        float distance = glm::distance(g.p, g.panel());
        bool on = g.floor == deck;
        if (g.nearBox()) {
            ribbon(cx, 520, "HOLD " + grip + "  /  HANG AT POWER BOX", true);
        } else if (on || (distance < 94 && g.last <= deck)) {
            auto at = project(m.world(g.boxBase + vec3(1.47f, .25f, 0)));
            if (at.x > 0 && at.x < width && at.y > 105 && at.y < 707) {
                // Place the label clear of the aiming reticle and draw a
                // tapered pointer to the actual cabinet, even while banking.
                float h = (abs(at.x - cx) < 93 && abs(at.y - 405) < 65) ? 100.f : 58.f;
                float labelY = max(at.y - h, 101.f);
                if (at.x < w + 101 && labelY < y + 192)
                    labelY = y + (contracts ? 198 : 150);
                float dir = labelY < at.y ? 1.f : -1.f;
                line({at.x, labelY}, at, 4, ink);
                quad(at + vec2(-10, -13 * dir), at + vec2(10, -13 * dir), at, at, ink);
                quad(at + vec2(-5, -11 * dir), at + vec2(5, -11 * dir), at + vec2(0, -4 * dir),
                     at + vec2(0, -4 * dir), mark);
                ribbon(at.x, labelY, "POWER " + number + "  " + std::to_string(int(distance + .5f)) + "M",
                       true);
            } else if (on)
                ribbon(cx, 520, wing ? "POWER BOX  /  RIGHT WINGTIP" : "POWER BOX  /  RIGHT SIDE NEAR NOSE",
                       true);
        }
    }
    if (g.inCabin()) {
        const auto &ship = g.foes[g.ride];
        if (g.rideTime < .44f)
            ribbon(cx,556,"BOARDING",true);
        else {
            if (ship.pilot) {
                ribbon(cx,260,ship.pistol < .29f ? "SIDEARM   /   INCOMING" :
                       key(Settings::Fire)+"  PILOT     "+std::to_string(ship.pilot)+"/3",true);
                rect(cx-70,278,140,5,ink);
                rect(cx-70,278,140*sat(1-ship.pistol/1.24f),5,mark);
            } else {
                const int left=int(ceilf(max(0.f,1.94f-ship.fall)*10));
                ribbon(cx,265,"GOING DOWN     "+std::to_string(left/10)+"."+std::to_string(left%10)+" S",true);
            }
            ribbon(cx,560,(ship.stolen ? std::string("MINIGUN TAKEN") :
                        "HOLD "+(pad.enabled ? std::string("RIP") : key(Settings::Board))+"  RIP MINIGUN")+"    /    "+jump+"  BAIL OUT",true);
            if(!ship.stolen && ship.detachTime>0)rect(cx-98,578,196*sat(ship.detachTime/.42f),5,mark);
        }
    } else if (g.mantle >= 0 && !g.pulling) {
        gripHUD(g, r);
    } else if (g.clinging && g.ride >= 0) {
        auto desc = g.foes[g.ride].kind == Hornet ? key(Settings::Fire) + "  RIP APART     " : "";
        if (pad.enabled)
            ribbon(cx, 576, std::string(desc.empty() ? "" : "RIP   /   ") + "JUMP TO LAUNCH   /   LET GO TO DROP", true);
        else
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
        if (reachable) {
            ribbon(cx, 558, grip + "  SCAVENGE", true);
            return;
        }
        bool board = false;
        for (auto &e : g.foes) {
            if (g.grabbable(e)) {
                ribbon(cx, 558, grip + (pad.enabled ? "   /   " : "  GRAB ") + e.name(), true);
                return;
            }
            board |= g.inReach(e);
        }
        if (!board)
            gripHUD(g, r);
    } else if (g.floor >= 0 && g.mantle < 0) {
        gripHUD(g, r);
    }
}

void HUD::rewindHUD(Game &g, Renderer &r) {
    rows.clear();
    auto &t = r.theme();
    auto mark = legibleAccent(t);
    const float cx = width / 2, u = r.rewindPhase, wave = sinf(3.14159265f * u);
    // Opposing blades close over the edges like a film shutter. Skip the
    // streaks and lens movement when the player chose the smooth sky.
    if (!r.sky.smooth()) {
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
    text(cx + 44, 654, std::to_string(g.run.lives) + "/2 CHARGES", 14, t.paper);
    for (int k = 0; k <= 60; k++) {
        float x = cx + 199 - k * 6.8f;
        rect(x, 665, 2.7f, k % 5 ? 7 : 15, (k / 60.f <= ease(u)) ? mark : t.paper);
    }
}
