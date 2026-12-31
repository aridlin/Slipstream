#include "ui.hpp"
#include "items.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdexcept>
INCLUDE_ASSET(barlow, "display.ttf");
INCLUDE_ASSET(plex, "mono.ttf");
namespace {
constexpr float texW = 2048, texH = 2048;
constexpr float dims[2] = {42, 208};
const char *labels[3] = {"SPORT", "RUSH", "REDLINE"};
glm::vec4 rgba(unsigned c, float a = 1) {
    return glm::vec4(channels(c), 255 * a) / 255.f;
}
std::string two(int x) {
    return (x < 10 ? "0" : "") + std::to_string(x);
}
std::string serial(uint32_t x) {
    char s[16];
    snprintf(s, sizeof s, "%08X", x);
    return s;
}
} // namespace
std::string timeText(float t) {
    int u = int(t * 100 + .0001f);
    return two(u / 6000) + ":" + two(u / 100 % 60) + "." + two(u % 100);
}
void HUD::init() {
    std::vector<unsigned char> map(texW * texH);
    FT_Library lib;
    if (FT_Init_FreeType(&lib))
        throw std::runtime_error("FreeType unavailable");
    int x = 4, y = 4, h = 0;
    for (int k = 0; k < 2; k++) {
        FT_Face face;
        if (FT_New_Memory_Face(lib, k ? barlow : plex, k ? barlow_end - barlow : plex_end - plex, 0, &face))
            throw std::runtime_error("Font load failed");
        FT_Set_Pixel_Sizes(face, 0, dims[k]);
        for (int i = 32; i < 127 + (k == 0); i++) {
            const auto code = i == 127 ? 0x142 : i;
            if (!FT_Get_Char_Index(face, code) || FT_Load_Char(face, code, FT_LOAD_RENDER))
                throw std::runtime_error("Missing glyph");
            auto p = face->glyph;
            auto &m = p->bitmap;
            if (x + m.width + 5 > texW) {
                y += h + 6;
                x = 4;
                h = 0;
            }
            if (y + m.rows >= texH)
                throw std::runtime_error("Font atlas full");
            glyphs[k][i] = {float(p->bitmap_left),
                            float(p->bitmap_top),
                            float(m.width),
                            float(m.rows),
                            x / texW,
                            y / texH,
                            p->advance.x / 64.f};
            for (unsigned j = 0; j < m.rows; j++)
                std::copy_n(m.buffer + m.pitch * j, m.width, map.data() + int(texW) * (y + j) + x);
            x += m.width + 5;
            h = max(h, int(m.rows));
        }
        FT_Done_Face(face);
    }
    FT_Done_FreeType(lib);
    font = greyTex(texW, texH, map.data(), true);
    prog = shader(R"(#version 330 core
 layout(location=0)in vec2 pos;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;
 uniform float width;out vec2 st;out vec4 ink;
 void main(){st=uv;ink=color;gl_Position=vec4(pos.x/width*2.-1.,1.-pos.y/405.,0.,1.);}
 )",
                  R"(#version 330 core
 in vec2 st;in vec4 ink;uniform sampler2D letters;out vec4 color;
 void main(){color=ink;if(st.x>=0.)color.a*=texture(letters,st).r;}
 )");
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (unsigned i = 0; i < 3; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i == 2 ? 4 : 2, GL_FLOAT, GL_FALSE, sizeof(Pt), (void *)(i * sizeof(vec2)));
    }
}
void HUD::quad(vec2 a, vec2 b, vec2 c, vec2 d, unsigned rgb, float alpha) {
    for (vec2 v : {a, b, c, a, c, d})
        rows.push_back({v, {-1, -1}, rgba(rgb, alpha)});
}
void HUD::rect(float x, float y, float a, float b, unsigned c, float alpha) {
    quad({x, y}, {x + a, y}, {x + a, y + b}, {x, y + b}, c, alpha);
}
void HUD::line(vec2 a, vec2 b, float w, unsigned c) {
    vec2 n = glm::normalize(vec2(b.y - a.y, a.x - b.x)) * w * .5f;
    quad(a - n, b - n, b + n, a + n, c);
}
void HUD::text(float x, float y, const std::string &str, float size, unsigned color, bool title,
               float angle) {
    float s = size / dims[title], dx = 0;
    for (size_t i = 0; i < str.size(); ++i) {
        unsigned char ch = str[i];
        if (!title && ch == 0xc5 && i + 1 < str.size() && static_cast<unsigned char>(str[i + 1]) == 0x82) {
            ch = 127; // Last atlas slot is the Polish currency sign's l with stroke.
            ++i;
        } else if (ch < 32 || ch > 126)
            continue;
        auto g = glyphs[title][int(ch)];
        for (int q : {0, 1, 3, 0, 3, 2}) {
            float a = (q & 1) * g.w, b = (q >> 1) * g.h;
            float u = dx + (a + g.left) * s, v = (b - g.up) * s;
            rows.push_back(
                {{x + u - v * angle, y + v + u * angle}, {g.u + a / texW, g.v + b / texH}, rgba(color)});
        }
        dx += (g.adv - (title ? dims[title] * .023f : 0)) * s;
    }
}
void HUD::center(float x, float y, const std::string &s, float sz, unsigned c) {
    const auto columns =
        std::count_if(s.begin(), s.end(), [](unsigned char ch) { return (ch & 0xc0) != 0x80; });
    text(x - glyphs[0]['0'].adv * sz * columns / (2 * dims[0]), y, s, sz, c);
}
bool HUD::button(Action id, Hit b) {
    if (b.has(mouseX, mouseY)) {
        hot = id;
        return true;
    }
    return false;
}
void HUD::draw(Game &g, Renderer &r, Mode mode, float mx, float my, bool mute, float best) {
    const auto &[themeName, black, shadow, accent, white, disabled] = r.theme();
    rows.clear();
    hot = None;
    width = 810.f * r.w / r.h;
    mouseX = mx * width;
    mouseY = my * 810.f;
    float cx = width / 2, edge = width * .046f;
    const auto legible = legibleAccent(r.theme()), reversed = accentText(r.theme());
    const auto key = [&](Settings::Bind id) { return settings.label(id); };
    auto weapons =
        key(Settings::Fire) + " FIRE   " + key(Settings::Pulse) + " EMP   " + key(Settings::Board) + " RIDE";
    auto box = [&](float x, float y, float a, float b, unsigned col) {
        rect(x, y, a, b, black);
        rect(x + 2, y + 2, a - 4, b - 4, col);
    };
    auto primary = [&](float x, float y, float w, Action action, std::string label) {
        bool over = button(action, {x, y, w, 73});
        rect(x + 5, y + 5, w, 73, black);
        box(x, y, w, 73, over ? white : accent);
        text(x + 21, y + 51, label, 47, over ? black : reversed, true);
        line({x + w - 66, y + 37}, {x + w - 24, y + 37}, 8, over ? black : reversed);
        for (float d : {1.f, -1.f})
            line({x + w - 41, y + 37 + 14 * d}, {x + w - 23, y + 37}, 7, over ? black : reversed);
    };
    auto themeSelector = [&](float x, float y) {
        const bool back = button(PrevTheme, {x, y, 34, 37});
        const bool forward = button(NextTheme, {x + 34, y, 192, 37});
        box(x, y, 226, 37, white);
        if (back || forward)
            rect(x + (back ? 2 : 192), y + 2, 32, 33, accent);
        center(x + 17, y + 25, "<", 20, back ? reversed : black);
        center(x + 209, y + 25, ">", 20, forward ? reversed : black);
        rect(x + 34, y + 2, 2, 33, black);
        rect(x + 190, y + 2, 2, 33, black);
        rect(x + 46, y + 9, 20, 19, shadow);
        quad({x + 55, y + 9}, {x + 66, y + 9}, {x + 66, y + 28}, {x + 46, y + 28}, accent);
        text(x + 74, y + 24, std::string("THEME ") + themeName, 15, black);
    };
    if (mode == Mode::Menu) {
        float sc = std::min(width / 1440.f, 1.f);
        rect(edge, 36, 212, 34, white);
        for (int j = 0; j < 3; j++) {
            float x = edge + 9 + 6 * j, y = 43 + 7 * j;
            quad({x, y}, {x + 43 - 11 * j, y}, {x + 38 - 11 * j, y + 5}, {x + 5, y + 5}, black);
        }
        text(edge + 67, 59, "AIRBORNE ROGUE", 16, black);
        float right = width - edge;
        const bool compact = right - edge < 925;
        if (!compact)
            rect(edge + 235, 52, right - edge - 908, 2, black);
        themeSelector(compact ? right - 226 : right - 538, compact ? 83 : 35);
        float sx = compact ? right - 343 : right - 655, sy = compact ? 83.f : 35.f;
        bool opts = button(OpenSettings, {sx, sy, 109, 37});
        box(sx, sy, 109, 37, opts ? accent : white);
        center(sx + 54, sy + 24, "SETTINGS", 16, opts ? reversed : black);
        bool musicOver = button(ToggleMusic, {right - 304, 35, 70, 37});
        box(right - 304, 35, 70, 37, musicOver ? accent : white);
        center(right - 269, 59, quiet ? "B OFF" : "MUSIC", 15, musicOver ? reversed : black);
        for (int i = 0; i < 3; i++) {
            float x = right - 226 + 78 * i;
            bool over = button(i == 0 ? Mute : i == 1 ? Full : Quit, {x, 35, 70, 37});
            box(x, 35, 70, 37, over ? accent : white);
            center(x + 35, 59,
                   i == 0   ? (mute ? "UNMUTE" : "MUTE")
                   : i == 1 ? "F11"
                            : "QUIT",
                   15, over ? reversed : black);
        }
        float x = edge + 8, y = 263;
        text(x, y, "SLIP", 192 * sc, black, true, -.065f);
        for (int j = 0; j < 3; j++) {
            float a = x + (295 - 4 * j) * sc, b = y - (86 - j * 22) * sc;
            quad({a, b}, {a + (119 - 33 * j) * sc, b - 8 * sc}, {a + (94 - 33 * j) * sc, b + 10 * sc},
                 {a - 4 * sc, b + 16 * sc}, black);
        }
        y += 151 * sc;
        for (int i = 0; i < 14; i++) {
            float a = i * .4488f;
            text(x + 4 * sc * cosf(a), y + 5 * sc + 8 * sc * sinf(a), "STREAM", 190 * sc, black, true,
                 -.065f);
        }
        text(x, y, "STREAM", 190 * sc, accent, true, -.065f);
        float bw = 326;
        rect(edge, 441, 326, 33, black);
        const auto parts = g.run.book.parts;
        text(edge + 12, 463,
             parts < 6    ? "6 PARTS    /   START WITH SCRAP"
             : parts < 12 ? "12 PARTS   /   EXTRA HEART"
             : parts < 24 ? "24 PARTS   /   RESCUE LINE"
                          : "BEACON ONLINE   /   RESCUE LINE",
             15, white);
        box(edge, 488, bw, 48, white);
        for (int j : {0, 1}) {
            float a = edge + 3 + (bw - 47) * j;
            bool hovered = button(j ? Next : Prev, {a, 489, 44, 45});
            if (hovered)
                rect(a, 491, 42, 42, accent);
            center(a + 21, 520, j ? ">" : "<", 24, hovered ? reversed : black);
        }
        center(edge + bw * .5f, 518,
               std::string(labels[g.difficulty]) + "  /  " + std::to_string((g.fleet.size() - 1) * stages) +
                   " JUMPS",
               17, black);
        bool over = button(New, {edge, 545, bw, 42});
        rect(edge, 545, bw, 42, black);
        text(edge + 14, 572, "SEED " + serial(g.seed), 16, white);
        text(edge + 226, 572, "[N] NEW", 17, over ? white : legible);
        if (hasSave) {
            primary(edge, 600, bw, ContinueRun, "CONTINUE");
            float left = edge + bw + 14;
            rect(left, 600, 219, 33, black);
            text(left + 10, 623, "[C]   STAGE " + two(savedStage) + " / 06", 16, white);
            bool start = button(Play, {left, 637, 219, 36});
            box(left, 637, 219, 36, start ? accent : white);
            center(left + 109, 661, "[J]  NEW RUN", 16, start ? reversed : black);
        } else
            primary(edge, 600, bw, Play, "START RUN");
        rect(edge, 689, 326, 33, black);
        text(edge + 12, 712,
             "BEACON  " + two(g.run.book.parts) + "/24    ESCAPES  " + two(g.run.book.convoys), 16, white);
        if (best > 0) {
            rect(edge + 336, 689, 192, 33, black);
            text(edge + 348, 712, "BEST  " + timeText(best), 17, white);
        }
        rect(0, 738, width, 72, black);
        std::string keys = key(Settings::Forward) + " " + key(Settings::Left) + " " + key(Settings::Back) +
                           " " + key(Settings::Right) + " MOVE    " + key(Settings::Jump) +
                           " JUMP / GLIDE    " + key(Settings::Grab) + " GRIP    " + key(Settings::Dash) +
                           " BURST    " + key(Settings::Dive) + " DIVE    " + key(Settings::Contracts) +
                           " CONTRACTS    ESC PAUSE";
        center(cx, 780, keys, min(17.f, (width - 40) / (.61f * keys.size())), white);
    } else if (atm.open) {
        atm.draw(*this, g, r);
    } else if (g.shop) {
        const auto &c = g.run;
        float w = min(543.f, width * .475f), a = width - w - 34, x = a + 24, right = a + w - 24;
        bool shop = mode == Mode::Shop, end = mode == Mode::Finish;
        rect(a + 8, 45, w, 727, black);
        box(a, 37, w, 727, white);
        rect(a, 37, w, 43, black);
        text(x, 65, "STAGE " + two(c.stage) + "   /   " + stageName(c.stage), 16, white);
        text(right - 9.65f * c.balance().size(), 65, c.balance(), 16, legible);
        text(x, 146,
             shop  ? "LEV'S SALVAGE"
             : end ? "OVER THE LINE"
                   : "SUPPLY HOLD",
             min(68.f, w * .135f), black, true, -.04f);
        rect(x, 165, w - 48, 2, black);
        text(x, 197,
             std::string(g.grade()) + "   " + timeText(g.elapsed) + "   CONTRACTS +" + c.money(c.earned),
             min(17.f, w * .034f), black);
        text(x, 228,
             "BEACON  " + two(c.book.parts) + "/24    +" + two(c.deposited) + "     HP  " + two(c.hearts) +
                 "/" + two(c.capacity),
             min(17.f, w * .036f), black);
        for (int j = 0; j < 24; j++)
            rect(x + j * (w - 48) / 24, 243, (w - 48) / 24 - 2, 9, j < c.book.parts ? accent : black);
        auto option = [&](Action action, int k, float y, std::string title, std::string sub,
                          std::string price, bool enabled = true) {
            bool over = enabled && button(action, {x, y, w - 48, 92});
            box(x, y, w - 48, 92, over ? accent : enabled ? white : disabled);
            rect(x, y, 38, 92, black);
            center(x + 19, y + 54, std::to_string(k), 21, white);
            auto fore = over ? reversed : black;
            float pad = shop ? 122.f : 51.f;
            float priceSize = min(16.f, w * .032f);
            float priceX = right - 13 - .61f * price.size() * priceSize;
            float titleSize = min({37.f, w * .07f, (priceX - x - pad - 9) / (.49f * title.size())});
            text(x + pad, y + 41, title, titleSize, fore, true);
            text(priceX, y + 37, price, priceSize, fore);
            if (!sub.empty())
                text(x + pad, y + 72, sub, min(16.f, (w - 59 - pad) / (.61f * sub.size())), fore);
        };
        const float actions = (w - 48) * .56f;
        if (!end) {
            float bx = x + actions + 8, bw = w - 56 - actions;
            bool open = button(OpenBank, {bx, 584, bw, 44});
            box(bx, 584, bw, 44, open ? accent : black);
            center(bx + bw * .5f, 612, "[A] BKO ATM", min(17.f, bw * .107f), open ? reversed : white);
        }
        if (shop) {
            for (int j = 0; j < 3; j++) {
                int id = c.offers[j];
                if (id < 0)
                    option(None, j + 1, 275 + j * 101, "Sold", "", "", false);
                else
                    option(Action(BuyA + j), j + 1, 275 + j * 101, stock[id].title,
                           id == JumpJets ? "Tap " + key(Settings::Jump) + " for a second jump"
                                          : std::string(stock[id].desc),
                           c.money(c.cost(id)), c.canPay(c.cost(id)));
            }
            bool available = c.reshuffles < c.rerollLimit() && c.canPay(c.rerollCost());
            bool hover = available && button(Shuffle, {x, 584, actions, 44});
            box(x, 584, actions, 44, hover ? accent : white);
            center(x + actions * .5f, 612,
                   !available && c.reshuffles >= c.rerollLimit()
                       ? "NO REROLLS"
                       : "[R]  REROLL  " + (c.rerollCost() ? c.money(c.rerollCost()) : "FREE"),
                   min(16.f, actions * .064f), hover ? reversed : black);
        } else if (!end) {
            text(x, 306,
                 c.stage == 2 ? "A crate rattles. There's a note inside."
                              : "Someone scratched out your call sign.",
                 min(17.f, w * .032f), black);
            text(x, 340,
                 c.stage == 2 ? "'They're sending drones. Load up.'"
                              : "'The next flight crosses the border.'",
                 min(17.f, w * .032f), black);
            option(Heal, 1, 377, c.hearts < c.capacity ? "Field dressing" : "Ablative plate",
                   c.hearts < c.capacity ? "Restore one heart and depart" : "Block damage from the next hit",
                   c.hearts < c.capacity ? "+1 HP" : "+1 AP");
            option(Salvage, 2, 481, "Strip the crate", "Take two RPG scrap and depart", "+2 SC");
            text(x, 612, "RPG SCRAP  " + two(c.scrap), 16, black);
        } else {
            text(x, 325, "Your radio crackles.", 20, black);
            text(x, 365, "'You're out of Ukraine, Sova.'", min(20.f, w * .039f), black);
            text(x, 408,
                 c.book.parts >= 24 ? "The beacon lights up behind you."
                                    : "Your old call sign fades into static.",
                 min(19.f, w * .034f), black);
            rect(x, 450, w - 48, 2, black);
            text(x, 504, "FLIGHT TIME    " + timeText(c.clock), 20, black);
            text(x, 545, "INTERCEPTS     " + two(c.kills) + "     RIDES   " + two(c.rides), 17, black);
            text(x, 596, "CROSSINGS      " + two(c.book.convoys), 17, black);
        }
        primary(x, 656, w - 48, end ? New : Depart,
                end    ? "NEW RUN"
                : shop ? "FLY ON   [ENTER]"
                       : "STRIP CRATE   [ENTER]");
        if (shop) {
            float len = min(508.f, a - 66);
            rect(36, 703, len, 54, black);
            text(52, 738,
                 c.stage == 1   ? "'I sell parachutes. You seem optimistic.'"
                 : c.stage == 3 ? "'The drones don't pay. You do.'"
                                : "'Last stop, Sova. Make it count.'",
                 min(17.f, len * .037f), white);
        }
    } else if (mode == Mode::Running) {
        const auto &c = g.run;
        int length = int(g.fleet.size()) - 1;
        float rush = max(sat(g.dashFX / .35f), g.ride >= 0 ? .75f : sat((g.speed - 17) / 12) * .5f);
        if (rush > 0 || g.perfectFX > 0 || g.damage > .7f) {
            for (int j = 0; j < 60; j++) {
                float a = j * 2.399963f, u = fmodf(j * .351f + g.time * (2 + j % 3), 1.f);
                vec2 dir(cosf(a), sinf(a)), side(dir.y, -dir.x);
                float r0 = min(cx / max(.001f, abs(dir.x)), 405 / max(.001f, abs(dir.y)));
                float strength = max(rush, max(g.perfectFX * 1.6f, sat((g.damage - .7f) * 2.5f)));
                vec2 b = vec2(cx, 405) + dir * r0 * (.76f + u * .36f);
                vec2 v = dir * (strength * (28 + float(j % 6) * 12));
                vec2 n = side * strength * (1.f + (j % 4));
                quad(b, b + v + n, b + 1.6f * v, b + v - n,
                     g.damage > .7f ? shadow
                     : j % 3        ? white
                                    : accent,
                     .77f);
            }
        }
        rect(30, 26, 287, 51, black);
        rect(30, 26, 6, 51, accent);
        text(50, 60, timeText(g.elapsed), 23, white);
        const float target = g.goal() * (g.elapsed <= g.goal()           ? 1.f
                                         : g.elapsed <= 1.21f * g.goal() ? 1.21f
                                                                         : 1.50f);
        text(180, 57, g.elapsed <= target ? std::string(g.grade()) + " " + timeText(target) : "NO MEDAL", 14,
             accent);
        rect(width - 342, 26, 312, 51, black);
        text(width - 327, 58, "STAGE " + two(c.stage) + " / 06", 17, white);
        text(width - 45 - 9.2f * c.balance().size(), 58, c.balance(), 15, legible);
        if (width > 1030) {
            float a = cx - 156;
            box(a, 49, 312, 8, white);
            for (int j = 0; j <= length; j++)
                box(a + j * 312.f / length - 6, 43, 12, 20, j <= g.last ? accent : white);
        }
        rect(30, 733, 144, 46, black);
        center(102, 763, std::to_string(int(g.speed * 3.6f + .5f)) + " KM/H", 20, white);
        box(182, 733, 163, 46, g.extra || g.charged ? accent : white);
        center(263, 763,
               g.extra && g.charged   ? "BURST  x2"
               : g.charged || g.extra ? key(Settings::Dash) + " BURST"
                                      : "RECHARGE",
               16, g.charged || g.extra ? reversed : black);
        for (int j = 0; j < 3; j++)
            box(182 + j * 55, 718, 53, 11, g.flow > j * .34f ? accent : white);
        if (g.weapon) {
            if (g.floor >= 0 && g.fleet[g.floor].weak()) {
                rect(30, 83, 133, 30, black);
                center(96, 104, "LIGHT FRAME", 15, white);
            }
            rect(width - 282, 733, 252, 46, black);
            text(width - 267, 762, gunName(g.weapon), 19, white);
            text(width - 143, 762,
                 g.pulseCD > 0 ? "EMP  " + two(int(ceilf(g.pulseCD))) : key(Settings::Pulse) + " EMP", 16,
                 g.pulseCD > 0 ? white : legible);
        }
        if (!g.dead) {
            rect(cx - 4, 401, 8, 8, black);
            rect(cx - 2, 403, 4, 4, white);
            if (g.weapon)
                for (float s : {-1.f, 1.f})
                    for (float t : {-1.f, 1.f}) {
                        vec2 d(s, t);
                        float a = 9 + g.shotFX * 43 + (g.weapon == 2 ? 7 : 0);
                        line(vec2(cx, 405) + d * a, vec2(cx, 405) + d * (a + 5), 5, black);
                        line(vec2(cx, 405) + d * a, vec2(cx, 405) + d * (a + 5), 3,
                             g.hitFX > 0 ? accent : white);
                    }
            auto badge = [&](float x, float y, const std::string &str, unsigned col) {
                float half = 11 + str.size() * 5.28f;
                box(x - half, y, half * 2, 35, col);
                center(x, y + 24, str, 17, reversed);
            };
            auto projection = [&](vec3 at) {
                auto q = r.vp * glm::vec4(at, 1);
                if (q.w <= 0)
                    return vec2(-999, -999);
                return vec2(cx + cx * q.x / q.w, 405 - 405 * q.y / q.w);
            };
            bool grab = false, lock = false;
            for (int j = 0; j < int(g.foes.size()); j++) {
                const auto &e = g.foes[j];
                if (!e.hp || j == g.ride)
                    continue;
                vec2 q = projection(e.pos);
                if (g.inReach(e))
                    grab = true;
                if (e.locked && e.deck >= 0 && (g.floor == e.deck || g.mantle == e.deck) &&
                    g.canWreck(e, e.deck))
                    lock = true;
                if (q.x < 0 || q.x > width || q.y < 0 || q.y > 810)
                    continue;
                float z = glm::distance(e.pos, r.eye);
                float h = clamp(620 / max(.01f, z), 23.f, 96.f);
                if (e.kind == Kite)
                    h *= 1.32f;
                for (float s : {-1.f, 1.f})
                    for (float t : {-1.f, 1.f}) {
                        vec2 b = q + vec2(h * s, h * .72f * t);
                        for (vec2 v : {vec2(-10 * s, 0), vec2(0, -10 * t)}) {
                            line(b, b + v, 6, black);
                            line(b, b + v, 3, e.locked ? accent : white);
                        }
                    }
                float y = max(110.f, q.y - .72f * h - 32);
                rect(q.x - 45, y, 90, 25, black);
                center(q.x, y + 17, e.locked ? "LOCKED" : e.name(), 14, e.locked ? accent : white);
                rect(q.x - 45, y + 25, 90 * sat(e.remaining() / e.duration), 4, accent);
            }
            std::string call;
            if (g.clinging || g.mantle >= 0)
                call = "";
            else if (g.ride >= 0)
                call = "RIDING   /   " + key(Settings::Jump) + " TO LAUNCH";
            else if (grab)
                call = key(Settings::Board) + "   BOARD";
            else if (lock)
                call = "DECK LOCK   /   JUMP";
            else if (g.rescueFX > 0)
                call = "RESCUE LINE";
            else if (g.last >= length - 1) {
                call = g.floor == length ? "RUN INSIDE" : "BOARD THE CARGO PLANE";
                auto q = projection(g.fleet.back().pose.world({0, 1.3f, 4.2f}));
                if (q.x >= 0 && q.x <= width && q.y > 0 && q.y < 810) {
                    q.y -= 18 + 6 * sinf(7 * g.time);
                    for (float k : {1.f, -1.f}) {
                        line(q + vec2(17 * k, -12), q, 10, black);
                        line(q + vec2(17 * k, -12), q, 5, white);
                    }
                }
            } else if (g.mantle >= 0)
                call = "";
            else if (g.padFX > 0)
                call = g.floor < 0 ? "LIFT" : "BURST STORED";
            else if (g.dashLeft > 0)
                call = "BURST";
            else if (g.perfectFX > 0)
                call = "CLEAN   x" + std::to_string(g.chain);
            else if (g.diving)
                call = "DIVE";
            else if (g.gliding)
                call = "GLIDE";
            else if (g.floor >= 0 && (g.fleet[g.floor].style == 4 || g.fleet[g.floor].style == 6))
                call = "SPRING DECK   /   " + key(Settings::Jump);
            if (!call.empty() && g.started)
                badge(cx, 657, call, accent);
            if (!g.started) {
                const std::string message[] = {
                    "You deserted Ukraine's special forces. Ride the supply flights out.",
                    "The empty transports fly west. The last one crosses the border.",
                    "Someone noticed. Strip their drones to reload your launcher.",
                    "Jump onto a passing wing or missile to take a ride.",
                    "Missile lock. Get off the deck before it breaks.",
                    "The border is below. Get inside the last transport."};
                float w = min(748.f, width - 68);
                float top = r.following ? 648.f : 591.f;
                rect(cx - w / 2, top, w, 98, black);
                center(cx, top + 28, std::string("SOVA   /   ") + stageName(c.stage), 16, accent);
                center(cx, top + 57, message[c.stage - 1], min(16.f, w / 44), white);
                center(cx, top + 84,
                       !g.weapon ? "JUMP AT THE ARROWS   /   REACH THE OPEN CARGO BAY" : weapons, 15, white);
            }
        }
    } else {
        rect(0, 0, width, 810, black, .55f);
        bool lost = mode == Mode::Lost;
        float a = cx - 258;
        rect(a + 7, 138, 516, 556, black);
        box(a, 131, 516, 556, white);
        if (!lost && width > 1010) {
            float left = a - 233;
            rect(left, 131, 222, 556, black);
            text(left + 15, 174, "LOADOUT", 34, white, true);
            text(left + 15, 211, g.weapon ? gunName(g.weapon) : "UNARMED", 18, legible);
            int y = 256;
            for (int i = 0; i < Count; i++)
                if (g.run.has(i)) {
                    text(left + 15, y, stock[i].title, 16, white);
                    y += 32;
                }
            text(left + 15, 547, g.run.balance(), 17, legible);
            text(left + 15, 583, "RESCUE LINES    " + two(g.run.saves), 16, white);
            text(left + 15, 622, "ARMOUR          " + two(g.run.shields), 16, white);
            text(left + 15, 659, "RPG SCRAP       " + two(g.run.scrap), 16, legible);
        }
        text(a + 29, 176,
             std::string(labels[g.difficulty]) + "  /  " + serial(g.run.root) + "  /  STAGE " +
                 two(g.run.stage),
             17, black);
        rect(a + 29, 193, 458, 2, black);
        if (!lost)
            themeSelector(a + 261, 226);
        text(a + 27, 272, lost ? "RUN LOST" : "PAUSED", 80, black, true);
        text(a + 29, 310,
             "BEACON " + two(g.run.book.parts) + "/24    KILLS " + two(g.run.kills) + "    RIDES " +
                 two(g.run.rides),
             17, black);
        std::string info = lost       ? (g.run.hearts ? "Fell from the convoy." : "Suit breached.")
                           : g.weapon ? weapons
                                      : key(Settings::Jump) + " GLIDE   " + key(Settings::Dive) + " DIVE   " +
                                            key(Settings::Dash) + " BURST";
        text(a + 29, 348, info, min(16.f, 730.f / info.size()), black);
        text(a + 29, 384,
             lost    ? "Beacon parts carry over. Gear is lost."
             : quiet ? "B  MUSIC OFF   M  AUDIO   T  THEME   F11  SCREEN"
                     : "B  MUSIC ON    M  AUDIO   T  THEME   F11  SCREEN",
             16, black);
        primary(a + 29, 420, 458, lost ? Retry : Play, lost ? "RETRY RUN" : "RESUME");
        for (int j : {0, 1}) {
            float y = 528 + j * 61;
            float span = j && !lost ? 224.f : 458.f;
            bool over = button(j ? Home : lost ? New : Retry, {a + 29, y, span, 48});
            box(a + 29, y, span, 48, over ? accent : white);
            center(a + 29 + span / 2, y + 31,
                   j      ? "MAIN MENU"
                   : lost ? "NEW SEED   [N]"
                          : "RESTART RUN",
                   17, over ? reversed : black);
            if (j && !lost) {
                bool edit = button(OpenSettings, {a + 263, y, 224, 48});
                box(a + 263, y, 224, 48, edit ? accent : white);
                center(a + 375, y + 31, "SETTINGS", 17, edit ? reversed : black);
            }
        }
    }
    if (mode == Mode::Running && !g.dead) {
        if (r.rewindPhase >= 0)
            rewindHUD(g, r);
        else
            flightHUD(g, r);
    }
    if (!command.empty()) {
        hot = None;
        rect(cx - 149, 719, 298, 49, black);
        rect(cx - 149, 719, 6, 49, accent);
        text(cx - 126, 750, command + "_", 21, white);
    }
    if (settings.open)
        settings.draw(*this, r);
    if (wires.open)
        wires.draw(*this, r);
    glUseProgram(prog);
    glUniform1f(glGetUniformLocation(prog, "width"), width);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, rows.size() * sizeof(Pt), rows.data(), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, rows.size());
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    if (mode == Mode::Shop && !settings.open && !atm.open) {
        float x = width - min(543.f, width * .475f) - 10;
        for (int j = 0; j < 3; j++)
            if (g.run.offers[j] >= 0)
                drawItemIcon(r, g.run.offers[j], x + 78, 321 + j * 101, 69);
    }
}
