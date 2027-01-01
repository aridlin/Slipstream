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

// Slanted flight number, call sign and a pair of wing-root gauges. The
// fixed-step timers in Game drive every entrance, pulse and dismissal.
vec2 styleMeter(HUD &ui, const Game::Style &s, const Renderer &r, float top) {
    using Style = Game::Style;
    constexpr const char *grades[] = {"D", "C", "B", "A", "S", "SS", "SSS", ""};
    constexpr const char *names[] = {"DRIFT", "CLIMB", "BREAKAWAY", "AFTERBURN",
                                     "SLINGSHOT", "SUPERSONIC", "SKYFIRE", "SLIPSTREAM"};
    static_assert(std::size(grades) == Style::thresholds.size() && std::size(names) == std::size(grades));
    const auto &theme = r.theme();
    const auto ink = theme.ink, paper = theme.paper, mark = legibleAccent(theme);
    const int rank = s.rank();
    const bool peak = rank == int(std::size(grades)) - 1;
    const bool touch = ui.pad.enabled;
    // On touchscreens Yb sits to the left, USE just below. Reserve
    // extra height for the light-frame warning and expanded contracts.
    const int count = touch && ui.contracts ? 2 : int(s.feed.size());
    const float room = (404.f - top) / (88 + 24 * count);
    const float k = touch ? min({.87f, TouchPad::scale(ui.width), room}) : 1.f;
    const float x = touch ? 282 * TouchPad::scale(ui.width) : 26.f;
    const float life = sat(s.remaining / Style::window);
    const float beat = ease(s.pulse / Style::kickTime);
    const float flash = ease(s.flash / Style::flashTime);
    const float motion = r.sky.smooth() ? 0.f : 1.f;
    const float punch = motion * (beat * .04f + flash * .085f);
    const size_t start = ui.rows.size();
    auto slash = [&](float x, float y, float w, float h, unsigned color, float a = 1.f) {
        float d = h * .215f;
        ui.quad({x + d, y}, {x + w + d, y}, {x + w, y + h}, {x, y + h}, color, a);
    };
    // Fit to the rendered outline, including the narrower triple-S. Shear
    // display letters only. Leave the score and award list on hinted text.
    auto stamp = [&](const char *str, float left, float y, float w, float h, unsigned color) {
        const size_t first = ui.rows.size();
        ui.text(0, 0, str, 60, color, true);
        vec2 lo(9999), hi(-9999);
        for (size_t i = first; i < ui.rows.size(); ++i) {
            lo = glm::min(lo, ui.rows[i].xy);
            hi = glm::max(hi, ui.rows[i].xy);
        }
        float extent = min(w, h * (hi.x - lo.x) / (hi.y - lo.y) * 1.14f);
        for (size_t i = first; i < ui.rows.size(); ++i) {
            auto &pt = ui.rows[i].xy;
            vec2 uv = (pt - lo) / (hi - lo);
            pt = {left + uv.x * extent + h * .215f * (1 - uv.y), y + uv.y * h};
        }
    };
    const float gradeWidth = rank == 6 ? 83.f : rank == 5 ? 66.f : 40.f;
    const float title = peak ? 18.f : 31 + gradeWidth;
    // Offset ink and the split trailing vanes make the promotion visible
    // even against a bright sky or with the monochrome theme selected.
    slash(8, 6, 262, 65, theme.shadow);
    slash(4, 0, 264, 65, ink);
    const float sweep = motion * (1 - s.flash / Style::flashTime);
    for (int j = 0; j < 3; ++j) {
        const float dx = j * 7.f + 19 * flash * motion;
        const float length = 11 + (2 - j) * 4 + 19 * beat * motion;
        slash(269 + dx - j * 6, 4 + j * 18, length, 8, ink);
        slash(270 + dx - j * 6, 5 + j * 18, length - 2, 5, j <= rank / 2 ? mark : paper);
    }
    if (!peak) {
        stamp(grades[rank], 13, 9, gradeWidth, 47, theme.shadow);
        stamp(grades[rank], 15, 6, gradeWidth, 47, flash > .78f ? paper : mark);
    }
    if (peak) {
        slash(16, 3, 244, 39, mark);
        stamp(names[rank], title + 4, 6, 228, 33, ink);
    } else
        stamp(names[rank], title, 7, 255 - title, 28, flash > .78f ? mark : paper);
    const std::string factor = "x" + std::to_string(s.tenths / 10) + "." + std::to_string(s.tenths % 10);
    const float baseline = peak ? 60.f : 55.f;
    ui.text(title, baseline, factor, 20, mark);
    const auto points = std::to_string(s.score());
    ui.text(255 - points.size() * 11.4f, baseline, points, 19, paper);
    // Kick the headline only, leaving the timing marks in a fixed position.
    for (size_t i = start; i < ui.rows.size(); ++i) {
        auto &pt = ui.rows[i].xy;
        pt.x += (pt.x - 26) * punch;
        pt.y += (pt.y - 62) * punch + (269 - pt.x) * (.023f + punch * .16f);
    }
    slash(0, 67, 267, 19, ink);
    const float fill = s.progress() * 20;
    for (int i = 0; i < 20; ++i) {
        const float pos = 5 + i * 12.85f;
        slash(pos, 70, 11, 8, theme.shadow);
        const float amount = sat(fill - i);
        const bool crest = abs(i - sweep * 22.f) < 2 && flash > 0;
        if (amount > 0)
            slash(pos, 70, 11 * amount, 8, crest ? paper : mark);
        if (crest)
            slash(pos, 69, 10, 10, paper, flash * .76f);
    }
    ui.rect(5, 81, 256 * life, 2.5f, life < .3f ? mark : paper);
    float bottom = 86;
    for (int j = 0; j < count; ++j) {
        const auto &award = s.feed[j];
        if (!award.life)
            break;
        size_t first = ui.rows.size();
        float age = Style::notice - award.life;
        float enter = 1 - ease(age / .13f);
        float shift = motion * (j ? -15 * enter : 15 * enter);
        const std::string value = std::to_string(award.points);
        const std::string label = award.name;
        float span = 43 + 10.2f * (value.size() + label.size());
        float y = 90 + j * 24.f;
        slash(2, y, span, 22, ink, .94f);
        ui.text(11, y + 17, "+", 18, mark);
        ui.text(27, y + 17, label, 17, !j && beat > .25f ? mark : paper);
        ui.text(span - 5 - value.size() * 10.2f, y + 17, value, 17, mark);
        float fade = ease(award.life / .35f);
        for (size_t i = first; i < ui.rows.size(); ++i) {
            ui.rows[i].xy.x += shift - motion * 13 * (1 - fade);
            ui.rows[i].col.a *= fade;
        }
        bottom = y + 22;
    }
    // Slide toward the nearest clear edge as the last sliver expires.
    const float exit = 1 - ease(s.remaining / .31f);
    const float offset = motion * exit * (touch ? 22 : -92);
    for (size_t i = start; i < ui.rows.size(); ++i) {
        auto &v = ui.rows[i];
        v.xy = vec2(x + offset, top) + v.xy * k;
        v.col.a *= 1 - exit;
    }
    return {x + 307 * k, top + bottom * k};
}
} // namespace

void HUD::flightHUD(Game &g, Renderer &r) {
    const auto &t = r.theme();
    const auto &c = g.run;
    const auto ink = t.ink, paper = t.paper, mark = legibleAccent(t);
    const auto grip = gripKey(g), jump = key(Settings::Jump);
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

    if (r.partner && !room.peerDown) {
        auto q = project(r.partner->p + vec3(0, 2.4f, 0));
        float distance = glm::distance(g.p, r.partner->p);
        if (distance > 2 && q.y > 156 && q.y < 730 && q.x >= 40 && q.x <= width - 40) {
            ribbon(q.x, q.y - 20, (room.coop ? "ALLY " : "RIVAL ") +
                   std::to_string(int(distance + .5f)) + " M", true);
            quad(q + vec2(-7,-5), q + vec2(7,-5), q + vec2(1,2), q + vec2(-1,2), t.accent);
        }
    }

    if (g.weapon || c.stage>=3)
        vitals(g, t);
    const float topRow = (g.weapon || c.stage>=3) ? 132.f : 83.f;
    const float lifeX = width - 255;
    const auto slow = key(Settings::TimeSlip);
    const bool airborne = g.floor < 0 && g.mantle < 0 && g.ride < 0;
    const bool canEcho = airborne && !g.extra && !g.charged && c.stage >= 6 && g.echoReady && g.yb >= .25f;
    rect(lifeX, topRow, 225, 69, ink);
    const float step = min(11.f, 28.f / max(1, c.rewindLimit));
    for (int j = 0; j < c.rewindLimit; ++j) {
        vec2 p{lifeX + 8 + j * step, topRow + 14};
        quad(p, p + vec2(step - 1, -7), p + vec2(step - 1, 7), p, j < c.lives ? mark : t.shadow);
    }
    text(lifeX + 41, topRow + 19, c.rewindLimit ? "REWIND " + std::to_string(c.lives) + "/" + std::to_string(c.rewindLimit) : "REWIND OFF", 14, paper);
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
        // The touch hand controls occupy the strip beneath Time Slip.
        // Leave the kit to their left even while both hands are stowed.
        const float y = pad.enabled ? 206.f : topRow + 74;
        const float right = width - (pad.enabled ? 294 * TouchPad::scale(width) : 30.f);
        const float x = right - 225;
        rect(x, y, 225, contracts ? 55 : 30, ink);
        rect(x, y, 4, 30, mark);
        text(x + 13, y + 20, "KIT", 14, mark);
        text(x + 53, y + 20, gear.title, 16, paper);
        if (contracts) {
            std::string effect(gear.desc);
            const float available = pad.enabled ? max(225.f, right - 484) : width * .43f;
            float span = min(available, 18.f + float(effect.size()) * 9.f);
            rect(right - span, y + 30, span, 25, ink);
            text(right + 9 - span, y + 47, effect, min(15.f, (span - 18) / (.61f * effect.size())), paper);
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
    const float y = ((g.weapon || c.stage>=3) && g.floor >= 0 && g.fleet[g.floor].weak()) ? 120.f : 84.f;
    float w = contracts ? 446.f : 287.f;
    rect(30, y, w, contracts ? 168 : 122, ink, .95f);
    text(43, y + 21, "CONTRACTS  " + std::to_string(__builtin_popcount(unsigned(c.completed))) + "/3", 15,
         paper);
    auto hint = pad.enabled ? std::string(contracts ? "JOBS  -" : "JOBS  +")
                            : key(Settings::Contracts) + " " + (contracts ? "LESS" : "MORE");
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
        if (!g.canClimb() && (rewire || c.sideJob() == Run::CatchLedge || c.sideJob() == Run::ClimbCargo))
            help = "Stow a gun to free a hand.";
        if (sideDone)
            help = rewire ? "Power restored." : "Contract paid.";
        text(43, y + 150, help, min(15.f, 695.f / help.size()), paper);
    }
    vec2 styleEdge{};
    if (settings.style && g.style.chain && !g.dead)
        styleEdge = styleMeter(*this, g.style, r, y + (contracts ? 184 : 138));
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
    const float row = g.weapon || c.stage>=3 ? 706 : 756;
    const float launcherX = width - 342;
    rect(launcherX, row - 20, 312, 40, ink);
    launcher(*this, {launcherX + 11, row + 6}, c.loaded || g.summon > 0, t);
    bool live=c.airburst && (g.summon>0 || g.rocket.active);
    const auto rocketKey=key(Settings::Rocket);
    if(c.airburst) {
        vec2 a(launcherX+78,row-4);
        for(float k:{9.f,5.f,2.f})
            quad(a+vec2(-k,0),a+vec2(0,-k),a+vec2(k,0),a+vec2(0,k),k==5?ink:mark);
    }
    std::string action=pad.enabled?std::string{}:rocketKey+" ";
    action+=live?"BURST":c.loaded || g.rocket.active?"RPG":"SCRAP";
    text(launcherX + 104, row + 6, action, min(17.f, 151.f / action.size()), paper);
    std::string status = g.airburstQueued?"PRIMED":g.rocket.active?(live?"AUTO":"IMPACT"):
        g.summon>0?"DRAWING":g.reloadFX>0?"RELOADED":c.loaded?(c.airburst?"AIRBURST":"READY"):"";
    if(g.onMissile() && !c.airburst){
        const std::string command = pad.enabled ? std::string("USE") : key(Settings::Board);
        ribbon(cx,481,"HOLD "+command+(g.panelOpen()?"   /   PULL MODULE":"   /   PRY OPEN PANEL"),true);
        rect(cx-139,496,278,12,ink);
        rect(cx-136,499,272*sat(g.panelProgress),6,mark);
        rect(cx-136+272*Game::panelLatchPoint,497,3,10,paper);
    } else if (g.moduleFX>0) {
        ribbon(cx,480,"AIRBURST FITTED    /    "+rocketKey+" TWICE TO BOOST",true);
    } else if (g.recoveryFX>0) {
        ribbon(cx,481,"BLAST LIFT",true);
    } else if (g.floor<0 && g.ride<0 && g.mantle<0 && g.velocity.y<-6 &&
               g.p.y < g.localDeckY()-3 && !g.dead) {
        if(c.airburst && (live || c.loaded)) ribbon(cx,481,rocketKey+(live?"   DETONATE":"  "+rocketKey+"    /    BLAST LIFT"),true);
        else if(c.rotary && (c.scrap||c.belt)) ribbon(cx,481,"AIM DOWN   /   "+key(Settings::Board)+"   MINIGUN LIFT",true);
    }
    if (g.lockout() && g.flagship) for(const auto &boss:g.foes) if(boss.kind==Cathedral && boss.hp>0){
        float w=min(382.f,width*.35f);
        rect(cx-w/2,80,w,39,ink);
        std::string label=g.bossShielded()?"CATHEDRAL   /   BREAK RELAYS":g.bossPhase==3?"CATHEDRAL   /   LAST PASS":"CATHEDRAL   /   HIT CORE";
        center(cx,102,label,min(16.f,w/18.f),paper);
        rect(cx-w/2+4,108,(w-8)*boss.hp/boss.plating(),7,mark);
        break;
    }
    if(g.finaleFX>0) ribbon(cx,154,"CATHEDRAL DOWN   /   BAY OPEN",true);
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
        const auto rotaryHint = (pad.enabled ? std::string("GUN") : key(Settings::Board)) + "  MINIGUN";
        text(launcherX+76,row-38,rotaryHint,min(16.f,224.f/rotaryHint.size()),paper);
        text(launcherX+219,row-38,(c.scrap||c.belt)?ammo:"SCRAP",16,mark);
    }
    if (g.lootFX > 0)
        ribbon(cx, 495 - 75 * (.42f - g.lootFX), "+" + std::to_string(g.lootAmount) + " SCRAP", true);

    if (!lost && !sideDone && !g.atBox && g.mantle < 0) {
        const auto &m = g.fleet[deck].pose;
        float distance = glm::distance(g.p, g.panel());
        bool on = g.floor == deck;
        if (g.nearBox()) {
            ribbon(cx, 520, g.canClimb() ? "HOLD " + grip + "  /  HANG AT POWER BOX"
                                         : key(Settings::Swap) + " OR " + key(Settings::RightGun) + "  STOW TO HANG", true);
        } else if (on || (distance < 94 && g.last <= deck)) {
            auto at = project(m.world(g.boxBase + vec3(1.47f, .25f, 0)));
            if (at.x > 0 && at.x < width && at.y > 105 && at.y < 707) {
                // Place the label clear of the aiming reticle and draw a
                // tapered pointer to the actual cabinet, even while banking.
                float h = (abs(at.x - cx) < 93 && abs(at.y - 405) < 65) ? 100.f : 58.f;
                float labelY = max(at.y - h, 101.f);
                if (at.x < w + 101)
                    labelY = max(labelY, y + (contracts ? 198.f : 150.f));
                if (at.x < styleEdge.x + 98)
                    labelY = max(labelY, styleEdge.y + 22.f);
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
                       triggerKey(g)+"  PILOT     "+std::to_string(ship.pilot)+"/3",true);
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
        const auto rip = g.leftSnag ? key(Settings::Grab) : triggerKey(g);
        auto desc = g.foes[g.ride].kind == Hornet ? rip + "  RIP APART     " : "";
        const auto launch = g.onMissile() ? "  LAUNCH" : "  JUMP + SLASH";
        if (pad.enabled)
            ribbon(cx, 576, std::string(desc.empty() ? "" : "RIP   /   ") +
                       (g.onMissile() ? "JUMP TO LAUNCH" : "JUMP TO SLASH") + "   /   LET GO TO DROP", true);
        else
            ribbon(cx, 576, desc + jump + launch + "     RELEASE  DROP", true);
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
    text(cx + 44, 654, std::to_string(g.run.lives) + "/" + std::to_string(g.run.rewindLimit) + " CHARGES", 14, t.paper);
    for (int k = 0; k <= 60; k++) {
        float x = cx + 199 - k * 6.8f;
        rect(x, 665, 2.7f, k % 5 ? 7 : 15, (k / 60.f <= ease(u)) ? mark : t.paper);
    }
}
