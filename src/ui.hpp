#pragma once
#include "render.hpp"
#include "dialogue.hpp"
#include "settings.hpp"
#include "frame_history.hpp"
#include "wiring.hpp"
#include "atm.hpp"
#include "terminal.hpp"
#include "touch.hpp"
#include "room_view.hpp"
#include "stunt.inc"
enum class Mode { Menu, Running, Paused, Shop, Supplies, Finish, Lost };
struct Hit {
    float x, y, w, h;
    bool has(float a, float b) const { return a >= x && a <= x + w && b >= y && b <= y + h; }
};
enum Action {
    None,
    Play,
    Prev,
    Next,
    New,
    Mute,
    Full,
    Portrait,
    Quit,
    Home,
    Retry,
    BuyA,
    BuyB,
    BuyC,
    Shuffle,
    Depart,
    Heal,
    Salvage,
    Requisition,
    ToggleMusic,
    PrevTheme,
    NextTheme,
    OpenBank,
    ContinueRun,
    OpenSettings, SellLeft, SellRight,
    Endless, Daily, BuyAirburst, BuyMinigun, ToggleFlightHUD,
    Intro, IntroDone, IntroExit,
    OpenMultiplayer, HostRace, HostCoop, JoinRoom, RoomBack, RoomConfirm, RoomErase,
    RoomDigit0, RoomDigit1, RoomDigit2, RoomDigit3, RoomDigit4, RoomDigit5,
    RoomDigit6, RoomDigit7, RoomDigit8, RoomDigit9, RoomRevive, RoomReady, RoomLeave
};
// Preserve 405 as the vertical centre of the original flight instruments.
struct Canvas {
    float width, extra;
    Canvas(int w, int h, float minimum = 1080)
        : width(std::max(minimum, 810.f * w / std::max(1,h))),
          extra(std::max(0.f, (width * h / std::max(1,w) - 810.f) * .5f)) {}
    vec2 at(float x, float y) const { return {x * width, y * (810 + 2 * extra) - extra}; }
};
struct HUD {
    Stunt stunt;
    bool offerIntro = true;
    dialogue::Caption speech;
    Terminal console;
    TouchPad pad;
    bool hasSave = false, saveFailed = false, fromRookfall = false;
    int savedStage = 1;
    ATM atm;
    void rewindHUD(Game &g, Renderer &r);
    Settings settings;
    FrameHistory history;
    Wiring wires;
    void flightHUD(Game &g, Renderer &r, bool onboarding);
    void damageHUD(const Game &, const Renderer &);
    void vitals(const Game &, const Theme &);
    void gripHUD(Game &g, Renderer &r);
    bool contracts = false, cleanFlight = false;
    bool echoBranch = false, echoReturn = false, echoPrimed = false;
    float resetProgress = 0;
    void resetMeter(Renderer &r);
    struct Glyph {
        float left, up, w, h, u, v, adv;
    };
    std::vector<std::array<Glyph, 128>> glyphs;
    float pixelScale = 1;
    struct Pt {
        vec2 xy, uv;
        glm::vec4 col;
    };
    std::vector<Pt> rows;
    GLuint prog{}, font{}, vao{}, vbo{};
    Canvas layout(int w, int h, Mode mode) const;
    float extra = 0;
    void dock(size_t first, float offset) {
        if (offset)
            for (; first < rows.size(); ++first)
                rows[first].xy.y += offset;
    }
    float width = 1440, mouseX = 0, mouseY = 0;
    int hot = 0;
    bool quiet = false, canResize = false, portraitLock = false;
    std::string command;
    std::string updateNotice;
    void init();
    void quad(vec2, vec2, vec2, vec2, unsigned, float alpha = 1);
    void rect(float, float, float, float, unsigned, float alpha = 1);
    void line(vec2, vec2, float, unsigned);
    static std::string cap(const std::string &name) { return '\x1e' + name + '\x1f'; }
    std::string key(Settings::Bind id) const;
    std::string gripKey(const Game &g) const {
        return key(!pad.enabled && g.rightOnly() ? Settings::Fire : Settings::Grab);
    }
    std::string triggerKey(const Game &g) const {
        return key(!pad.enabled && g.rightOnly() ? Settings::Grab : Settings::Fire);
    }
    void keyFace(float, float, const std::string &, float, float);
    void text(float, float, const std::string &, float, unsigned, bool title = false, float angle = 0);
    void center(float, float, const std::string &, float, unsigned);
    bool button(Action, Hit);
    RoomView room;
    Hit reviveHit() const;
    Hit passHit(bool gun) const { return {width*.5f+(gun ? -156.f : 6.f),218,150,52}; }
    void roomUI(const Renderer &, Mode);
    void roomFlight(const Game &, const Theme &);
    void draw(Game &, Renderer &, Mode, float mx, float my, bool mute, float best);
};
std::string timeText(float t);
