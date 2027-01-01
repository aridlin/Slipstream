#pragma once
#include "sound.hpp"
#include "difficulty.hpp"
#include "render.hpp"
#include <SDL_keycode.h>
#include <array>
#include <iosfwd>

struct HUD;

// Custom accents can be as dark as black. Keep labels readable without
// changing the actual RGB selected for the scene, swatches and fills.
unsigned accentText(const Theme &theme);
unsigned legibleAccent(const Theme &theme);

struct Settings {
    enum View {
        Display,
        Controls,
        Audio,
        Difficulty,
        Data,
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(SLIPSTREAM_PLAYTEST)
        Views = Data
#else
        Views
#endif
    } view = Display;
    enum Drag { Idle, Shade, Hue, Rule, Fov, Sensitivity, Master, Music, Effects, Radio, Air } dragging = Idle;
    enum Bind {
        Forward,
        Back,
        Left,
        Right,
        Jump,
        Dash,
        Dive,
        Grab,
        Board,
        Fire,
        Rocket,
        Pulse,
        LookLeft,
        LookRight,
        LookUp,
        LookDown,
        Camera,
        Restart,
        Pause,
        Contracts,
        TimeSlip,
        Swap, RightGun,
        Count
    };
    // Negative codes represent SDL mouse button numbers. Both Shift keys
    // and both Ctrl keys share a binding, as in the original controls.
    using Map = std::array<SDL_Keycode, Count>;
    static constexpr Map defaults{
        SDLK_w,  SDLK_s,    SDLK_a, SDLK_d, SDLK_SPACE, SDLK_LSHIFT, SDLK_LCTRL,
        -3,      SDLK_e,    -1,     SDLK_f, SDLK_q,     SDLK_LEFT,   SDLK_RIGHT,
        SDLK_UP, SDLK_DOWN, SDLK_v, SDLK_r, SDLK_p,     SDLK_TAB,    SDLK_c,
        SDLK_1,  SDLK_2};
    // Stable values independent of SDL's changing list of extra inputs.
    struct Controller {
        enum Button { A, B, X, Y, LB, RB, LT, RT, LS, RS, Up, Down, Left, Right, Slots, Start=Slots, View, Unknown };
        static constexpr const char *names[]{"A","B","X","Y","LB","RB","LT","RT","LS","RS","UP","DOWN","LEFT","RIGHT","START","VIEW","-"};
        static constexpr Bind actions[]{Jump,Dive,Board,Pulse,Dash,Rocket,Grab,Fire,TimeSlip,Camera,Contracts,Restart,Swap,RightGun};
        std::array<Button,Slots> key{A,B,X,Y,LB,RB,LT,RT,LS,RS,Up,Down,Left,Right};
        int dead = 16, speed = 100;
        bool invert = false;
        Button button(Bind bind) const {
            for (int j=0; j<Slots; ++j) if (actions[j]==bind) return key[j];
            return bind==Pause ? Start : Unknown;
        }
        int action(Button b) const {
            for (int j=0; j<Slots; ++j) if (key[j]==b) return actions[j];
            return -1;
        }
        const char *label(Bind bind) const {
            if (bind<=Settings::Right) return "L";
            if (bind>=LookLeft && bind<=LookDown) return "R";
            return names[button(bind)];
        }
        void write(std::ostream &) const;
        void read(std::istream &);
    } controller;
    Map keys = defaults;
    int capture = -1, conflict = -1;
    bool reserved = false, resetting = false;
    bool fullscreen = false, muted = false, musicOff = false;
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(SLIPSTREAM_PLAYTEST)
    bool sharing = false;
#else
    bool sharing = true;
#endif
    bool graph = false, style = false;
    static constexpr int limits[]{30,60,90,120,144,0};
    int limitIndex = int(std::size(limits)) - 1; // Display
    int limit() const { return limits[limitIndex]; }
    std::string playerId;
    static constexpr int minFov = 50, defaultFov = 72, maxFov = 100;
    int verticalFov = defaultFov;
    FlightRules rules{}, customRules{};
    EndlessPlan endless;
    bool editingCustom = false;
    static constexpr int rulesPerPage = 5;
    int rulePage = 0, ruleFocus = 0;
    void flipRules() {
        rulePage = 1 - rulePage;
        ruleFocus = 0;
    }
    FlightRules::Preset currentPreset() const { return editingCustom ? FlightRules::Custom : rules.mode(); }
    void selectPreset(FlightRules::Preset);
    void adjustRule(int direction);
    MixOptions mix;
    float sensitivity = 1, master = 1, music = 1, effects = 1;
    bool pending() const { return capture >= 0 || resetting; }
    void cancel();
    void confirm();
    void assign(SDL_Keycode);
    bool held(Bind) const;
    int match(SDL_Keycode) const;
    std::string label(Bind) const;
    float mouseScale() const { return .00215f * sensitivity; }
    void read(std::istream &);
    void write(std::ostream &) const;
    bool open = false, editing = false;
    float hue = 0, saturation = 0, value = 0;
    std::string hex;
    void sync(const Renderer &);
    void custom(Renderer &, unsigned rgb);
    void draw(HUD &, Renderer &);
    void pointer(Renderer &, float width, float x, float y, bool press, int button = 1);
    void type(Renderer &, char digit);
    bool paste(Renderer &, std::string text);
};
