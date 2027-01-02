#include "ui.hpp"
#include "lan.hpp"
#include "items.hpp"
#include "suit.hpp"
#include "storylines.hpp"
#include "airbattle.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdexcept>
INCLUDE_ASSET(barlow, "display.ttf");
INCLUDE_ASSET(plex, "mono.ttf");
namespace {
// The logo has its own sparse strikes. Reserve the rest of the texture
// for the display face and one-to-one hinted HUD sizes, including UHD.
constexpr float texW = 2560, texH = 4096;
constexpr int minStrike = 7, maxStrike = 68, layoutStrike = 42;
constexpr int displaySize = 208;
constexpr int titlePixels[] = {displaySize, 512, 288, 168};
static_assert(std::size(titlePixels) <= minStrike);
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
    glyphs.resize(maxStrike + 1);
    int x = 4, y = 4, h = 0;
    for (bool title : {true, false}) {
        const int gap = title ? 6 : 2;
        FT_Face face;
        if (FT_New_Memory_Face(lib, title ? barlow : plex, title ? barlow_end - barlow : plex_end - plex, 0,
                               &face))
            throw std::runtime_error("Font load failed");
        // Index zero holds display glyphs, all other indices are pixel heights.
        for (int strike = title ? 0 : minStrike; strike < (title ? int(std::size(titlePixels)) : maxStrike + 1); ++strike) {
            if (FT_Set_Pixel_Sizes(face, 0, title ? titlePixels[strike] : strike))
                throw std::runtime_error("Font size unavailable");
            for (int i = 32; i < (title ? 127 : 128); ++i) {
                if (title && strike && std::string_view("SLIPTREAM").find(char(i)) == std::string_view::npos)
                    continue;
                const auto code = i == 127 ? 0x142 : i;
                if (!FT_Get_Char_Index(face, code) || FT_Load_Char(face, code, FT_LOAD_RENDER))
                    throw std::runtime_error("Missing glyph");
                auto p = face->glyph;
                auto &m = p->bitmap;
                if (x + m.width + gap > texW) {
                    y += h + gap;
                    x = 4;
                    h = 0;
                }
                if (y + m.rows >= texH)
                    throw std::runtime_error("Font atlas full");
                glyphs[strike][i] = {float(p->bitmap_left),
                                     float(p->bitmap_top),
                                     float(m.width),
                                     float(m.rows),
                                     x / texW,
                                     y / texH,
                                     p->advance.x / 64.f};
                for (unsigned j = 0; j < m.rows; j++)
                    std::copy_n(m.buffer + m.pitch * j, m.width, map.data() + int(texW) * (y + j) + x);
                x += m.width + gap;
                h = max(h, int(m.rows));
            }
        }
        FT_Done_Face(face);
    }
    FT_Done_FreeType(lib);
    font = greyTex(texW, texH, map.data(), true);
    // Display text also appears at button scale. Average those outlines
    // while keeping the pixel-aligned body strikes on the base level.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 2);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
#ifndef SLIP_GLES
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, -.5f);
#endif
    glGenerateMipmap(GL_TEXTURE_2D);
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
    if (x == 0 && y == 0 && a == width && b == 810) {
        y -= extra;
        b += 2 * extra;
    }
    quad({x, y}, {x + a, y}, {x + a, y + b}, {x, y + b}, c, alpha);
}
void HUD::line(vec2 a, vec2 b, float w, unsigned c) {
    vec2 n = glm::normalize(vec2(b.y - a.y, a.x - b.x)) * w * .5f;
    quad(a - n, b - n, b + n, a + n, c);
}
// A key uses one extra mono column on each side for its shoulders.
// Preserve the same advance for fitting, centring and background strips.
std::string HUD::key(Settings::Bind id) const {
    return controller.active ? cap(settings.controller.label(id)) : pad.enabled ? pad.label(id) : cap(settings.label(id));
}
void HUD::keyFace(float x,float baseline,const std::string &name,float span,float size) {
    // Chamfered ink outline, shallow grey skirt, white working surface.
    // Quantise the outline separately from the label to retain it at 540p.
    const float unit = 1.f / pixelScale;
    const auto snap = [&](float p){ return roundf(p * pixelScale) * unit; };
    const float stroke = max(unit,snap(size*.064f));
    const float edge = max(unit,snap(size*.117f));
    const float left = snap(x+size*.055f), right = snap(x+span-size*.055f);
    const float top = snap(baseline-1.04f*size), bottom = snap(baseline+.41f*size);
    const float bevel = min(size*.16f,(bottom-top)*.15f);
    auto face = [&](float inset, float drop, unsigned colour) {
        float l=left+inset, r=right-inset, a=top+inset, b=bottom-inset-drop;
        float c=std::max(.01f,bevel-.37f*inset);
        quad({l+c,a},{r-c,a},{r,a+c},{l,a+c},colour);
        rect(l,a+c,r-l,b-a-2*c,colour);
        quad({l,b-c},{r,b-c},{r-c,b},{l+c,b},colour);
    };
    face(0,0,0x15120f);
    face(stroke,0,0xb1aaa2);
    face(stroke,edge,0xffffff);
    // Fit the actual glyph outlines. Punctuation, long mouse names and
    // wide bindings still share the baseline of neighbouring prompts.
    const size_t first=rows.size();
    text(0,0,name,48,0x140f0c,true);
    if(first==rows.size())return;
    vec2 lo(9999),hi(-9999);
    for(size_t j=first;j<rows.size();j++){
        lo=glm::min(lo,rows[j].xy);
        hi=glm::max(hi,rows[j].xy);
    }
    const float height=min(size*.76f,bottom-top-edge-stroke*2-unit);
    const float scale=min(height/max(1.f,hi.y-lo.y),(right-left-2*stroke-.35f*size)/max(1.f,hi.x-lo.x));
    const vec2 centre{(left+right)*.5f,(top+bottom-edge)*.5f};
    const vec2 origin=centre-(lo+hi)*(.5f*scale);
    for(size_t j=first;j<rows.size();j++)
        rows[j].xy=origin+rows[j].xy*scale;
}
void HUD::text(float x, float y, const std::string &str, float size, unsigned color, bool title,
               float angle) {
    // Advance on the original virtual grid. Snap each glyph's baseline
    // separately so rounding cannot accumulate across a long label.
    const int pixels = int(roundf(size * pixelScale));
    const bool wordmark = title && (str == "SLIP" || str == "STREAM");
    const int strike = wordmark ? (pixels > 310 ? 1 : pixels > 172 ? 2 : 3)
                                : title ? 0 : std::clamp(pixels, minStrike, maxStrike);
    const bool native = !title && strike == pixels && angle == 0;
    const float s = native ? 1.f / pixelScale : size / (title ? titlePixels[strike] : strike);
    const float baseline = native ? roundf(y * pixelScale) / pixelScale : y;
    const float step = size * glyphs[layoutStrike]['0'].adv / layoutStrike;
    float dx = 0;
    for (size_t i = 0; i < str.size(); ++i) {
        unsigned char ch = str[i];
        // Remappable keys are delimited independently of their glyphs so
        // '[' and ']' are valid bindings too. Fixed hints use [ENTER], etc.
        if (!title && (ch == '\x1e' || (ch == '[' && !pad.enabled))) {
            const size_t end = str.find(ch == '[' ? ']' : '\x1f', i + 1);
            if (end != std::string::npos && end > i + 1 && end - i <= 14 &&
                (ch != '[' || str.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", i + 1) == end)) {
                const float span = step * (end + 1 - i);
                keyFace(x + dx, baseline, str.substr(i + 1, end - i - 1), span, size);
                dx += span;
                i = end;
                continue;
            }
        }
        if (!title && ch == 0xc5 && i + 1 < str.size() && static_cast<unsigned char>(str[i + 1]) == 0x82) {
            ch = 127; // Last atlas slot is the Polish currency sign's l with stroke.
            ++i;
        } else if (ch < 32 || ch > 126)
            continue;
        const auto &g = glyphs[strike][ch];
        const float origin = native ? roundf((x + dx) * pixelScale) / pixelScale - x : dx;
        for (int q : {0, 1, 3, 0, 3, 2}) {
            float a = (q & 1) * g.w, b = (q >> 1) * g.h;
            float u = origin + (a + g.left) * s, v = (b - g.up) * s;
            rows.push_back({{x + u - v * angle, baseline + v + u * angle},
                            {g.u + a / texW, g.v + b / texH},
                            rgba(color)});
        }
        dx += title ? (g.adv - titlePixels[strike] * .023f) * s : step;
    }
}
void HUD::center(float x, float y, const std::string &s, float sz, unsigned c) {
    const auto columns =
        std::count_if(s.begin(), s.end(), [](unsigned char ch) { return (ch & 0xc0) != 0x80; });
    text(x - glyphs[layoutStrike]['0'].adv * sz * columns / (2 * layoutStrike), y, s, sz, c);
}
bool HUD::button(Action id, Hit b) {
    if (controller.attached && id!=None) {
        auto at=controller.offset+controller.zoom*vec2(b.x+b.w*.5f,b.y+b.h*.5f);
        controller.targets.push_back({id,{at.x/width,(at.y+extra)/(810+2*extra)}});
    }
    if (b.has(mouseX, mouseY)) {
        hot = id;
        return true;
    }
    return false;
}
#include "room_ui.inc"
#include "planner_ui.inc"
#include "wardrobe_ui.inc"
#include "school_ui.inc"
#include "briefing_ui.inc"
#include "slots_ui.inc"
#include "trial_ui.inc"
#include "reel_ui.inc"

Canvas HUD::layout(int w, int h, Mode mode) const {
    float minimum = 1080;
    if (w < h && (room.overlay() || (room.active() && mode == Mode::Paused)))
        minimum = 720;
    if (!console.open && !room.overlay() && !(room.active() && mode == Mode::Paused)) {
        if (school.open || offer.active())
            minimum = w<h ? 720.f : 1080.f;
        else if (wardrobe.open || planner.open || reel.open || trial.open || (trial.active && mode==Mode::Paused))
            minimum = 672;
        else if (settings.open)
            minimum = settings.view == Settings::Controls ? 820 : 620;
        else if (wires.open)
            minimum = 720;
        else if (!atm.open && (mode == Mode::Paused || mode == Mode::Lost))
            minimum = 590;
        else if (mode == Mode::Menu && w < h)
            minimum = 720;
    }
    return {w, h, minimum};
}

void HUD::draw(Game &g, Renderer &r, Mode mode, float mx, float my, bool mute, float best) {
    speech = {};
    const bool channel = mode == Mode::Running && !cleanFlight && !reel.open && !trial.active && !trial.open &&
                         !school.open && !stunt.active() && !console.open && !wires.open && !settings.open && command.empty() &&
                         !room.overlay() && !room.peerDown && !room.reconnecting && !g.dead && !g.won &&
                         !g.rules.peaceful && (g.started || g.echo.active) && !g.team.drill && resetProgress <= 0 &&
                         r.rewindPhase < 0 && r.opening < 0 && r.ending < 0;
    if (!channel) flightRadio.silence();
    const auto &[themeName, black, shadow, accent, white, disabled] = r.theme();
    rows.clear();
    hot = None;
    auto canvas = layout(r.w, r.h, mode);
    width = canvas.width;
    extra = pad.extra = canvas.extra;
    pixelScale = r.w / width;
    controller.targets.clear();
    controller.zoom=1;
    controller.offset={};
    if (controller.active && controller.pointer) {
        mx=controller.pos.x;
        my=controller.pos.y;
    }
    mouseX = mx * width;
    mouseY = canvas.at(mx, my).y;
    const bool slotAccess = !console.practice && !slots.disabled;
    if (offer.active()) {
        briefingView(r);
        flushDraw();
        return;
    }
    if (slots.open && slotAccess) {
        slotMenu(r);
        flushDraw();
        return;
    }
    if (school.open) {
        schoolView(g,r,mode);
        flushDraw();
        return;
    }
    if (wardrobe.open) {
        suitMenu(r);
        return;
    }
    if (reel.open) {
        if (!reel.clean) {
            drawReel(r.theme());
            flushDraw();
        }
        return;
    }
    if (trial.open || (trial.active && mode==Mode::Paused)) {
        trialMenu(g,r.theme());
        flushDraw();
        return;
    }
    float cx = width / 2, edge = width * .046f;
    const auto legible = legibleAccent(r.theme()), reversed = accentText(r.theme());
    const bool touch = pad.enabled;
#ifdef SLIPSTREAM_PLAYTEST
    const bool directSchool=playtest::relay().empty() && !console.practice;
    const char *roomLabel = directSchool ? "FLIGHT SCHOOL" : playtest::relay().empty() ? "PRACTICE" : "LAN PLAY";
#else
    constexpr bool directSchool=false;
    constexpr const char *roomLabel = "MULTIPLAYER";
#endif
    // Leave the pause controls and modal interactions available while filming.
    if (cleanFlight && !stunt.active() && mode == Mode::Running && r.opening < 0 && r.ending < 0 &&
        !room.active() && !settings.open && !wires.open && !console.open && command.empty() && resetProgress <= 0)
        return;
    const auto handHint = g.canClimb() ? triggerKey(g) + " FIRE  " + gripKey(g) + " GRIP"
                                       : key(Settings::Fire) + " / " + key(Settings::Grab) + " FIRE";
    auto weapons = touch ? std::string("DRAG FIRE TO AIM   /   EMP STUNS DRONES   /   USE TO RIDE")
                         : handHint + "  " + key(Settings::Pulse) + " EMP  " +
                               key(Settings::Board) + " RIDE";
    constexpr float cargoY = 300.f, cargoStep = 110.f;
    float cargoX = 0;
    // The handheld till and the receipt share one column. Keep their ink,
    // 3-D icons and hit regions in the same logical coordinates.
    const bool stacked = r.w < r.h * .82f;
    const float counterZoom = stacked ? min(1.86f, (810 + 2 * extra) / 1200) : 1.f;
    vec2 tillOffset{0};
    std::array<int, 3> cargoIcons{-1, -1, -1};
    auto box = [&](float x, float y, float a, float b, unsigned col) {
        rect(x, y, a, b, black);
        rect(x + 2, y + 2, a - 4, b - 4, col);
    };
    auto primary = [&](float x, float y, float w, Action action, std::string label) {
        bool over = button(action, {x, y, w, 73});
        rect(x + 5, y + 5, w, 73, black);
        box(x, y, w, 73, over ? white : accent);
        float advance = 0;
        for (unsigned char ch : label)
            if (ch < 127)
                advance += glyphs[0][ch].adv;
        const bool enter = action == Depart && !touch;
        if (enter)
            center(x + w - 116, y + 43, controller.active ? "[START]" : "[ENTER]", 18, black);
        float size = min(47.f, (w - (enter ? 187.f : 100.f)) * displaySize / max(1.f, advance));
        text(x + 21, y + 37 + .30f * size, label, size, over ? black : reversed, true);
        // Shared miter at the apex. No pair of overlapping square caps.
        vec2 tip(x+w-18,y+37);
        unsigned paint=over?black:reversed;
        rect(tip.x-48,tip.y-4,33,8,paint);
        for(float sign : {-1.f,1.f})
            quad(tip,tip+vec2(-21,17*sign),tip+vec2(-26,11*sign),tip+vec2(-12,0),paint);
    };
    auto slotButton = [&](float x, float y, float w, float h) {
        const bool over = button(SlotOpen, {x,y,w,h});
        box(x,y,w,h,over ? accent : white);
        const auto label = std::string(touch || controller.active ? "SLOT " : "[L] SLOT ") +
                           std::to_string(slots.current+1);
        center(x+w*.5f, y+h*.5f+5.5f, label, 16, over ? reversed : black);
    };
    const bool introAvailable=!fromRookfall && !settings.rules.peaceful && !console.practice && offerIntro;
    auto introButton = [&](float x, float y, float w, float h) {
        if (!introAvailable)
            return;
        const bool over = button(Intro, {x, y, w, h});
        const auto ink = over ? reversed : white;
        box(x, y, w, h, over ? accent : black);
        rect(x + 4, y + 4, 5, h - 8, over ? reversed : legible);
        std::string label = (touch || controller.active) ? "PLAY INTRO" : "[G] PLAY INTRO";
        if (w >= 340)
            label += "   /   MISSILE RIDE";
        center(x + w * .5f, y + .5f * h + 6, label, w < 340 ? 18.f : min(21.f, w / 22), ink);
    };
    auto mark = [&](float x, float y, float sc) {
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
    // Measure the whole line once. Hidden characters reserve their eventual
    // columns, so the speaker and the printed words never move.
    auto subtitle = [&](const char *line, float elapsed, float duration, float sz, float y = 776.f) {
        std::string s(line);
        auto divider = s.find("   /   ");
        size_t start = divider == std::string::npos ? 0 : divider + 7;
        auto weight = [](char c) {
            return c == '.' || c == '?' || c == '!' ? 3.5f : c == ',' ? 2.3f : c == ' ' ? .5f : 1.f;
        };
        float units = 0;
        for (size_t i = start; i < s.size(); ++i)
            units += weight(s[i]);
        size_t visible = 0;
        float remaining = elapsed * std::max(19.f, units / (duration * .72f));
        for (size_t i = start; i < s.size(); ++i) {
            if (remaining <= 0)
                s[i] = ' ';
            else {
                remaining -= weight(s[i]);
                ++visible;
            }
        }
        if (s.starts_with("SOVA ") || s.starts_with("AURELIA "))
            speech = {line + start, visible, elapsed, line[0] == 'S'};
        center(cx, y, s, sz, white);
    };
    const bool online = room.active();
    // A previous delivery opts the player out, including on a restarted campaign.
    // The existing Contracts action exposes the complete instruments at any time.
    const bool onboarding = !trial.active && g.run.stage == 1 && !g.run.book.bestStage && !g.convoy.active &&
                            !online && !g.linked && !console.practice && !g.rules.peaceful &&
                            !contracts && !stunt.active();
    const bool firstGap = onboarding && !g.last;
    const bool modal = room.overlay() || (online && mode == Mode::Paused);
    if (planner.open && mode == Mode::Menu) {
        planMenu(r);
    } else if (width < 1080 && (settings.open || console.open || wires.open) && !modal) {
        rect(0, 0, width, 810, black, .35f);
    } else if (modal) {
        roomUI(r, mode);
    } else if (stunt.active() && mode == Mode::Paused) {
        const bool won = stunt.phase == Stunt::Landed;
        const float left = cx - 249;
        rect(left, 242, 498, 326, black);
        rect(left, 242, 498, 7, accent);
        text(left + 25, 289, "MISSILE RIDE    /    INTRO", 19, legible);
        text(left + 25, 353, won ? "LANDED" : "PAUSED", 65, white, true);
        primary(left + 25, 381, 448, won ? IntroDone : Play,
                !won ? "RESUME" : hasSave ? "MAIN MENU" : "START RUN");
        const bool repeatOnly = won && hasSave;
        const float span = repeatOnly ? 448 : 218;
        for (int j = 0; j < (repeatOnly ? 1 : 2); ++j) {
            float x = left + 25 + j * 230;
            bool over = button(j ? IntroExit : Intro, {x, 477, span, 59});
            box(x, 477, span, 59, over ? accent : white);
            center(x + span * .5f, 513, j ? (touch ? "EXIT" : controller.active ? "[B] EXIT" : "[ESC] EXIT") : (touch || controller.active ? "AGAIN" : "[G] AGAIN"),
                   20, over ? reversed : black);
        }
    } else if (stunt.active() && mode == Mode::Running) {
        const auto cue = stunt.phase;
        const bool board = cue == Stunt::Catch, flight = cue == Stunt::Coast;
        const bool jump = cue == Stunt::Approach || cue == Stunt::Launch;
        const bool waiting = (board || jump) && !stunt.queued;
        const auto guide = board ? Settings::Board : Settings::Jump;
        const float top = 32 - extra;
        rect(edge, top, 216, 43, black);
        text(edge + 16, top + 29, "MISSILE RIDE", 22, white);
        const float exitWidth = touch ? 150 : 190;
        box(width - edge - exitWidth, top, exitWidth, 56, white);
        center(width - edge - exitWidth * .5f, top + 35, touch ? "SKIP" : controller.active ? "[START] SKIP" : "[ESC] SKIP", 21, black);
        std::string action = cue == Stunt::Miss   ? "MISSED   /   TRY AGAIN"
                             : flight               ? "LAND ON THE WING"
                             : cue == Stunt::Riding ? "YOU'RE ON"
                             : stunt.queued         ? (board ? "BOARDING" : "GET READY")
                             : touch                ? (board ? "TAP USE TO BOARD" :
                                                       cue == Stunt::Approach ? "TAP JUMP" : "JUMP TO THE WING")
                             : key(guide) + (board ? "   RIDE THE MISSILE" :
                                             cue == Stunt::Approach ? "   JUMP" : "   JUMP TO THE WING");
        const float size = min(32.f, (width - 100) / (.63f * action.size()));
        const float span = min(width - 100, max(320.f, 82 + .63f * size * action.size()));
        float y = top + 94;
        rect(cx - span / 2, y, span, 74, black);
        center(cx, y + 47, action, size, white);
        for (int n = 0; n < 3; ++n) {
            const int beat = cue == Stunt::Approach ? 0 : board ? 1 : 2;
            rect(cx - span / 2 + n * (span + 4) / 3, y + 74, (span - 8) / 3, 6, n <= beat ? accent : black);
        }
        if (touch) {
            pad.buttons(width, [&](int role, float x, float y, float rad, const std::string &name) {
                if (role != Settings::Board && role != Settings::Jump)
                    return;
                const bool lit = pad.down(role) || (waiting && role == guide);
                float r = rad * .91f;
                box(x - r, y - r, r * 2, r * 2, lit ? accent : black);
                center(x, y + 7, name, 23, lit ? reversed : white);
            });
        }
    } else if (r.ending >= 0) {
        const float t = r.ending;
        const char *line = t < 2.8f     ? "SOVA   /   You knew I'd make it."
                           : t < 5.4f   ? "AURELIA   /   I do now. Put the Ytterbium in."
                           : t < 7.9f   ? "SOVA   /   When am I sending you?"
                           : t < 11.4f  ? "AURELIA   /   Just before you beat that game."
                           : t < 13.45f ? "AURELIA   /   Hello again."
                                        : "";
        rect(0, 0, width, 58, black);
        rect(0, 724, width, 86, black);
        text(32, 38, "DESTINY    /    THE BLACK SUN ERA", 17, legible);
        text(width - 164, 38, pad.enabled ? "TAP   SKIP" : controller.active ? "[A] SKIP" : "[SPACE] SKIP", 16, white);
        const float start = t < 2.8f ? 0 : t < 5.4f ? 2.8f : t < 7.9f ? 5.4f : t < 11.4f ? 7.9f : 11.4f;
        const float end = t < 2.8f ? 2.8f : t < 5.4f ? 5.4f : t < 7.9f ? 7.9f : t < 11.4f ? 11.4f : 13.45f;
        if (*line)
            subtitle(line, t - start, end - start, min(23.f, width / 34));
        if (t > 10.9f && t < 11.9f)
            rect(0, 0, width, 810, black, 1 - ease(abs(t - 11.4f) / .5f));
        if (t > 15.9f)
            rect(0, 0, width, 810, black, ease((t - 15.9f) / .57f));
    } else if (r.room >= 0) {
        float t = r.room;
        if (t >= 1.08f && t < 3.48f) {
            rect(0, 724, width, 86, black, .94f);
            subtitle("SOVA   /   ...Fuck.", t - 1.08f, 2.4f, min(25.f, width / 24.f));
        } else if (t >= 5.96f) {
            const char *line = t < 7.84f    ? "AURELIA   /   Hello again."
                               : t < 10.77f ? "SOVA   /   I took an oath here. I serve Ukraine."
                               : t < 14.19f ? "AURELIA   /   You were DESTINY's sleeper long before that."
                                            : "AURELIA   /   I need you to steal the Ytterbium.";
            rect(0, 724, width, 86, black, .94f);
            const float start = t < 7.84f ? 5.96f : t < 10.77f ? 7.84f : t < 14.19f ? 10.77f : 14.19f;
            const float end = t < 7.84f ? 7.84f : t < 10.77f ? 10.77f : t < 14.19f ? 14.19f : 16.4f;
            subtitle(line, t - start, end - start, min(23.f, width / 38.f));
        }
        if (t > 16.4f)
            rect(0, 0, width, 810, black, ease((t - 16.4f) / .58f));
    } else if (r.opening >= 0) {
        const float t = r.opening;
        float bars = 75 * (1 - ease((t - 11.78f) / 1.07f));
        rect(0, 0, width, bars, black);
        rect(0, 810 - bars, width, bars, black);
        if (t < 11.75f) {
            text(32, 45, "SOVA   /   00", 17, legible);
            text(width - 164, 45, pad.enabled ? "TAP   SKIP" : controller.active ? "[A] SKIP" : "[SPACE] SKIP", 16, white);
            const char *line = t < 2.45f   ? "UKRAINE     /     WESTBOUND SUPPLY LINE"
                               : t < 5.86f ? "COMMAND   /   Sova. Put the Ytterbium back."
                               : t < 9.25f ? "COMMAND   /   That is our entire reserve."
                                           : "SOVA   /   Then you know where to find me.";
            const float start = t < 2.45f ? 0 : t < 5.86f ? 2.45f : t < 9.25f ? 5.86f : 9.25f;
            const float end = t < 2.45f ? 2.45f : t < 5.86f ? 5.86f : t < 9.25f ? 9.25f : 11.75f;
            subtitle(line, t - start, end - start, min(21.f, width / 34), 780);
        }
        if (t < .42f)
            rect(0, 0, width, 810, black, 1 - ease(t / .42f));
        if (t >= 12.28f)
            rect(0, 0, width, 810, black, ease((t - 12.28f) / .48f));
    } else if (mode == Mode::Menu && r.w < r.h) {
        const float span = width - 2 * edge, half = (span - 12) * .5f;
        const float top = 27 - extra, base = 810 + extra - 331;
        auto tab = [&](Action a, float x, float y, float w, float h, const std::string &name, float size) {
            bool over = button(a, {x, y, w, h});
            box(x, y, w, h, over ? accent : white);
            center(x + w * .5f, y + h * .5f + .32f * size, name, size, over ? reversed : black);
        };
        themeSelector(edge, top);
        const bool resize = canResize && !touch;
        float slot = (span - 226) / ((resize ? 5 : 4) + (console.practice ? 0 : 1));
        int i = 0;
        auto tool = [&](Action a, const std::string &label) {
            const float length = label.size() * glyphs[layoutStrike]['0'].adv / layoutStrike;
            tab(a, edge + 234 + slot * i++, top, slot - 8, 37, label, min(15.f,(slot-17)/length));
        };
        tool(OpenSettings, "SETTINGS");
        if (!console.practice) tool(SuitOpen, "SUITS");
        tool(ToggleMusic, quiet ? "NO MUSIC" : "MUSIC");
        tool(Mute, mute ? "UNMUTE" : "MUTE");
        if (resize)
            tool(Portrait, portraitLock ? "RESTORE" : "9:16");
        tool(Quit, fromRookfall ? "RETURN" : "QUIT");
        const float sc = min(1.05f, (810 + 2 * extra) * .00073f);
        mark(edge + 6, top + 64 + 141 * sc, sc);
        float actionY=base-(updateNotice.empty()?75:118);
        if (!console.practice) {
            const int count=1+int(introAvailable)+int(!directSchool);
            float unit=(span+12)/count, x=edge;
            if(introAvailable) { introButton(x,actionY,unit-12,61); x+=unit; }
            if(!directSchool) { tab(SchoolOpen,x,actionY,unit-12,61,"FLIGHT SCHOOL",20); x+=unit; }
            tab(TrialOpen,x,actionY,unit-12,61,touch?"GHOST RACE":controller.active?"[X] GHOST RACE":"[V] GHOST RACE",21);
        }
        if (!updateNotice.empty()) {
            rect(edge, base - 42, span, 31, black);
            center(cx, base - 21, updateNotice, min(17.f, (span - 20) / (.61f * updateNotice.size())), white);
        }
        rect(edge, base, span, 40, black);
        if (slotAccess) slotButton(edge,base,121,40);
        const float ledge = edge + (slotAccess ? 125.f : 0.f);
        text(ledge + 13, base + 27, "PARTS  " + two(g.run.book.parts) + "/24", 18, white);
        text(ledge + 188, base + 27, "ESCAPES  " + two(g.run.book.convoys), 18, white);
        if (hasSave)
            text(width - edge - 174, base + 27, "STAGE  " + two(savedStage) + " / " + two(stages), 17, legible);
        tab(Prev, edge, base + 50, 55, 55, "<", 26);
        tab(Next, edge + half - 55, base + 50, 55, 55, ">", 26);
        rect(edge + 55, base + 50, half - 110, 55, black);
        center(edge + half * .5f, base + 84, labels[g.difficulty], 20, white);
        tab(New, edge + half + 12, base + 50, half, 55, "SEED  " + serial(g.seed) + "   /  NEW", 18);
        const float third = (span - 24) / 3;
        tab(Endless, edge, base + 117, third - 62, 65, "ENDLESS", 24);
        setupButton(r, edge + third - 60, base + 117, 60, 65);
        tab(Daily, edge + third + 12, base + 117, third, 65, "DAILY", 24);
        tab(directSchool?SchoolOpen:OpenMultiplayer, edge + 2 * (third + 12), base + 117, third, 65, roomLabel, 21);
        if (hasSave) {
            primary(edge, base + 194, half, ContinueRun, "CONTINUE");
            tab(Play, edge + half + 12, base + 194, half, 73, "NEW RUN", 25);
        } else
            primary(edge, base + 194, span, Play, "START RUN");
        rect(0, base + 285, width, 46, black);
        center(cx, base + 314, controller.active ? "LEFT STICK   CURSOR    /    VIEW   CONTROLLER SETUP" : settings.rules.peaceful ? "PEACEFUL    /    PAUSE FOR GEAR AND HUD"
                              : touch ? "DRAG TO LOOK    /    HOLD JUMP TO GLIDE"
                                      : "HOLD JUMP TO GLIDE    /    [ESC] PAUSE", 18, white);
    } else if (mode == Mode::Menu) {
        float sc = std::min(width / 1440.f, 1.f);
        const bool suitHover = !console.practice && button(SuitOpen, {edge,35,212,37});
        rect(edge, 35, 212, 37, suitHover ? accent : white);
        for (int j = 0; j < 3; j++) {
            float x = edge + 9 + 6 * j, y = 43 + 7 * j;
            quad({x, y}, {x + 43 - 11 * j, y}, {x + 38 - 11 * j, y + 5}, {x + 5, y + 5}, suitHover ? reversed : black);
        }
        text(edge + 67, 59, console.practice ? "PRACTICE" : touch ? "FLIGHT SUITS" : controller.active ? "[RS] SUITS" : "[I] FLIGHT SUITS", 15,
             suitHover ? reversed : black);
        float right = width - edge;
        const bool resize = canResize && !touch;
        const float leftTools = resize ? 335.f : 223.f;
        const bool compact = right - edge < (slotAccess ? leftTools + 786.f : resize ? 1000.f : 925.f);
        if (resize) {
            bool over = button(Portrait, {edge + 223, 35, 101, 37});
            box(edge + 223, 35, 101, 37, over ? accent : white);
            center(edge + 273, 59, portraitLock ? "RESTORE" : controller.active ? "9:16" : "9:16  F9", 16, over ? reversed : black);
        }
        if (slotAccess) slotButton(edge+leftTools,35,118,37);
        const float lead = slotAccess ? leftTools + 130 : resize ? 341 : 235;
        if (!compact && right - edge > lead + 673)
            rect(edge + lead, 52, right - edge - lead - 673, 2, black);
        themeSelector(compact ? right - 226 : right - 538, compact ? 83 : 35);
        float sx = compact ? right - 343 : right - 655, sy = compact ? 83.f : 35.f;
        bool opts = button(OpenSettings, {sx, sy, 109, 37});
        box(sx, sy, 109, 37, opts ? accent : white);
        center(sx + 54, sy + 24, "SETTINGS", 16, opts ? reversed : black);
        const float musicWidth = touch ? 96 : 70;
        bool musicOver = button(ToggleMusic, {right - 304, 35, musicWidth, 37});
        box(right - 304, 35, musicWidth, 37, musicOver ? accent : white);
        center(right - 304 + musicWidth * .5f, 59, quiet ? (touch ? "MUSIC OFF" : controller.active ? "MUSIC -" : "[B] OFF") : "MUSIC", 15,
               musicOver ? reversed : black);
        for (int i = 0; i < 3; i++) {
            if (touch && i == 1)
                continue;
            const float size = touch ? 96.f : 70.f;
            float x = touch ? right - 200 + 52 * i : right - 226 + 78 * i;
            bool over = button(i == 0 ? Mute : i == 1 ? Full : Quit, {x, 35, size, 37});
            box(x, 35, size, 37, over ? accent : white);
            center(x + size * .5f, 59,
                   i == 0   ? (mute ? "UNMUTE" : "MUTE")
                   : i == 1 ? (controller.active ? "SCREEN" : "[F11]")
                            : fromRookfall ? "ROOKFALL" : "QUIT",
                   i == 2 && fromRookfall && !touch ? 12 : 15, over ? reversed : black);
        }
        if (!updateNotice.empty()) {
            const float length = min(width - 2 * edge, 26.f + 9.4f * float(updateNotice.size()));
            const float top = compact ? 131.f : 81.f;
            rect(right - length, top, length, 28, black);
            rect(right - length, top, 5, 28, accent);
            text(right - length + 14, top + 19, updateNotice,
                 min(15.f, (length - 22.f) / (.61f * updateNotice.size())), white);
        }
        float x = edge + 8, y = 263;
        mark(x, y, sc);
        // Keep the machine's rewind charges distinct from its renewable
        // in-flight meter and from the permanent salvage milestones.
        const bool stacked = width < 1220;
        const float cardW = min(615.f, right - edge - (stacked ? 340.f : 570.f));
        const float cardX = right - cardW, cardY = stacked ? (hasSave ? 441.f : 480.f) : 634.f;
        if (cardW >= 342 && !stacked) {
            rect(cardX, cardY, cardW, 88, black);
            quad({cardX + 5, cardY + 5}, {cardX + 79, cardY + 5}, {cardX + 66, cardY + 83},
                 {cardX + 5, cardY + 83}, accent);
            text(cardX + 14, cardY + 25, "70", 15, reversed);
            text(cardX + 13, cardY + 68, "Yb", 50, reversed, true, -.05f);
            auto caption = [&](float offset, const std::string &line, unsigned color) {
                text(cardX + 91, cardY + offset, line, min(16.f, (cardW - 101) / (.61f * line.size())),
                     color);
            };
            caption(24, "You stole your unit's last Ytterbium.", white);
            int limit = settings.rules.rewinds;
            caption(50, settings.rules.peaceful ? "Peaceful   /   Infinite rewinds" : limit ? "Rewinds per sector   /   " + std::to_string(limit)
                              : "Rewinds disabled for this flight.", white);
            caption(76, settings.rules.peaceful ? "Pause to buy gear or hide the HUD." : limit ? "Beacons at 05/10/15/20/25 save and recharge."
                              : "Beacons at 05/10/15/20/25 save your progress.", legible);
        }
        if (hasSave && best > 0)
            introButton(right - 219, 574, 219, 42);
        else
            introButton(edge + 340, hasSave ? 685 : 439, 219, 39);
        float bw = 326;
        rect(edge, 441, 326, 33, black);
        const auto parts = g.run.book.parts;
        text(edge + 12, 463,
             parts < 6    ? "6 PARTS    /   START WITH SCRAP"
             : parts < 12 ? "12 PARTS   /   EXTRA HEART"
             : parts < 24 ? "24 PARTS   /   RESCUE LINE"
                          : "FULL KIT   /   RESCUE LINE",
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
               std::string(labels[g.difficulty]) + "  /  " + std::to_string(stages) + " STAGES", 17, black);
        bool over = button(New, {edge, 545, bw, 42});
        rect(edge, 545, bw, 42, black);
        text(edge + 14, 572, "SEED " + serial(g.seed), 16, white);
        text(edge + 226, 572, touch || controller.active ? "NEW" : "[N] NEW", 17, over ? white : legible);
        for (bool daily : {false, true}) {
            float y = hasSave ? (daily ? 491.f : 441.f) : (daily ? 545.f : 488.f);
            float left = edge + bw + 14;
            float length = daily ? 219.f : 166.f, height = hasSave ? 43.f : 47.f;
            bool over = button(daily ? Daily : Endless, {left, y, length, height});
            box(left, y, length, height, over ? accent : white);
            if (!daily) setupButton(r, left + 168, y, 51, height);
            auto ink = over ? reversed : black;
            if (!touch && !controller.active)
                text(left + 12, y + 28, daily ? "[D]" : "[E]", 17, ink);
            text(left + 52, y + 31, daily ? "DAILY" : "ENDLESS", daily ? 30 : 26, ink, true);
        }
        // Leave the bottom row free for Continue and New Run when a save exists.
        const Hit multi{edge + bw + 14, hasSave ? 545.f : 600.f, 219, hasSave ? 42.f : 73.f};
        const bool multiplayer = button(directSchool?SchoolOpen:OpenMultiplayer, multi);
        box(multi.x, multi.y, multi.w, multi.h, multiplayer ? accent : white);
        const auto color = multiplayer ? reversed : black;
        float mid = multi.y + multi.h * .5f;
        if (touch || controller.active) {
            for (float dy : {-6.f, 6.f}) {
                const vec2 tip(multi.x + (dy < 0 ? 44 : 39), mid + dy);
                quad(tip, tip + vec2(-27, 5), tip + vec2(-22, 0), tip + vec2(-27, -5), color);
            }
        } else
            text(multi.x + 12, mid + 6, "[P]", 17, color);
        text(multi.x + 52, mid + 10, roomLabel, directSchool ? 26 : 30, color, true);
        if (hasSave) {
            primary(edge, 600, bw, ContinueRun, "CONTINUE");
            float left = edge + bw + 14;
            rect(left, 600, 219, 33, black);
            text(left + 10, 623, (touch || controller.active ? "STAGE " : "[C]   STAGE ") + two(savedStage) + " / " + two(stages),
                 16, white);
            bool start = button(Play, {left, 637, 219, 36});
            box(left, 637, 219, 36, start ? accent : white);
            center(left + 109, 661, touch || controller.active ? "NEW RUN" : "[J]  NEW RUN", 16, start ? reversed : black);
        } else
            primary(edge, 600, bw, Play, "START RUN");
        rect(edge, 689, 326, 33, black);
        text(edge + 12, 712,
             "PARTS   " + two(g.run.book.parts) + "/24    ESCAPES  " + two(g.run.book.convoys), 16, white);
        if (best > 0) {
            rect(edge + 336, 689, 192, 33, black);
            text(edge + 348, 712, "BEST  " + timeText(best), 17, white);
        }
        rect(0, 738, width, 72, black);
        std::string keys = touch ? "LEFT STICK   MOVE     /     DRAG   LOOK     /     HOLD JUMP   GLIDE     "
                                   "/     HOLD GRIP   CATCH"
                                 : key(Settings::Forward) + " " + key(Settings::Left) + " " +
                                       key(Settings::Back) + " " + key(Settings::Right) + " MOVE    " +
                                       key(Settings::Jump) + " JUMP / HOLD TO GLIDE    " +
                                       key(Settings::Fire) + "/" + key(Settings::Grab) + " HANDS    " + key(Settings::Dash) +
                                       " BURST    " + key(Settings::Dive) + " SLIDE / DIVE    " +
                                       key(Settings::Contracts) + " CONTRACTS    [ESC] PAUSE";
        if (controller.active)
            keys="D-PAD   SELECT     A   CHOOSE     LEFT STICK   CURSOR     VIEW   CONTROLLER SETUP";
        float space=0;
        if(!console.practice) {
            space=212;
            if(!directSchool) {
                bool learn=button(SchoolOpen,{222,749,222,50});
                box(222,749,222,50,learn?accent:white);
                center(333,780,touch || controller.active ? "FLIGHT SCHOOL" : "[K] FLIGHT SCHOOL",18,learn?reversed:black);
                space=444;
            }
            bool ghost=button(TrialOpen,{20,749,192,50});
            box(20,749,192,50,ghost?accent:white);
            center(116,780,touch?"GHOST RACE":controller.active?"[X] GHOST RACE":"[V] GHOST RACE",18,ghost?reversed:black);
        }
        center(cx+space*.5f,780,keys,min(17.f,(width-space-40)/(.61f*keys.size())),white);
    } else if (atm.open && !online) {
        atm.draw(*this, g, r);
    } else if (g.shop) {
        const auto &c = g.run;
        float w = stacked ? 543.f : min(543.f, width * .475f);
        float a = width - w - 34, x = a + 24, right = a + w - 24;
        const vec2 pointer{mouseX, mouseY};
        size_t start = rows.size();
        vec2 shift{0};
        auto column = [&](vec2 offset) {
            if (!stacked) return;
            for (; start < rows.size(); ++start)
                rows[start].xy = rows[start].xy * counterZoom + shift;
            shift = offset;
            controller.offset=offset;
            controller.zoom=counterZoom;
            mouseX = (pointer.x - offset.x) / counterZoom;
            mouseY = (pointer.y - offset.y) / counterZoom;
        };
        if (stacked)
            tillOffset = {cx - (a + w * .5f) * counterZoom, 810 + extra - 798 * counterZoom};
        auto receipt = [&](float span, bool upper) {
            column({cx - (36 + span * .5f) * counterZoom,
                    upper ? -extra - 15 * counterZoom : tillOffset.y - 748 * counterZoom});
        };
        column(tillOffset);
        bool shop = mode == Mode::Shop, end = mode == Mode::Finish;
        const bool counter = shop && c.floormart();
        const bool pickup = counter && (c.pendingGun || c.stage == 29);
        rect(a + 8, 45, w, 727, black);
        box(a, 37, w, 727, white);
        rect(a, 37, w, 43, black);
        auto header = two(c.stage) + "/" + two(stages) + "   " + (counter ? "FLOORMART" : stageName(c.stage));
        float balanceSize = min(16.f, (w - 48) * .41f / (.61f * max(size_t(1), c.balance().size())));
        text(x, 65, header, min(16.f, (w - 48) * .56f / (.61f * header.size())), white);
        text(right - .61f * balanceSize * c.balance().size(), 65, c.balance(), balanceSize, legible);
        text(x, 146,
             shop  ? (counter ? "GUN COUNTER" : "LEV'S SALVAGE")
             : end ? "THE BLACK SUN ERA"
                   : "SUPPLY HOLD",
             min(end ? 58.f : 68.f, w * (end ? .104f : .135f)), black, true, -.04f);
        rect(x, 165, w - 48, 2, black);
        auto rowText = [&](float y, const std::string &line, float size = 17.f) {
            text(x, y, line, min(size, (w - 49) / (.61f * line.size())), black);
        };
        const std::string health = "HP " + two(c.hearts) + "/" + two(c.capacity);
        std::string depart = online ? "READY" : end ? "NEW RUN" : "FLY ON";
        if (online) {
            const float length = min(493.f, a - 70);
            receipt(length, true);
            rect(36, 37, length, 85, black);
            rect(36, 37, 6, 85, accent);
            const auto outcome = room.coop ? (room.winner == room.seat ? "YOU MADE THE CROSSING" : "ALLY MADE THE CROSSING")
                                           : (room.winner == room.seat ? "YOUR POINT" : "RIVAL'S POINT");
            const auto status = room.coop ? std::string(outcome)
                               : std::string(outcome) + "   /   YOU " + two(room.score[room.seat]) +
                                     "   RIVAL " + two(room.score[1 - room.seat]);
            text(54, 70, status, min(18.f, (length - 35) / (.61f * status.size())), white);
            text(54, 104, room.reconnecting ? "RECONNECTING..." :
                 room.peerReady ? "OTHER PILOT READY" : "OTHER PILOT CHOOSING", 17, legible);
            column(tillOffset);
        }
        if (shop || end) {
            // Only the finisher's timer measures a complete crossing.
            const auto time = online && room.winner != room.seat ? std::string()
                              : std::string(g.grade()) + "   " + timeText(g.elapsed) + "   ";
            std::string fitted = c.rig && c.has(c.rig) ? std::string("    RIG / ") + stock[c.rig].title : "";
            if (!saveFailed && !online && !console.practice && wardrobe.award > 0 &&
                c.stage == Wardrobe::patterns[wardrobe.award].flight)
                fitted = std::string("   NEW SUIT / ") + Wardrobe::patterns[wardrobe.award].name;
            rowText(197, time + "CONTRACTS +" + c.money(c.earned) + fitted);
            if (online) {
                rowText(231, health + "    ARMOUR " + two(c.shields) + "    SCRAP " + two(c.scrap));
                rect(x, 249, w - 48, 2, black);
            } else {
                std::string saved = console.practice ? "PRACTICE" : saveFailed ? "SAVE FAILED"
                                    : "BEACON SAVED   /   STAGE " + two(c.stage + 1);
                if (c.peaceful) saved += "   /   INFINITE REWINDS";
                else if (c.rewindLimit) saved += "   /   REWINDS " + std::to_string(c.lives);
                rowText(228, c.beacon() ? saved + "   " + health
                                        : "PARTS " + two(c.book.parts) + "/" + two(beaconParts) + "  +" +
                                              two(c.deposited) + "    " + health + "    REWINDS " +
                                              (c.peaceful ? "INF" : std::to_string(c.lives)));
                for (int j = 0; j < beaconParts; j++)
                    rect(x + j * (w - 48) / beaconParts, 243, (w - 48) / beaconParts - 2, 9,
                         j < c.book.parts ? accent : black);
            }
        }
        auto option = [&](Action action, int k, float y, std::string title, std::string sub,
                          std::string price, bool enabled = true) {
            bool over = enabled && button(action, {x, y, w - 48, 92});
            box(x, y, w - 48, 92, over ? accent : enabled ? white : disabled);
            rect(x, y, 38, 92, black);
            center(x + 19, y + 54, touch ? std::to_string(k) : cap(std::to_string(k)), 18, white);
            auto fore = over ? reversed : black;
            constexpr float pad = 122.f;
            float priceSize = min(16.f, w * .032f);
            float priceX = right - 13 - .61f * price.size() * priceSize;
            float titleSize = min({37.f, w * .07f, (priceX - x - pad - 9) / (.49f * title.size())});
            auto split = sub.find('\n');
            const bool twoLines = split != std::string::npos;
            text(x + pad, y + (twoLines ? 34 : 41), title, twoLines ? min(31.f, titleSize) : titleSize, fore, true);
            text(priceX, y + (twoLines ? 31 : 37), price, priceSize, fore);
            if (twoLines) {
                float size = min(16.f, (w - 59 - pad) / (.61f * max(split, sub.size() - split - 1)));
                text(x + pad, y + 56, sub.substr(0, split), size, fore);
                text(x + pad, y + 77, sub.substr(split + 1), size, fore);
            } else if (!sub.empty())
                text(x + pad, y + 72, sub, min(16.f, (w - 59 - pad) / (.61f * sub.size())), fore);
        };
        const float actions = (w - 48) * (online ? 1.f : .56f);
        if (!end && !online) {
            float bx = x + actions + 8, bw = w - 56 - actions;
            bool open = button(OpenBank, {bx, 584, bw, 44});
            box(bx, 584, bw, 44, open ? accent : black);
            center(bx + bw * .5f, 612, touch ? "BKO ATM" : controller.active ? "[X] BKO ATM" : "[A] BKO ATM", min(17.f, bw * .107f),
                   open ? reversed : white);
        }
        if (pickup) {
            const std::string title = c.pendingGun ? "ORDER PAID" : "FINAL PICKUP";
            rect(x, 275, w - 48, 47, black);
            text(x + 13, 308, title, 22, white);
            if (c.pendingGun) {
                rowText(375, gunName(c.pendingGun), 30);
                rowText(418, "Pick up after flight " + two(c.pickupStage) + ".");
                rowText(453, "Pat has reserved your second slot.");
            } else {
                rowText(375, "No new orders before the last flight.");
                rowText(418, std::string("LEFT    ") + gunName(c.gun));
                rowText(453, std::string("RIGHT   ") + (c.second ? gunName(c.second) : "EMPTY"));
            }
        } else if (shop) {
            for (int j = 0; j < 3; j++) {
                int id = c.offers[j];
                if (id < 0)
                    option(None, j + 1, 275 + j * 101, "Sold", "", "", false);
                else
                    option(Action(BuyA + j), j + 1, 275 + j * 101, c.itemTitle(id, true),
                           !c.canOrder(id) ? "Sell a gun to free a slot" :
                           id == JumpJets ? "Tap " + key(Settings::Jump) + " for a second jump"
                                          : std::string(stock[id].desc),
                           c.money(c.cost(id)), c.canOrder(id) && c.canPay(c.cost(id)));
            }
            bool available = c.canReroll();
            bool hover = available && button(Shuffle, {x, 584, actions, 44});
            box(x, 584, actions, 44, hover ? accent : white);
            center(x + actions * .5f, 612,
                   counter && c.second ? "SLOTS FULL" :
                   c.reshuffles >= c.rerollLimit()
                       ? "NO REROLLS"
                       : (touch ? "REROLL  " : controller.active ? "[Y] REROLL  " : "[R]  REROLL  ") +
                             (c.rerollCost() ? c.money(c.rerollCost()) : "FREE"),
                   min(16.f, actions * .064f), hover ? reversed : black);
        } else if (!end) {
            // The winged parcel is stamped above a tear-off ticket for each crate.
            vec2 seal{right - 68, 122};
            auto at = [&](float u, float v) { return seal + vec2(u, v); };
            for (float side : {-1.f, 1.f})
                for (int j = 0; j < 3; j++) {
                    float tip = side * (68 - 10 * j), y = -14 + j * 10;
                    quad(at(32 * side, y), at(tip, y), at(tip - 7 * side, y + 7), at(32 * side, y + 7),
                         black);
                }
            quad(at(-27, -14), at(0, -28), at(27, -14), at(0, 0), black);
            quad(at(-27, -11), at(-1, 3), at(-1, 31), at(-27, 17), black);
            quad(at(1, 3), at(27, -11), at(27, 17), at(1, 31), black);
            quad(at(-18, -19), at(-9, -23), at(18, -9), at(9, -5), accent);
            quad(at(9, -2), at(18, -7), at(18, 8), at(9, 13), accent);

            const std::string source = c.holdName();
            text(x, 191, source, min(17.f, (right - x - 198) / (.61f * source.size())), black);
            text(right - 184, 191, online ? "CHOOSE ONE SUPPLY" : "PICK ONE TO DEPART", 17, black);
            rect(x, 204, right - x, 32, black);
            std::string inventory = health + "   ARMOUR " + two(c.shields) + "   SCRAP " + two(c.scrap) +
                                    (c.loaded ? "   RPG READY" : "   RPG EMPTY");
            center((x + right) * .5f, 226, inventory, min(16.f, (right - x - 14) / (.61f * inventory.size())),
                   white);

            const auto slots = c.supplyChoices();
            const int pick = c.suggestSupply();
            constexpr Action take[] = {Heal, Salvage, Requisition};
            cargoX = x + 74;
            for (int j = 0; j < 3; ++j) {
                const auto &kit = Run::kits[slots[j]];
                cargoIcons[j] = kit.icon;
                const float y = cargoY + cargoStep * j - 50;
                const bool hover = button(take[j], {x, y, right - x, 100});
                const auto ink = hover ? reversed : black;
                box(x, y, right - x, 100, hover ? accent : white);
                rect(x, y, 34, 100, black);
                if (pick == j)
                    rect(x + 2, y + 2, 30, 96, accent);
                center(x + 17, y + 56, touch ? std::to_string(j + 1) : cap(std::to_string(j + 1)), 18, pick == j ? reversed : white);
                for (int d = 8; d < 96; d += 9)
                    rect(x + 114, y + d, 2, 5, ink);
                const float start = x + 127, span = right - start - 11;
                const std::string title = kit.title, desc = kit.desc, tag = kit.tag;
                const float tagWidth = .61f * 15 * tag.size() + 16;
                float advance = 0;
                for (unsigned char ch : title)
                    if (ch < 127)
                        advance += glyphs[0][ch].adv;
                float size = min(36.f, (span - tagWidth - 8) * displaySize / max(1.f, advance));
                text(start, y + 30 + .32f * size, title, size, ink, true);
                rect(right - 11 - tagWidth, y + 17, tagWidth, 25, black);
                center(right - 11 - tagWidth * .5f, y + 35, tag, 15, white);

                // Keep body text at a readable strike on narrower screens.
                const size_t columns = size_t(max(1.f, span / (.61f * 16)));
                if (desc.size() <= columns)
                    text(start, y + 76, desc, 16, ink);
                else {
                    size_t cut = desc.rfind(' ', columns);
                    if (cut == std::string::npos)
                        cut = columns;
                    text(start, y + 65, desc.substr(0, cut), 16, ink);
                    text(start, y + 86, desc.substr(cut + (desc[cut] == ' ')), 16, ink);
                }
            }
            text(x, 612, "RECOMMENDED   /   " + std::to_string(pick + 1), min(17.f, actions / 13), black);
            depart = std::string(online ? "READY  /  " : "TAKE   ") + Run::kits[slots[pick]].title;

            // Keep the receipt and flight briefing clear of the gyroscope and crates.
            float len = min(475.f, a - 70);
            auto caption = [&](float y, const std::string &line, unsigned colour) {
                text(52, y, line, min(17.f, (len - 32) / (.61f * line.size())), colour);
            };
            if (!online) {
                receipt(len, true);
                rect(36, 37, len, 85, black);
                caption(64,
                        std::string(g.grade()) + "   " + timeText(g.elapsed) + "    CONTRACTS +" +
                            c.money(c.earned),
                        white);
                caption(91,
                        "PARTS " + two(c.book.parts) + "/" + two(beaconParts) + "  +" + two(c.deposited) +
                            "     REWINDS " + (c.peaceful ? "INF" : std::to_string(c.lives)),
                        white);
                const float segment = (len - 32) / beaconParts;
                for (int j = 0; j < beaconParts; ++j)
                    rect(52 + j * segment, 103, segment - 2, 7, j < c.book.parts ? legible : white,
                         j < c.book.parts ? 1.f : .29f);
            }
            receipt(len, false);
            rect(36, 683, len, 81, black);
            rect(36, 683, 6, 81, accent);
            caption(712, "NEXT    /    " + two(c.stage + 1) + "    " + stageName(c.stage + 1), legible);
            caption(744,
                    online            ? "Both pilots must be ready to fly."
                    : c.peaceful      ? "Pause to buy Airburst or Minigun with scrap."
                    : c.beacon()      ? (c.rewindLimit ? "Beacon saved. Rewinds restored." : "Beacon saved.")
                    : c.stage == 2    ? "'They're sending drones. Load up.'"
                    : c.sector() == 6 ? "No more beacons before the border."
                    : c.leg() == 4    ? (c.rewindLimit ? "Reach the beacon to refill rewinds." : "Reach the beacon to save.")
                                      : "Next beacon at stage " + two(interval * c.sector()) + ".",
                    white);
        } else {
            rowText(292, "DESTINY   /   EXTRACTION CONFIRMED", 17);
            rowText(331, "The Ytterbium is gone. So is Aurelia.", 19);
            rowText(370, "Your radio picks up a voice from yesterday.", 18);
            rowText(412, "AURELIA   /   Congratulations, human. :)", 19);
            rect(x, 450, w - 48, 2, black);
            text(x, 504, "FLIGHT TIME    " + timeText(c.clock), 20, black);
            text(x, 545, "INTERCEPTS     " + two(c.kills) + "     RIDES   " + two(c.rides), 17, black);
            text(x, 596, "CROSSINGS      " + two(c.book.convoys), 17, black);
        }
        column(tillOffset);
        primary(x, 656, w - 48, end ? New : Depart, depart);
        if (shop) {
            float len = min(508.f, a - 66);
            receipt(len, false);
            rect(36, 703, len, 54, black);
            std::string line = story::lev(c.stage);
            if(c.floormart()){
                line=c.pendingGun ? "PAT   /   Paid in full. Keep the receipt." :
                     c.stage==29 ? "PAT   /   Last stop. Make it count." :
                     c.second ? "PAT   /   Sell one before ordering another." :
                     "PAT   /   Buy now. Pick up after flight "+two(min(29,c.stage+4))+".";
                for(int j=0;j<2;++j){
                    int wpn=j?c.second:c.gun;
                    float by=593+54*j;
                    bool over=c.second && button(j?SellRight:SellLeft,{36,by,len,46});
                    box(36,by,len,46,over?accent:white);
                    std::string prompt = j?"R   ":"L   ";
                    prompt+=wpn?gunName(wpn):c.pendingGun?"RESERVED":"OPEN SLOT";
                    if(c.second) prompt+=(touch || controller.active ? "   SELL  " : j?"   [5] SELL  ":"   [4] SELL  ")+c.money(c.tradeValue(wpn));
                    text(51,by+30,prompt,min(17.f,(len-30)/(.61f*prompt.size())),over?reversed:black);
                }
            }
            text(52, 738, line, min(17.f, (len - 30) / (.61f * line.size())), white);
        }
        column({});
        controller.zoom=1;
        controller.offset={};
        mouseX = pointer.x;
        mouseY = pointer.y;
    } else if (mode == Mode::Running) {
        const auto &c = g.run;
        int length = int(g.fleet.size()) - 1;
        float rush = max(sat(g.dashFX / .35f), g.ride >= 0 ? .75f : sat((g.speed - 17) / 12) * .5f);
        if (rush > 0 || g.perfectFX > 0) {
            for (int j = 0; j < 60; j++) {
                float a = j * 2.399963f, u = fmodf(j * .351f + g.time * (2 + j % 3), 1.f);
                vec2 dir(cosf(a), sinf(a)), side(dir.y, -dir.x);
                float r0 = min(cx / max(.001f, abs(dir.x)), 405 / max(.001f, abs(dir.y)));
                float strength = max(rush, g.perfectFX * 1.6f);
                vec2 b = vec2(cx, 405) + dir * r0 * (.76f + u * .36f);
                vec2 v = dir * (strength * (28 + float(j % 6) * 12));
                vec2 n = side * strength * (1.f + (j % 4));
                quad(b, b + v + n, b + 1.6f * v, b + v - n, j % 3 ? white : accent, .77f);
            }
        }
        const auto topStart = rows.size();
        if (!firstGap || g.started) {
            rect(30, 26, firstGap ? 150 : 287, 51, black);
            rect(30, 26, 6, 51, accent);
            text(50, 60, trial.active?raceTime(trial.ticks):timeText(g.elapsed), 23, white);
        }
        const auto &cv = g.convoy;
        if(trial.active) {
            text(198,58,"F "+two(c.stage),19,legible);
            rect(width-342,26,312,51,black);
            text(width-327,58,"PEAK "+std::to_string(trial.peak),18,white);
            text(width-173,58,trial.rivalTicks?(trial.station?raceDelta(trial.split):"GHOST"):"SOLO",19,legible);
            rect(cx-127,26,254,51,black);
            center(cx,58,!trial.ticks?"MOVE TO START":"DECK  "+two(g.last+1)+" / "+two(length+1),18,white);
        } else if (cv.active) {
            text(179, 58, std::to_string(cv.metres) + " M", 19, legible);
            rect(width - 342, 26, 312, 51, black);
            text(width - 326, 58, cv.day ? "DAILY" : "ENDLESS", 18, white);
            text(width - 177, 58, c.peaceful ? "PEACEFUL" : cv.plan[EndlessPlan::Waves] == 3 || !g.rules.enemiesPct
                    ? "NO ENEMIES" : "WAVE  " + std::to_string(g.wave), 17, legible);
        } else if (!firstGap) {
            const float target = g.goal() * (g.elapsed <= g.goal()           ? 1.f
                                             : g.elapsed <= 1.21f * g.goal() ? 1.21f
                                                                             : 1.50f);
            text(180, 57, g.elapsed <= target ? std::string(g.grade()) + " " + timeText(target) : "NO MEDAL",
                 14, accent);
            rect(width - 342, 26, 312, 51, black);
            if (room.sprint) {
                text(width - 327, 58, "SPRINT " + std::to_string(room.heat()) + " / 3", 17, white);
                text(width - 139, 58, "FLIGHT " + two(c.stage), 17, legible);
            } else {
                text(width - 327, 58, "STAGE " + two(c.stage) + " / " + two(stages), 17, white);
                const auto balance = c.balance();
                const float currencySize = min(15.f, 227.f / max(1.f, float(balance.size())));
                text(width - 45 - .61f * currencySize * balance.size(), 58, balance, currencySize, legible);
            }
            if (width > 1030) {
                float a = cx - 156;
                box(a, 49, 312, 8, white);
                for (int j = 0; j <= length; j++)
                    box(a + j * 312.f / length - 6, 43, 12, 20, j <= g.last ? accent : white);
            }
        }
        dock(topStart, -extra);
        const auto bottomStart = rows.size();
        if (!firstGap || g.started) {
            rect(30, 733, 144, 46, black);
            center(102, 763, std::to_string(int(g.speed * 3.6f + .5f)) + " KM/H", 20, white);
        }
        const bool canBurst = g.charged || g.extra;
        const bool airborne = g.floor < 0 && g.mantle < 0 && g.ride < 0;
        const bool echo = airborne && g.slowed && c.stage >= 6 && !canBurst && g.echoReady && g.yb >= .25f;
        if (!firstGap || g.dashes || !canBurst) {
            box(182, 733, 163, 46, canBurst || echo ? accent : white);
            const auto burst = echo       ? key(Settings::Dash) + " ECHO"
                               : canBurst ? key(Settings::Dash) + (g.extra && g.charged ? " BURST x2"
                                                                   : airborne           ? " AIR BURST"
                                                                                        : " BURST")
                                          : "RECHARGE";
            center(263, 763, burst, min(16.f, 246.f / burst.size()), canBurst || echo ? reversed : black);
            for (int j = 0; j < 3; j++)
                box(182 + j * 55, 718, 53, 11, g.flow > j * .34f ? accent : white);
        }
        if (!g.aboard() && !c.peaceful && (g.weapon || c.stage >= 3)) {
            if (g.floor >= 0 && g.fleet[g.floor].weak()) {
                rect(30, 83, 133, 30, black);
                center(96, 104, "LIGHT FRAME", 15, white);
            }
            rect(width - 342, 733, 312, 46, black);
            for (int j=0;j<2;++j) {
                int id=j?c.second:c.gun;
                bool out=j?c.rightGun():c.leftGun();
                std::string row=key(j?Settings::RightGun:Settings::Swap)+"  ";
                if (!touch && out) row += key(j ? Settings::Grab : Settings::Fire) + " ";
                if(id) row+=std::string(gunName(id))+(out?"":"  / STOWED");
                else row+= c.pendingGun ? "PICKUP  "+two(c.pickupStage) : "FREE HAND";
                text(width-330,750+21*j,row,min(13.5f,312.f/row.size()),out?white:legible);
            }
            if(!g.canClimb()) center(width-90,761,"NO GRIP",15,legible);
            else if(!g.weapon) center(width-90,761,"+48% GRIP",14,legible);
            else {
                const auto emp = g.pulseCD > 0 ? "EMP  " + two(int(ceilf(g.pulseCD)))
                               : touch ? "EMP READY" : key(Settings::Pulse) + " EMP";
                center(width-90,761,emp,min(15.f,156.f/emp.size()),legible);
            }
        }
        dock(bottomStart, extra);
        if (!g.dead) {
            rect(cx - 4, 401, 8, 8, black);
            rect(cx - 2, 403, 4, 4, white);
            if (g.onRail() || (!g.aboard() && g.weapon))
                for (float s : {-1.f, 1.f})
                    for (float t : {-1.f, 1.f}) {
                        vec2 d(s, t);
                        float a =
                            g.onRail() ? 9 + 90 * g.shotFX : 9 + (g.weapon == 1 ? 10 * g.recoil() : g.shotFX * 43) + (g.weapon == 2 ? 7 : 0);
                        if (g.hitFX > 0) {
                            float radius = 5 + ease(g.hitFX / .13f) * 3;
                            line(vec2(cx, 405) + d * radius, vec2(cx, 405) + d * (radius + 6), 5, black);
                            line(vec2(cx, 405) + d * radius, vec2(cx, 405) + d * (radius + 6), 3, accent);
                            a += 7;
                        }
                        line(vec2(cx, 405) + d * a, vec2(cx, 405) + d * (a + 5), 5, black);
                        line(vec2(cx, 405) + d * a, vec2(cx, 405) + d * (a + 5), 3,
                             g.hitFX > 0 ? accent : white);
                    }
            const bool portrait = r.h > r.w;
            float badgeScale = 1;
            auto badge = [&](float x, float y, const std::string &str, unsigned col) {
                float half = (11 + str.size() * 5.28f) * badgeScale;
                if (touch)
                    half = min(half, max(120.f, cx - 370.f * TouchPad::scale(width)));
                box(x - half, y, half * 2, 35 * badgeScale, col);
                center(x, y + 24 * badgeScale, str,
                       min(17 * badgeScale, (2 * half - 18) / (.61f * str.size())), reversed);
            };
            auto projection = [&](vec3 at) {
                auto q = r.vp * glm::vec4(at, 1);
                if (q.w <= 0)
                    return vec2(-999, -999);
                return vec2(cx + cx * q.x / q.w, 405 - (405 + extra) * q.y / q.w);
            };
            if (airbattle::enabled(g) && g.last >= 3 && g.last < 5) {
                for (auto &panel : g.sections) {
                    if (!airbattle::ferry(panel) || !panel.landable())
                        continue;
                    const vec3 target = panel.pose.world({0, 1.28f, 0});
                    vec2 p = projection(target), tip(0, 1);
                    const float scale = portrait ? 1.65f : 1.f;
                    if (p.y < 115 - extra || p.y > 690 + extra || p.x < 30 * scale || p.x > width - 30 * scale) {
                        if (!portrait || g.section >= 0)
                            continue;
                        // Use the camera ray before perspective division so turning past the wing also reverses
                        // the edge cue. Keep it between the upper HUD and the thumb controls.
                        const auto q = r.vp * glm::vec4(target, 1);
                        vec2 ray(cx * q.x, -(405 + extra) * q.y);
                        if (glm::dot(ray, ray) < .01f)
                            continue;
                        vec2 bounds(cx - 54, clamp(extra - 270.f, 105.f, 290.f));
                        p = vec2(cx, 405) + ray / max(abs(ray.x) / bounds.x, abs(ray.y) / bounds.y);
                        tip = glm::normalize(ray);
                    }
                    tip *= scale;
                    const vec2 bar(tip.y, -tip.x);
                    for (float border : {6.f, 3.f})
                        for (float k : {-1.f, 1.f}) {
                            const vec2 end = p + bar * (k * 19) - tip * 10.f;
                            quad(p + tip * border, end + tip * border, end - tip * border,
                                 p - tip * border, border > 3 ? black : white);
                        }
                }
            }
            bool grab = false, lock = false, snag = false;
            const char *danger = nullptr;
            float deadline = 100.f;
            auto warn = [&](float when, const char *cue) {
                if (when >= 0 && when < deadline) {
                    deadline = when;
                    danger = cue;
                }
            };
            for (int j = 0; j < int(g.foes.size()); j++) {
                const auto &e = g.foes[j];
                if (!e.hp || (e.kind == Dart && e.arrival > .095f) || j == g.ride)
                    continue;
                // The attacker can be behind us, or just outside a narrow view.
                // Keep the most urgent nearby attack on the action ribbon.
                const char *pressure = "RING";
                if (e.pattern == Enemy::Pressure && e.waveGap >= -Enemy::waveWidth &&
                    e.waveGap <= e.radiusAt(Enemy::waveEnd) - e.radiusAt(e.waveAge) + Enemy::waveWidth &&
                    g.p.y <= e.aim.y + Enemy::waveTop &&
                    g.p.y + g.eyeHeight() + .22f >= e.aim.y + Enemy::waveBottom) {
                    const float travel = (e.waveGap - Enemy::waveWidth) * (Enemy::waveEnd - Enemy::waveDelay) /
                                         (e.radiusAt(Enemy::waveEnd) - Enemy::shellRadius);
                    const float eta = max(0.f, Enemy::waveDelay - e.waveAge) + max(0.f, travel);
                    if (eta <= .62f && (g.floor >= 0 || g.velocity.y <= 0)) {
                        pressure = g.floor >= 0 ? "JUMP" : canBurst ? "DASH" : "EVADE";
                        warn(eta, g.floor >= 0 ? "JUMP OVER RING" : canBurst ? "BURST THROUGH RING" : "EVADE RING");
                    }
                } else if (e.pattern == Enemy::Fuse && e.locked &&
                           glm::distance(g.p + vec3(0, .97f, 0), e.aim) < Enemy::shellRadius + 2.8f)
                    warn(e.volley, "MORTAR   /   MOVE");
                else if (e.locked && (e.pattern == Enemy::Bracket || e.pattern == Enemy::FollowUp)) {
                    const vec3 d = e.aim - e.pos, relative = g.p + vec3(0, .97f, 0) - e.pos;
                    float t = glm::dot(relative, d) / max(.001f, glm::dot(d, d));
                    if (t > 0 && glm::length(relative - d * t) < 2.6f)
                        warn(e.remaining(), e.pattern == Enemy::Bracket ? "TWO SHOTS   /   DODGE" : "SECOND SHOT   /   DODGE");
                }
                vec2 q = projection(e.pos);
                snag |= g.grabbable(e);
                if (g.inReach(e))
                    grab = true;
                if (e.locked && e.deck >= 0 && (g.floor == e.deck || g.mantle == e.deck) &&
                    g.canWreck(e, e.deck))
                    lock = true;
                if (q.x < 0 || q.x > width || q.y < -extra || q.y > 810 + extra) {
                    if (e.kind == Dart || (e.kind >= Gunship && e.locked) || e.pattern == Enemy::Pressure) {
                        vec3 source = e.pattern == Enemy::Pressure ? e.aim : e.pos;
                        vec3 local = glm::transpose(mat3(Y(g.yaw) * X(g.pitch))) * (source - r.eye);
                        vec2 v(local.x, -local.y);
                        if (glm::length(v) < .05f)
                            v = {0, 1};
                        v = glm::normalize(v);
                        vec2 n(-v.y, v.x), target = vec2(cx, 405) + v * 177.f;
                        for (float scale : {1.42f, 1.f})
                            quad(target + v * 18.f * scale, target + (-9.f * v + 10.f * n) * scale,
                                 target - v * 3.f * scale, target + (-9.f * v - 10.f * n) * scale,
                                 scale > 1 ? black : legible);
                    }
                    continue;
                }
                float z = glm::distance(e.pos, r.eye);
                float h = clamp(620 / max(.01f, z), 23.f, 96.f);
                if (e.kind == Kite)
                    h *= 1.32f;
                if (e.kind == Gunship)
                    h *= 2.6f;
                for (float s : {-1.f, 1.f})
                    for (float t : {-1.f, 1.f}) {
                        vec2 b = q + vec2(h * s, h * .72f * t);
                        for (vec2 v : {vec2(-10 * s, 0), vec2(0, -10 * t)}) {
                            line(b, b + v, 6, black);
                            line(b, b + v, 3, e.locked ? accent : white);
                        }
                    }
                if (e.kind == Gunship)
                    q = projection(e.pos + vec3(0, 1.9f, 0));
                float y = max(110.f, q.y - .72f * h - 32);
                if (e.pattern != Enemy::Ordinary) {
                    q.x = clamp(q.x, 52.f, width - 52.f);
                    float top = q.x > 367 && q.x < width - 367 ? 138.f : 215.f;
                    y = clamp(q.y - .72f * h - 32, top - extra, 750.f + extra);
                }
                rect(q.x - 45, y, 90, 25, black);
                const char *state = e.kind==Cathedral ? (g.bossShielded()?"SHIELD":"CORE") :
                                    e.kind==Relay && e.boarded ? "RELAY" : e.kind==Relay && e.locked?"DRAIN":
                                    e.pattern == Enemy::Pressure ? pressure :
                                    e.pattern == Enemy::Bracket ? "TWO SHOTS" :
                                    e.kind==Mortar && e.locked ? "MOVE" : e.stagger > 0 ? "STUNNED"
                                    : e.locked && e.kind == Scythe  ? "SLIDE"
                                    : e.locked && e.kind == Winch   ? "DASH"
                                    : e.locked && e.kind == Harrier ? "DODGE"
                                    : e.volley > 0                  ? "FIRING"
                                    : e.locked                      ? "LOCKED"
                                                                    : e.name();
                center(q.x, y + 17, state, 14, e.locked ? legible : white);
                rect(q.x - 45, y + 25, 90, 7, black);
                float unit = 88.f / e.plating();
                for (int n = 0; n < e.hp; ++n)
                    rect(q.x - 44 + unit * n, y + 25, unit - 1, 4, e.hit > 0 ? white : legible);
                if (e.kind == Dart || e.kind == Gunship) {
                    float remaining = e.kind == Dart ? e.remaining() / 5.4f : e.remaining() / 2.72f;
                    rect(q.x - 44, y + 30, 88 * sat(remaining), 1.5f, white);
                }
            }
            const auto jump = key(Settings::Jump), dash = key(Settings::Dash);
            // The hand marker, salvage ribbon and other contact prompts own
            // the action until the player is clear of the obstacle.
            const bool scrap = airborne && std::any_of(g.parts.begin(), g.parts.end(),
                                                       [&](const auto &part) { return g.recoverable(part); });
            std::string call;
            if (g.clinging || g.mantle >= 0 || g.pulling || g.nearBox() || snag || scrap)
                call = "";
            else if (g.onCore())
                call = "";
            else if (danger && !contracts && !g.nextHold().ready) {
                badgeScale = portrait ? 1.68f : 1.16f;
                call = danger;
            } else if (g.hookTarget() >= 0)
                call = (g.floor>=0 ? jump + " + " : "") + key(Settings::Board) + "   BOARD CATHEDRAL";
            else if (g.reel.latched)
                call = jump + "   RELEASE EARLY";
            else if (g.hasTanker() && g.last == 4 && g.ride < 0 && !g.reel.rest &&
                     g.p.z > g.hose(0).z - 1 && g.p.z < g.hose(0).z + 32)
                call = dash + "   BURST THROUGH THE BASKET";
            else if (g.inCabin() || g.aboard() || g.canJoinLift())
                call = "";
            else if (g.onMissile() && !c.airburst)
                call="";
            else if (g.ride >= 0)
                call = "RIDING   /   " + jump +
                       (g.onMissile() ? " TO LAUNCH" : touch ? " TO SLASH" : " TO JUMP + SLASH");
            else if (grab)
                call = key(Settings::Board) + "   BOARD";
            else if (lock)
                call = "DECK LOCK   /   " + jump + (touch ? " NOW" : " JUMP");
            else if (g.rescueFX > 0)
                call = "RESCUE LINE";
            else if (airbattle::enabled(g) && g.section >= 0 && airbattle::ferry(g.sections[g.section]))
                call = g.sections[g.section].age < 2.67f ? "RIDING THE WING" : jump + "   /   BACK TO THE CONVOY";
            else if (airbattle::enabled(g) && g.floor == 4 && g.sorties[1] > .76f && g.sorties[1] < 2.98f) {
                if (portrait) {
                    badgeScale = 1.8f;
                    call = "WING SHORTCUT";
                } else
                    call = airbattle::side(g, 1) < 0 ? "SHORTCUT   /   WING ON THE LEFT"
                                                      : "SHORTCUT   /   WING ON THE RIGHT";
            } else if (g.pitch < -1.02f && g.floor >= 0 && (c.loaded || g.summon > 0))
                call = g.summon > 0 && g.summon < .18f ? jump + " NOW    /    ROCKET JUMP"
                                                       : "ROCKET JUMP    /    " + key(Settings::Rocket) +
                                                             " THEN " + jump + " AT THE SNAP";
            else if(!g.canClimb() && airborne) call=key(Settings::Swap)+" OR "+key(Settings::RightGun)+"    STOW TO CLIMB";
            else if(g.lockout() && g.last >= length - 1) call="BAY LOCKED    /    DESTROY CATHEDRAL";
            else if (g.last >= length - 1) {
                call = g.floor == length ? "RUN INSIDE"
                       : c.beacon()      ? "BOARD THE BEACON TRANSPORT"
                                         : "BOARD THE CARGO PLANE";
                auto q = projection(g.fleet.back().pose.world({0, 1.3f, 4.2f}));
                if (q.x >= 0 && q.x <= width && q.y > -extra && q.y < 810 + extra) {
                    q.y -= 18 + 6 * sinf(7 * g.time);
                    for(float edge : {6.f,3.f})
                        for(float k:{1.f,-1.f})
                            quad(q+vec2(0,edge),q+vec2(k*(17+edge*.5f),-12+edge*.67f),
                                 q+vec2(k*(17-edge*.5f),-12-edge*.67f),q-vec2(0,edge),edge>3?black:white);
                }
            } else if (g.started && !contracts && g.lootFX <= 0) {
                const auto hold = g.nextHold();
                const bool sling = hold.craft >= 0 && g.fleet[hold.craft].climb &&
                                   glm::distance(g.fleet[hold.craft].pose.world(hold.edge), g.p) <= 24.f;
                const auto dive = touch && airborne ? std::string("DIVE") : key(Settings::Dive);
                const auto airDive = touch ? std::string(g.slideLatch ? "TAP DIVE AGAIN" : "HOLD DIVE")
                                     : g.slideLatch ? "PRESS " + dive + " AGAIN TO DIVE"
                                                    : dive + " DIVE";
                if (hold.ready)
                    call.clear(); // The glove already shows the exact catch.
                else if (g.echo.active && g.echo.stepFX > 0)
                    call = "ECHO JUMP   /   BURST READY";
                else if (g.echo.active && !g.echo.stepped && airborne && g.velocity.y <= 2 &&
                         glm::distance(g.p, g.echo.p) < 5.5f)
                    call = "HOLD " + jump + " TO SPRING OFF YOUR ECHO";
                else if (g.echo.pulsed)
                    call = "SOVA II   /   REMOTE EMP";
                else if (g.canPulseEcho())
                    call = (touch ? "YB + EMP" : key(Settings::TimeSlip) + " + " + key(Settings::Pulse)) +
                           "   SPEND ECHO FOR REMOTE EMP";
                else if (g.echo.active && g.echo.age < 1.4f && glm::distance(g.p, g.echo.p) > 3.f)
                    call = "SOVA II   /   DECOY";
                else if (g.last == 4 && g.hasUpdraft() && g.updraft.crest && g.fleet[7].wreck < 0)
                    call = "LAND AT STREAMERS   /   +" + std::to_string(3 + g.run.has(Bloodhound)) + " SCRAP";
                else if (g.last == 4 && g.hasUpdraft() && g.updraft.climbing)
                    call = "HOLD " + jump + "   /   RIDE THE UPDRAFT";
                else if (g.last == 4 && g.hasUpdraft() && g.floor == 4 &&
                         glm::dot(g.sight(), glm::normalize(g.updraftAt(0) - g.p)) > .69f)
                    call = "UPDRAFT   /   HOLD " + jump + " TO GLIDE IN";
                else if (firstGap && g.floor == 0) {
                    badgeScale = portrait ? 1.8f : 1.32f;
                    call = g.speed < 4 ? (touch ? "STICK UP TO RUN" : key(Settings::Forward) + "  RUN")
                                       : (touch ? "JUMP AT THE ARROWS" : jump + "  JUMP AT THE ARROWS");
                } else if (firstGap && airborne && !g.diving && !g.fallGrace) {
                    badgeScale = portrait ? 1.8f : 1.32f;
                    call = "HOLD " + jump + " TO GLIDE";
                } else if (sling)
                    call = (airborne ? ""
                            : touch  ? "JUMP    /    "
                                     : jump + " JUMP    /    ") +
                           "HOLD " + gripKey(g) + " TO CATCH THE RAIL";
                else if (g.floor >= 0 && (g.fleet[g.floor].style == 4 || g.fleet[g.floor].style == 6))
                    call = "SPRING DECK   /   " + jump + " TO LAUNCH";
                else if (g.sliding())
                    call = "SLIDING   /   " + jump + (touch ? " TO KEEP SPEED" : " JUMP TO KEEP SPEED");
                else if (echo)
                    call = dash + " ECHO BURST    /    25% Yb";
                else if (g.diving)
                    call = "RELEASE " + dive + "    /    HOLD " + jump + " TO GLIDE";
                else if (g.gliding)
                    call = "GLIDING   /   KEEP HOLDING " + jump + "    " + airDive;
                else if (airborne && g.velocity.y < 6.f)
                    call = "HOLD " + jump + " TO GLIDE    /    " + airDive;
                else if (g.padFX > 0 && !airborne)
                    call = "EXTRA BURST   /   " + dash + " IN MIDAIR";
                else if (g.dashLeft > 0)
                    call = "BURST";
                else if (g.perfectFX > 0 && !airborne)
                    call = "CLEAN   x" + std::to_string(g.chain);
                else if (airborne && g.run.has(JumpJets) && !g.kicked && g.takeoffFX < .15f)
                    call = "TAP " + jump + " AGAIN TO DOUBLE JUMP";
                else if (g.floor == 0 && !g.last && g.speed >= 9 && !g.slideCooldown && !g.slideLatch)
                    call = touch ? "HOLD SLIDE   /   JUMP AT THE ARROWS"
                                 : "HOLD " + dive + " TO SLIDE    /    " + jump + " JUMP AT THE ARROWS";
                else if (g.floor == 0 && !g.last)
                    call = touch ? "STICK UP TO RUN   /   JUMP AT THE ARROWS"
                                 : key(Settings::Forward) + " RUN    /    " + jump + " JUMP AT THE ARROWS";
                else if (canBurst && !g.dashes && (airborne || g.last > 0))
                    call = dash + " IN MIDAIR TO CROSS LONG GAPS";
            }
            if (g.team.drill && !g.team.released) call.clear();
            if (g.team.drill && g.team.released && g.floor >= 0)
                call = touch ? "LANDED   /   PAUSE TO RETRY" : "LANDED   /   HOLD " + key(Settings::Restart) + " TO RETRY";
            if (!call.empty() && (g.started || g.echo.active) && r.rewindPhase < 0 && resetProgress <= 0 && command.empty() &&
                !wires.open)
                badge(cx, 657, call, accent);
            if (!g.started && !g.echo.active) {
                float w = min(748.f, touch ? max(width - 744.f * TouchPad::scale(width), 225.f) : width - 68);
                float top = r.following ? 648.f : 591.f;
                if (firstGap)
                    w = min(w, 608.f);
                // Tall phones have room above the flight path. Leave the touch targets
                // where they are and wrap the briefing there instead of shrinking the type.
                const bool tall = extra >= 315;
                std::vector<std::pair<std::string, unsigned>> lines;
                if (!tall)
                    rect(cx - w / 2, top, w, firstGap ? 110 : 98, black);
                auto brief = [&](float y, const std::string &line, unsigned color) {
                    if (!tall) {
                        const bool action = firstGap && y == 84;
                        center(cx, top + y + (action ? 9 : 0), line,
                               min(action ? 22.f : 16.f, (w - 30) / (.61f * line.size())), color);
                        return;
                    }
                    // Balance the two lines, preferring a separator over a word break.
                    // Never split the name of a remapped key.
                    const int len = int(line.size());
                    int cut = 0, cost = len;
                    bool keycap = false;
                    if (len > 47) {
                        for (int i = 0; i + 1 < len; ++i) {
                            if (line[i] == '\x1e')
                                keycap = true;
                            if (line[i] == '\x1f')
                                keycap = false;
                            if (keycap || !i || (line[i] != ' ' && line.compare(i - 1, 3, " / ")))
                                continue;
                            const bool phrase = line[i] == '/' || line[i - 1] == '.' || line[i - 1] == '?' ||
                                                line.compare(i, 4, " OR ") == 0;
                            const int score = abs(2 * i - len) - (phrase ? 29 : 0);
                            if (score < cost) {
                                cost = score;
                                cut = i;
                            }
                        }
                    }
                    const auto next = line.find_first_not_of(' ', cut + 1);
                    if (cut && next != std::string::npos) {
                        lines.emplace_back(line.substr(0, line.find_last_not_of(' ', cut - 1) + 1), color);
                        lines.emplace_back(line.substr(next), color);
                    } else
                        lines.emplace_back(line, color);
                };
                if (firstGap) {
                    brief(28, "01  " + std::string(stageName(1)) + "   /   REACH THE OPEN BAY", legible);
                    brief(57, story::brief(1), white);
                    brief(84, touch ? "PUSH THE STICK UP TO RUN" : key(Settings::Forward) + "  RUN TO THE ARROWS", white);
                } else if (c.peaceful) {
                    brief(28, cv.active ? (cv.day ? "DAILY   /   PEACEFUL" : "ENDLESS   /   PEACEFUL")
                                        : two(c.stage) + "   /   " + stageName(c.stage), legible);
                    brief(57, "RPG   /   3 SCRAP PER RELOAD   /   INFINITE REWINDS", white);
                    brief(84, touch || controller.active ? "PAUSE FOR GEAR AND HUD" : "[ESC]   BUY AIRBURST OR MINIGUN   /   HIDE HUD", white);
                } else if (cv.custom) {
                    brief(28, "CUSTOM ENDLESS   /   SEED " + cv.plan.seedLabel(), legible);
                    brief(57, std::string(gunName(g.weapon)) + "   /   " + (c.rig ? stock[c.rig].title : "NO RIG"), white);
                    brief(84, cv.plan.supplyInterval() ? "LAND ON A CROSS TO RESUPPLY" : "NO RESUPPLY AIRCRAFT", white);
                } else if (cv.active) {
                    brief(28,
                          cv.day ? "DAILY   /   SAME COURSE UNTIL MIDNIGHT UTC"
                                 : "ENDLESS   /   LONGEST DISTANCE WINS",
                          legible);
                    brief(57, "LAND ON A CROSS FOR HEALTH, SCRAP AND EQUIPMENT", white);
                    brief(84,
                          cv.ranked ? "NO SHOPS   /   NO REWINDS"
                                    : "PERSONAL BEST ONLY   /   STANDARD RULES FOR WORLD RECORDS",
                          white);
                } else {
                    std::string route = c.stage == stages ? "BORDER"
                                        : c.beacon()      ? "BEACON FLIGHT"
                                        : c.sector() == 6 ? "BORDER AT " + two(stages)
                                                          : "BEACON AT " + two(interval * c.sector());
                    brief(28, "SOVA   /   " + two(c.stage) + "  " + stageName(c.stage) + "   /   " + route,
                          legible);
                    brief(57,
                          c.quietFlight && c.stage == 3 ? "Watch your footing. Stay with the convoy."
                                                        : story::brief(c.stage),
                          white);
                    const auto slow = key(Settings::TimeSlip);
                    std::string lesson = weapons;
                    if (c.stage == 1)
                        lesson = touch ? "JUMP AT THE ARROWS   /   HOLD TO GLIDE   /   REACH THE OPEN BAY"
                                       : jump + " JUMP AT THE ARROWS   /   HOLD " + jump +
                                             " TO GLIDE   /   REACH THE OPEN BAY";
                    else if (airbattle::enabled(g) && !online)
                        lesson = "FOLLOW THE CONVOY OR CATCH THE FALLING WING AT THE FIRST FORK";
                    else if (c.stage == stages)
                        lesson = "BREAK BOTH RELAYS   /   DESTROY CATHEDRAL   /   REACH THE BAY";
                    else if (c.stage == 5 && !c.quietFlight)
                        lesson = "JUMP ON A MISSILE   /   HOLD " + key(Settings::Board) +
                                 " TO TAKE ITS AIRBURST MODULE";
                    else if ((c.stage == 3 || c.stage == 8 || c.stage == 12) && c.second)
                        lesson = key(Settings::Swap) + "  LEFT   /   " + key(Settings::RightGun) +
                                 "  RIGHT   /   STOW BOTH FOR LONGER GRABS";
                    else if (online && c.beacon())
                        lesson = room.coop ? "EITHER PILOT CAN FINISH   /   REVIVE FOR 5 SCRAP"
                                           : "REACH THE END FIRST TO SCORE";
                    else if (c.beacon())
                        lesson = "REACH THE BEACON   /   RESUME AT " + two(c.stage + 1) +
                                 (c.rewindLimit ? "   /   RECHARGE" : "");
                    else if (c.stage == 6)
                        lesson = "ECHO BURST   /   AFTER A BURST, HOLD " + slow + " AND TAP " + dash +
                                 " AGAIN   /   25% Yb";
                    else if (g.echoAllowed() && c.lives && (c.stage == 7 || c.stage == 11))
                        lesson = touch ? "HOLD YB + TAP JOBS   /   CREATE AN ECHO   /   50% Yb"
                                       : slow + " + " + key(Settings::Contracts) + "   /   REPLAY YOUR LAST JUMP   /   50% Yb";
                    else if (c.leg() == 2)
                        lesson = "HOLD " + slow + " IN AIR TO SLOW TIME   /   " +
                                 timeText(g.timeSlipDuration()) + " PER FULL BAR";
                    else if (c.leg() == 4 && g.rigActive(Flywheel))
                        lesson = "FLYWHEEL   /   LAND FAST ON A NEW DECK TO REFILL Yb AND EMP";
                    else if (c.leg() == 4)
                        lesson = "Yb RECHARGE   /   NEW DECK +25%   /   CLEAN LANDING OR CLIMB +50%";
                    else if (c.stage > 6 && c.leg() == 1)
                        lesson = "HOLD " + slow + " TO SLOW TIME   /   " + dash + " ECHO BURST COSTS 25% Yb";
                    brief(84, lesson, white);
                }
                if (tall) {
                    const float size = min(32.f, (extra - 160) / 9.6f);
                    const float step = size * 1.32f;
                    float y = min(348.f, 228.f + (extra - 315.f) * .21f) - extra;
                    float panel = 0;
                    for (const auto &line : lines)
                        panel = max(panel, line.first.size() * size * .61f + 48);
                    panel = min(panel, width - 2 * edge);
                    rect(cx - panel / 2, y, panel, size + step * lines.size(), black);
                    for (const auto &[line, color] : lines) {
                        y += step;
                        center(cx, y, line, min(size, (panel - 48) / (.61f * line.size())), color);
                    }
                }
            }
        }
    } else {
        rect(0, 0, width, 810, black, .55f);
        bool lost = mode == Mode::Lost;
        if (reel.available && !online && !stunt.active() && !g.shop) {
            bool over = button(ReelOpen, {cx-258,65,516,55});
            rect(cx-258,65,516,55,over ? accent : black);
            center(cx,101,touch ? "FLIGHT REPLAY" : controller.active ? "FLIGHT REPLAY" : "[F8]   FLIGHT REPLAY",20,over ? reversed : legible);
        }
        float a = cx - 258;
        rect(a + 7, 138, 516, 556, black);
        box(a, 131, 516, 556, white);
        if (!lost && width > 1010) {
            float left = a - 233;
            rect(left, 131, 222, 556, black);
            text(left + 15, 174, "LOADOUT", 34, white, true);
            text(left + 15, 211, g.rules.peaceful ? "RPG" : g.weapon ? gunName(g.weapon) : "UNARMED", 18, legible);
            if (g.run.rig && g.rigActive(g.run.rig))
                text(left + 15, 234, g.run.itemTitle(g.run.rig, false), 16, legible);
            int y = 256;
            for (int i = 0; i < FirstRig; i++)
                if (g.run.has(i)) {
                    text(left + 15, y, g.run.itemTitle(i, false), 16, white);
                    y += 21;
                }
            if (g.convoy.active) {
                text(left + 15, 547, g.rules.peaceful || g.convoy.plan[EndlessPlan::Waves] == 3 || !g.rules.enemiesPct
                    ? std::to_string(g.convoy.metres) + " M" : "WAVE   " + std::to_string(g.wave), 17, legible);
                text(left + 15, 583, "SUPPLIES   " + std::to_string(g.convoy.pickups), 16, white);
            } else {
                text(left + 15, 547, g.run.balance(), 17, legible);
                text(left + 15, 583, "RESCUE LINES    " + two(g.run.saves), 16, white);
            }
            text(left + 15, 622, "ARMOUR          " + two(g.run.shields), 16, white);
            text(left + 15, 659, "RPG SCRAP       " + two(g.run.scrap), 16, legible);
        }
        constexpr auto &preset = FlightRules::names;
        text(a + 29, 176,
             g.convoy.active
                 ? std::string(labels[g.difficulty]) + (g.convoy.day ? "  /  DAILY" : "  /  ENDLESS") +
                       "  /  " + preset[g.rules.mode()]
                 : std::string(labels[g.difficulty]) + "  /  " + serial(g.run.root) + "  /  STAGE " +
                       two(g.run.stage) + "/" + two(stages),
             17, black);
        rect(a + 29, 193, 458, 2, black);
        if (!lost)
            themeSelector(a + 261, 226);
        const bool approach = lost && hasSave && savedStage == g.run.stage && g.run.beacon();
        const bool anchored =
            !g.convoy.active &&
            (approach || (lost && hasSave && savedStage > 1 && (savedStage - 1) % interval == 0));
        text(a + 27, 272, anchored ? "OUT OF TIME" : lost ? "RUN LOST" : "PAUSED", 80, black, true);
        const auto reset = touch ? std::string("HOLD TO RESET THE RUN")
                                 : "HOLD " + key(Settings::Restart) + " FOR A FULL RESET";
        auto detail = [&](float y, const std::string &line) {
            text(a + 29, y, line, min(16.f, 746.f / line.size()), black);
        };
        if (!lost && g.rules.peaceful) {
            detail(310, std::to_string(g.run.scrap) + " SCRAP   /   +1 EVERY " +
                            std::to_string(Game::scrapSeconds) + " S   /   INFINITE REWINDS");
            auto control = [&](int n, Action action, const std::string &name, const std::string &state,
                               bool enabled) {
                Hit b{a + 29 + n * 155.f, 329, 148, 67};
                const bool hover = enabled && button(action, b);
                box(b.x, b.y, b.w, b.h, hover ? accent : enabled ? white : black);
                const auto ink = hover ? reversed : enabled ? black : white;
                center(b.x + 74, b.y + 26, name, 16, ink);
                center(b.x + 74, b.y + 51, state, 15, ink);
            };
            auto offer = [&](Run::Module mod, int n, Action action, const char *name) {
                const int price = Run::moduleCost(mod);
                const bool fitted = g.run.fitted(mod);
                const std::string shortcut = touch || fitted || controller.active ? "" : "[" + std::to_string(n + 1) + "] ";
                control(n, action, shortcut + name, fitted ? "FITTED" : std::to_string(price) + " SCRAP",
                        !fitted && g.run.scrap >= price);
            };
            offer(Run::Airburst, 0, BuyAirburst, "AIRBURST");
            offer(Run::Minigun, 1, BuyMinigun, "MINIGUN");
            control(2, ToggleFlightHUD, touch || controller.active ? "HUD" : "[H] HUD", cleanFlight ? "SHOW" : "HIDE", true);
        } else if (g.convoy.active) {
            const auto &cv = g.convoy;
            detail(310, std::to_string(cv.metres) + " M   /   " + std::to_string(g.run.kills) +
                            " KILLS   /   " + std::to_string(cv.pickups) + " RESUPPLIES");
            detail(348, "BEST  " + std::to_string(cv.personal) + " M   /   " +
                            (!cv.ranked     ? "LOCAL ONLY"
                             : cv.world < 0 ? "WORLD  --"
                                            : "WORLD  " + std::to_string(cv.world) + " M"));
            detail(384, cv.writeFailed ? "Ghost could not be saved."
                        : cv.custom    ? "Custom flight    /    Seed " + cv.plan.seedLabel()
                        : cv.day       ? "Daily route changes at midnight UTC."
                                       : "Your best run sets the ghost.");
        } else if (anchored) {
            detail(310, g.run.hearts ? "Fell from the convoy. No rewinds left."
                                     : "Suit breached. No rewinds left.");
            detail(348, approach ? (settings.rules.rewinds ? "Retry this flight. Land to refill rewinds." : "Retry this flight. Land to save.")
                                 : (touch || controller.active ? "BEACON " : "[ENTER]  BEACON ") + two(savedStage - 1) + (settings.rules.rewinds ? "    /    REWINDS " + std::to_string(settings.rules.rewinds) : ""));
            detail(384, touch ? "Resume at the beacon or pick a new seed." : reset);
        } else {
            detail(310, "PARTS " + two(g.run.book.parts) + "/24    KILLS " + two(g.run.kills) + "    RIDES " +
                            two(g.run.rides));
            detail(348, lost       ? (g.run.hearts ? "Fell from the convoy." : "Suit breached.")
                        : g.weapon ? weapons
                        : touch    ? "HOLD JUMP TO GLIDE   /   HOLD GRIP TO CATCH"
                                   : "HOLD " + key(Settings::Jump) + " GLIDE   " + key(Settings::Dive) +
                                         " SLIDE / DIVE   " + key(Settings::Dash) + " BURST");
            detail(384, lost    ? "Parts carry over. Gear is lost."
                        : touch ? "JOBS FOR CONTRACTS   /   HOLD YB TO SLOW TIME"
                        : controller.active ? "VIEW   CONTROLLER SETUP     /     START   RESUME"
                        : quiet ? "[B] MUSIC OFF  [M] AUDIO  [T] THEME  [F11] SCREEN"
                                : "[B] MUSIC ON   [M] AUDIO  [T] THEME  [F11] SCREEN");
        }
        const bool showCapture = !lost && !g.rules.peaceful && !room.active();
        if (showCapture) {
            Hit b{a + 339, 420, 148, 73};
            const bool over = button(ToggleFlightHUD, b);
            box(b.x, b.y, b.w, b.h, over ? accent : white);
            const auto ink = over ? reversed : black;
            center(b.x + 74, b.y + 29, touch || controller.active ? "HUD" : "[H] HUD", 17, ink);
            center(b.x + 74, b.y + 54, cleanFlight ? "SHOW" : "HIDE", 16, ink);
        }
        primary(a + 29, 420, showCapture ? 299 : 458, lost ? Retry : Play,
                anchored ? "RESUME STAGE " + two(savedStage)
                : lost   ? "RETRY RUN"
                         : "RESUME");
        for (int j : {0, 1}) {
            float y = 528 + j * 61;
            float span = j && !lost ? 224.f : 458.f;
            if (lost && g.convoy.active) {
                if (!j)
                    continue;
                y = 545.f;
            }
            bool over = button(j ? Home : lost ? New : Retry, {a + 29, y, span, 48});
            box(a + 29, y, span, 48, over ? accent : white);
            center(a + 29 + span / 2, y + 31,
                   j      ? "MAIN MENU"
                   : lost ? (touch || controller.active ? "NEW SEED" : "NEW SEED   [N]")
                          : reset,
                   17, over ? reversed : black);
            if (j && !lost) {
                bool edit = button(OpenSettings, {a + 263, y, 224, 48});
                box(a + 263, y, 224, 48, edit ? accent : white);
                center(a + 375, y + 31, "SETTINGS", 17, edit ? reversed : black);
            }
        }
    }
    if (!modal && !stunt.active() && mode == Mode::Running && r.opening < 0 && !g.dead) {
        if (r.rewindPhase >= 0)
            rewindHUD(g, r);
        else
            flightHUD(g, r, onboarding);
        if (channel && !onboarding) radioHUD(r.theme());
    }
    if (!modal && !stunt.active() && mode == Mode::Running && r.opening < 0 && g.hitCue.remaining > 0)
        damageHUD(g, r);
    if (!online && resetProgress > 0)
        resetMeter(r);
    if (!online && !command.empty()) {
        hot = None;
        rect(cx - 149, 719, 298, 49, black);
        rect(cx - 149, 719, 6, 49, accent);
        text(cx - 126, 750, command + "_", 21, white);
    }
    if (!online && settings.open)
        settings.draw(*this, r);
    if (!modal && wires.open)
        wires.draw(*this, r);
    if (!online && console.practice && r.opening < 0 && !console.open)
        {
            float top=mode==Mode::Shop?(stacked ? 30 - extra : 551.f):g.flagship?132.f:103.f;
            float mid=mode==Mode::Shop?101.f:cx;
            rect(mid-58,top,116,26,black);
            center(mid,top+18,"PRACTICE",15,legible);
        }
    if (!modal && !stunt.active() && pad.enabled && mode == Mode::Running && !wires.open && !console.open && r.opening < 0 && !g.dead &&
        r.rewindPhase < 0)
        pad.draw(*this, r.theme(), g);
    if (online && !modal && mode == Mode::Running && !wires.open && !g.dead && r.rewindPhase < 0)
        roomFlight(g, r.theme());
    if (!online && console.open) {
        hot = None;
        console.draw(*this, r.theme(), pad.enabled || controller.active);
    }
    if (!online && saveFailed && !console.practice && !atm.open && !console.open && !settings.open &&
        r.room < 0 && r.opening < 0 && r.ending < 0) {
        rect(cx - 242, 4, 484, 29, black);
        center(cx, 24, "AUTOSAVE FAILED   /   CHECK STORAGE OR OTHER SESSIONS", 14, white);
    }
    if (!modal && settings.graph && !console.open && !settings.open)
        history.plot(*this, r.theme());
    flushDraw();
    auto icon = [&](int id, float x, float y, float side) {
        const vec2 at = tillOffset + vec2(x,y) * counterZoom;
        drawItemIcon(r, id, at.x, at.y, side * counterZoom);
    };
    if (!modal && mode == Mode::Supplies && !settings.open && !atm.open && !console.open && r.opening < 0) {
        for (int j = 0; j < 3; j++)
            icon(cargoIcons[j], cargoX, cargoY + j * cargoStep, 72);
    } else if (!modal && mode == Mode::Shop && !settings.open && !atm.open && !console.open && r.opening < 0) {
        float x = width - (stacked ? 543.f : min(543.f, width * .475f)) - 10;
        for (int j = 0; j < 3; j++)
            if (g.run.offers[j] >= 0)
                icon(g.run.offers[j], x + 78, 321 + j * 101, 69);
    }
}

#include "gamepad_ui.inc"
void HUD::flushDraw() {
    if (controller.active) controllerLayer();
    if (extra)
        for (auto &point : rows)
            point.xy.y = 405 + (point.xy.y - 405) * (405 / (405 + extra));
    glUseProgram(prog);
    glUniform1f(glGetUniformLocation(prog, "width"), width);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, rows.size() * sizeof(Pt), rows.data(), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
#ifdef SLIPSTREAM_VR
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
#else
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
#endif
    glDrawArrays(GL_TRIANGLES, 0, rows.size());
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}
