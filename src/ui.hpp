#pragma once
#include "render.hpp"
#include "reel_panel.hpp"
#include "wardrobe.hpp"
#include "school.hpp"
#include "briefing.hpp"
#include "slots.hpp"
#include "trial.hpp"
#include "dialogue.hpp"
#include "flight_radio.hpp"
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
    EditEndless, PlanCourse, PlanPilot, PlanReset, PlanBack, PlanFly, PlanShuffle,
    PlanMinus, PlanLast = PlanMinus + EndlessPlan::pageSize * 2 - 1,
    PlanSeedInput, PlanErase, PlanAccept, PlanDigit0, PlanDigit9 = PlanDigit0 + 9,
    ReelExport, ReelOpen, ReelClose, ReelPlay, ReelRate, ReelSeek, ReelPrev, ReelNext, ReelKey, ReelHide, ReelView,
    TrialOpen, TrialBack, TrialLaunch, TrialCopy, TrialSave, TrialRead, TrialMine, TrialWatch, TrialRematch, TrialRoll,
    TrialMinus, TrialLast=TrialMinus+TrialCourse::Count*2-1,
    OpenMultiplayer, HostRace, HostCoop, JoinRoom, RoomBack, RoomConfirm, RoomErase,
    RoomDigit0, RoomDigit1, RoomDigit2, RoomDigit3, RoomDigit4, RoomDigit5,
    RoomDigit6, RoomDigit7, RoomDigit8, RoomDigit9, RoomRevive, RoomReady, RoomLeave, HostSprint,
    SuitOpen, SuitBack, SuitPrev, SuitNext, SuitLeft, SuitRight, SuitPose, SuitEquip,
    SuitFirst, SuitLast = SuitFirst + Wardrobe::count - 1,
    SchoolOpen, SchoolBack, SchoolHints, SchoolGo, SchoolRetry,
    SchoolFirst, SchoolLast=SchoolFirst+Lesson::Count-1,
    SlotOpen, SlotBack, SlotChoose, SlotReplace, SlotGuest, SlotFirst, SlotLast=SlotFirst+2,
    SchoolBriefing, OfferYes, OfferNo, OfferNext, OfferSkip
};
// Preserve 405 as the vertical centre of the original flight instruments.
struct Canvas {
    float width, extra;
    Canvas(int w, int h, float minimum = 1080)
        : width(std::max(minimum, 810.f * w / std::max(1,h))),
          extra(std::max(0.f, (width * h / std::max(1,w) - 810.f) * .5f)) {}
    vec2 at(float x, float y) const { return {x * width, y * (810 + 2 * extra) - extra}; }
};
// This is an editor for a future launch. Escape discards the draft, Enter
// applies it. The direct Endless and Daily buttons never consult this draft.
struct FlightPlanner {
    EndlessPlan draft;
    int tab = 0, row = 0, digits = 0;
    bool open = false, numberPad = false;
    int entered = 0;
    EndlessPlan::Field field() const { return EndlessPlan::Field(tab * EndlessPlan::pageSize + row); }
    bool locked(EndlessPlan::Field f, const FlightRules &rules) const {
        return f >= EndlessPlan::Weapon && f <= EndlessPlan::Rewinds && draft.rules(rules).peaceful;
    }
    void focus(int dir, const FlightRules &rules) {
        do row = (row + dir + EndlessPlan::pageSize) % EndlessPlan::pageSize;
        while (locked(field(), rules));
        digits = 0;
    }
};
struct HUD {
    void seedPad(const Theme &,float x,float y,float h,int entered,int digits);
    TrialPanel trial;
    void trialMenu(const Game &,const Theme &);
    ReelPanel reel;
    void drawReel(const Theme &);
    void flushDraw();
    CampaignSlots slots;
    void slotMenu(const Renderer &);
    TrainingOffer offer;
    void briefingView(const Renderer &);
    School school;
    void schoolView(const Game &, const Renderer &, Mode);
    Wardrobe wardrobe;
    glm::ivec4 suitViewport{};
    void suitMenu(Renderer &);
    FlightPlanner planner;
    void planMenu(const Renderer &);
    void setupButton(const Renderer &, float x, float y, float w, float h);
    Stunt stunt;
    bool offerIntro = true;
    dialogue::Caption speech;
    FlightRadio flightRadio;
    void radioHUD(const Theme &);
    Terminal console;
    TouchPad pad;
    struct PadUI {
        bool attached=false, active=false, pointer=false, open=false, waiting=false;
        int row=0;
        vec2 pos{.5f,.5f}, offset{};
        float zoom=1;
        struct Target { Action id; vec2 center; };
        std::vector<Target> targets;
    } controller;
    void controllerLayer();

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
