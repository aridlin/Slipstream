#include "settings.hpp"
#include "telemetry.hpp"
#include "ui.hpp"
#include <charconv>
#include <cmath>
#include <SDL.h>
#include <istream>
#include <sstream>
#include <ostream>

namespace {
using S = Settings;
#if defined(__ANDROID__) || defined(SLIP_TEST_ES)
constexpr bool mobile = true;
#else
constexpr bool mobile = false;
#endif
constexpr float leftPad = 30, span = 528, keySpan = 736;
float sizeOf(S::View view) {
    return view == S::Controls ? keySpan : span;
}
float leftEdge(float width, S::View view) {
    return std::max(0.f, std::min(width * .047f, (width - sizeOf(view) - leftPad * 2) * .5f));
}
constexpr Hit patch{0, 410, span, 83};
constexpr Hit spectrum{0, 508, span, 34};
constexpr Hit paceChoice{0, 610, 166, 45}, graphChoice{180, 610, 160, 45}, styleChoice{354, 610, 174, 45};
constexpr Hit field{324, 289, 204, 48};
constexpr Hit option{0, 675, 249, 55};
Hit done(S::View view) {
    if (view == S::Data || (mobile && view == S::Display))
        return {0, 675, span, 55};
    return {265, 675, sizeOf(view) - 265, 55};
}
Hit tab(int i) {
    constexpr float desktop[]{0, 97, 197, 271, 424, 533};
    constexpr float compact[]{0, 122, 251, 356, 533};
    const auto *edges = S::Views == S::Data ? compact : desktop;
    return {edges[i], 91, edges[i + 1] - edges[i] - 5, 45};
}
using Rules = FlightRules;
struct RuleField {
    const char *name;
    int Rules::*member;
    int low, high, step;
    const char *unit;
};
constexpr RuleField fields[]{
    {"COYOTE TIME", &Rules::coyoteMs, 0, 300, 5, " MS"},
    {"GRAB REACH", &Rules::reachPct, 75, 175, 1, "%"},
    {"ENEMY SPAWNS", &Rules::enemiesPct, 0, 200, 1, "%"},
    {"GUN DAMAGE", &Rules::damagePct, 50, 200, 1, "%"},
    {"REWINDS", &Rules::rewinds, 0, 5, 1, ""},
    {"AIR CONTROL", &Rules::airControlPct, 50, 200, 1, "%"},
    {"JUMP BUFFER", &Rules::bufferMs, 0, 300, 5, " MS"},
    {"ENEMY ATTACK INTERVAL", &Rules::attackPct, 50, 200, 1, "%"},
    {"POST-HIT IMMUNITY", &Rules::immunityMs, 0, 3000, 50, " MS"},
    {"TIME SLIP DURATION", &Rules::timeSlipPct, 50, 200, 1, "%"}
};
static_assert(std::size(fields) == 2 * S::rulesPerPage);
constexpr auto &presets = FlightRules::names;
Hit difficultyChoice(int i) { return {i * 107.f, 166, 100, 48}; }
Hit ruleBar(int i) { return {66, 252 + i * 87.f, span - 132, 46}; }
Hit nudge(int i, int direction) { return {direction < 0 ? 0.f : span - 46, ruleBar(i).y, 46, 46}; }
Hit dataChoice(int row, int i) {
    return {365 + 86.f * i, 170 + 255.f * row, 77, 46};
}
Hit action(int i) {
    return {(i / 12) * 377.f, 199 + (i % 12) * 33.f, 359, 31};
}
Hit slider(S::Drag d) {
    if (d == S::Fov)
        return {158, 553, 278, 46};
    if (d == S::Sensitivity)
        return {254, 605, 398, 42};
    return {0, 201 + (d - S::Master) * 82.f, span, 42};
}
constexpr Hit nightSwitch{0,578,249,49}, focusSwitch{265,578,263,49};
constexpr Hit scoreSwitch{264,243,185,39};
Hit toggle(S::Drag d) {
    if (d == S::Music)
        return {119, slider(d).y - 40, 135, 39};
    return {193, slider(d).y - 40, 180, 39};
}
constexpr const char *names[] = {
    "FORWARD",      "BACK",        "STRAFE LEFT",      "STRAFE RIGHT", "JUMP / GLIDE", "BURST",
    "SLIDE / DIVE", "RIGHT HAND", "INTERACT / BOARD", "LEFT HAND",         "RPG",          "EMP",
    "LOOK LEFT",    "LOOK RIGHT",  "LOOK UP",          "LOOK DOWN",    "CHASE CAMERA", "RESTART (HOLD)",
    "PAUSE",        "CONTRACTS",   "YB TIME SLIP", "LEFT GUN", "RIGHT GUN"};
static_assert(std::size(names) == S::Count);

SDL_Keycode normalizeKey(SDL_Keycode k) {
    if (k == SDLK_RSHIFT)
        return SDLK_LSHIFT;
    if (k == SDLK_RCTRL)
        return SDLK_LCTRL;
    return k;
}
bool assignable(SDL_Keycode k) {
    if (k < 0)
        return k >= -5;
    switch (k) {
    case SDLK_ESCAPE:
    case SDLK_F1:
    case SDLK_F3:
    case SDLK_F2:
    case SDLK_F11:
    case SDLK_BACKQUOTE:
    case SDLK_SLASH:
    case SDLK_KP_DIVIDE:
    case SDLK_m:
    case SDLK_t:
        return false;
    default:
        return SDL_GetScancodeFromKey(k) != SDL_SCANCODE_UNKNOWN;
    }
}
float &level(Settings &s, S::Drag d) {
    if (d == S::Sensitivity)
        return s.sensitivity;
    if (d == S::Master)
        return s.master;
    if (d == S::Music)
        return s.music;
    if (d == S::Radio)
        return s.mix.radio;
    if (d == S::Air)
        return s.mix.air;
    return s.effects;
}
int percent(float level) {
    return int(level * 100.f + .5f);
}
Hit skyChoice(int i) {
    return {i * 179.f, 202, 170, 40};
}
Hit preset(int i) {
    return {i * 107.f, 352, 100, 40};
}

unsigned rgb(vec3 color) {
    auto byte = [](float f) { return unsigned(clamp(f, 0.f, 255.f) + .5f); };
    return byte(color.r) << 16 | byte(color.g) << 8 | byte(color.b);
}
vec3 primary(float hue) {
    float h = 6.f * hue;
    return glm::clamp(vec3(abs(h - 3.f) - 1.f, 2.f - abs(h - 2.f), 2.f - abs(h - 4.f)), 0.f, 1.f);
}
float luminance(unsigned c) {
    vec3 v = channels(c) / 255.f;
    auto linear = [](float x) { return x < .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); };
    return .2126f * linear(v.r) + .7152f * linear(v.g) + .0722f * linear(v.b);
}
} // namespace
unsigned accentText(const Theme &theme) {
    return luminance(theme.accent) < .18f ? theme.paper : theme.ink;
}
unsigned legibleAccent(const Theme &theme) {
    return luminance(theme.accent) < .19f ? rgb(glm::mix(channels(theme.accent), channels(theme.paper), .59f))
                                          : theme.accent;
}

void Settings::sync(const Renderer &r) {
    vec3 c = channels(r.theme().accent) / 255.f;
    value = max({c.r, c.g, c.b});
    float d = value - min({c.r, c.g, c.b});
    saturation = value == 0 ? 0 : d / value;
    if (d > 0) {
        float h = value == c.r ? (c.g - c.b) / d : value == c.g ? 2 + (c.b - c.r) / d : 4 + (c.r - c.g) / d;
        hue = (h < 0 ? h + 6 : h) / 6;
    }
    editing = false;
    hex.clear();
    dragging = Idle;
}
void Settings::custom(Renderer &r, unsigned color) {
    // Preserve the exact accent. Derive the rest of the printing inks from
    // its hue, even at the ends of the brightness range.
    vec3 tint = channels(color);
    tint -= min({tint.r, tint.g, tint.b});
    tint /= max({tint.r, tint.g, tint.b, 45.f});
    vec3 dark = vec3(16) + tint * 16.f;
    vec3 paper = vec3(235) + tint * 18.f;
    vec3 shadow = glm::mix(dark, channels(color), .51f);
    shadow = glm::mix(shadow, paper, .32f * (1.f - ease(luminance(color) / .12f)));
    r.custom = {"CUSTOM", rgb(dark), rgb(shadow), color, rgb(paper), rgb(paper * .84f)};
    r.customActive = true;
    r.applyTheme();
}

bool Settings::paste(Renderer &r, std::string text) {
    if (text.size() == 7 && text[0] == '#')
        text.erase(0, 1);
    if (text.size() != 6)
        return false;
    unsigned color = 0;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, color, 16);
    if (result.ec != std::errc{} || result.ptr != end)
        return false;
    custom(r, color);
    sync(r);
    return true;
}
void Settings::type(Renderer &r, char digit) {
    hex += digit;
    if (hex.size() == 6)
        paste(r, hex);
}

void Settings::cancel() {
    capture = conflict = -1;
    reserved = resetting = false;
}
void Settings::confirm() {
    if (resetting) {
        if (view == Controls) {
            if (!mobile)
                keys = defaults;
            sensitivity = 1;
        } else if (view == Audio) {
            master = music = effects = 1;
            mix = {};
            muted = musicOff = false;
        }
    } else if (conflict >= 0)
        std::swap(keys[capture], keys[conflict]);
    cancel();
}
int Settings::match(SDL_Keycode k) const {
    k = normalizeKey(k);
    auto pos = std::find(keys.begin(), keys.end(), k);
    return pos == keys.end() ? -1 : int(pos - keys.begin());
}
void Settings::assign(SDL_Keycode k) {
    if (capture < 0)
        return;
    k = normalizeKey(k);
    reserved = !assignable(k);
    if (reserved)
        return;
    conflict = match(k);
    if (conflict < 0 || conflict == capture) {
        keys[capture] = k;
        cancel();
    }
}
bool Settings::held(Bind id) const {
    auto key = keys[id];
    if (key < 0)
        return SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(-key);
    const auto *state = SDL_GetKeyboardState(nullptr);
    return state[SDL_GetScancodeFromKey(key)] || (key == SDLK_LSHIFT && state[SDL_SCANCODE_RSHIFT]) ||
           (key == SDLK_LCTRL && state[SDL_SCANCODE_RCTRL]);
}
std::string Settings::label(Bind id) const {
    SDL_Keycode code = keys[id];
    switch (code) {
    case -1:
        return "LMB";
    case -2:
        return "MMB";
    case -3:
        return "RMB";
    case -4:
        return "MOUSE 4";
    case -5:
        return "MOUSE 5";
    case SDLK_LCTRL:
        return "CTRL";
    case SDLK_LSHIFT:
        return "SHIFT";
    case SDLK_RETURN:
        return "ENTER";
    }
    std::string name = SDL_GetKeyName(code);
    for (char &c : name) {
        if (c < 32 || c > 126)
            return "KEY " + std::to_string(int(SDL_GetScancodeFromKey(code)));
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
    }
    return name.substr(0, 13);
}

void Settings::selectPreset(FlightRules::Preset preset) {
    if (currentPreset() == FlightRules::Custom)
        customRules = rules;
    editingCustom = preset == FlightRules::Custom;
    rules = editingCustom ? customRules : FlightRules::preset(preset);
}

void Settings::adjustRule(int direction) {
    if (!ruleFocus) {
        const int next = (int(currentPreset()) + direction + int(std::size(presets))) % int(std::size(presets));
        selectPreset(FlightRules::Preset(next));
        return;
    }
    const auto &field = fields[rulePage * rulesPerPage + ruleFocus - 1];
    int &v = rules.*field.member;
    v = std::clamp(v + direction * field.step, field.low, field.high);
    rules.peaceful = false;
    editingCustom = true;
}

void Settings::Controller::write(std::ostream &out) const {
    out << "PAD1 " << dead << ' ' << speed << ' ' << invert;
    for (auto k:key) out << ' ' << int(k);
    out << '\n';
}
void Settings::Controller::read(std::istream &in) {
    Controller draft;
    std::string tag;
    if (!(in >> tag >> draft.dead >> draft.speed >> draft.invert) || tag!="PAD1" ||
        draft.dead<5 || draft.dead>40 || draft.speed<30 || draft.speed>200) return;
    std::array<bool,Slots> seen{};
    for (auto &k:draft.key) {
        int n;
        if (!(in >> n) || n<0 || n>=Slots || seen[n]) return;
        seen[n] = true;
        k = Button(n);
    }
    *this = draft;
}
void Settings::write(std::ostream &out) const {
    out << "OPTIONS " << percent(sensitivity) << ' ' << percent(master) << ' ' << percent(music) << ' '
        << percent(effects) << ' ' << fullscreen << ' ' << muted << ' ' << musicOff << "\nKEYS";
    for (auto k : keys)
        out << ' ' << k;
    // A player can deliberately rebind the entire previous layout.
    // The suffix is ignored by older builds that read only the key list.
    out << " V2\nBALANCE " << sharing << ' ' << (sharing && !playerId.empty() ? playerId : "-") << '\n';
    // Keep the original file key so existing profiles and older builds agree.
    out << "RENDER " << limitIndex << ' ' << graph << '\n' << "EXPERIMENTAL " << style << '\n';
    out << "FOV " << verticalFov << '\n';
    const auto preset = currentPreset();
    const auto &saved = preset == FlightRules::Custom ? rules : customRules;
    out << "RULES " << int(preset);
    for (const auto &field : fields)
        out << ' ' << saved.*field.member;
    out << "\nENDLESS1";
    endless.write(out);
    out << "\nMIX1 " << percent(mix.radio) << ' ' << percent(mix.air) << ' ' << mix.night << ' ' << mix.focus;
    out << '\n';
    controller.write(out);
    out << "SCORE1 " << mix.classic << '\n';
}
void Settings::read(std::istream &in) {
    controller = {};
    mix = {};
    endless = {};
    verticalFov = defaultFov;
    rules = customRules = {};
    editingCustom = false;
    sharing = false;
    playerId.clear();
    std::string token;
    int speed, a, b, c;
    bool screen, mute, quiet;
    if (!(in >> token >> speed >> a >> b >> c >> screen >> mute >> quiet) || token != "OPTIONS" ||
        speed < 10 || speed > 300 || std::min({a, b, c}) < 0 || std::max({a, b, c}) > 100)
        return;
    sensitivity = speed / 100.f;
    master = a / 100.f;
    music = b / 100.f;
    effects = c / 100.f;
    mix.radio = effects; // Earlier profiles tied the radio to effects.
    fullscreen = screen;
    muted = mute;
    musicOff = quiet;
    if (!(in >> token) || token != "KEYS")
        return;
    std::string line;
    std::getline(in, line);
    std::istringstream bindings(line);
    Map restored{};
    int count = 0;
    for (; count < Count; ++count) {
        bindings >> std::ws;
        if (bindings.eof())
            break;
        auto &k = restored[count];
        if (!(bindings >> k))
            return;
        k = normalizeKey(k);
        if ((!assignable(k) && k != SDLK_F3 && k != SDLK_BACKQUOTE) ||
            std::find(restored.begin(), restored.begin() + count, k) != restored.begin() + count)
            return;
    }
    if (count < TimeSlip)
        return;

    // The first two layouts ended after Contracts or TimeSlip. The
    // dual-gun release moved use and EMP to free the holster keys.
    // Only migrate complete, untouched factory maps. A single deliberate
    // remap keeps the whole existing layout, including the other hand.
    std::string version;
    bindings >> version;
    Map legacy = defaults;
    legacy[TimeSlip] = SDLK_x;
    if (count == Count) {
        legacy[Board] = SDLK_b;
        legacy[Pulse] = SDLK_g;
        legacy[Swap] = SDLK_q;
        legacy[RightGun] = SDLK_e;
    }
    if (version.empty() && (count == TimeSlip || count == Swap || count == Count) &&
        std::equal(restored.begin(), restored.begin() + count, legacy.begin()))
        restored = defaults;

    // Fill only missing actions or keys since reserved for the console
    // and graph. Prefer unused spares over stealing another action.
    auto freeKey = [&](SDL_Keycode key) {
        return std::find(restored.begin(), restored.end(), key) == restored.end();
    };
    for (int i = 0; i < Count; ++i) {
        auto &k = restored[i];
        if (k && k != SDLK_BACKQUOTE && k != SDLK_F3)
            continue;
        if (freeKey(defaults[i]))
            k = defaults[i];
        else if (i >= count) {
            for (auto spare : {SDLK_z, SDLK_h, SDLK_g, SDLK_x, SDLK_l, SDLK_k, SDLK_i, SDLK_o})
                if (freeKey(spare) && assignable(spare)) {
                    k = spare;
                    break;
                }
        }
        if (!k || k == SDLK_BACKQUOTE || k == SDLK_F3) {
            auto spare = std::find_if(defaults.begin(), defaults.end(), freeKey);
            if (spare == defaults.end())
                return;
            k = *spare;
        }
    }
    keys = restored;
    std::string choice, id;
    if (in >> token >> choice >> id && token == "BALANCE" && choice == "1" &&
        (id == "-" || Telemetry::validId(id))) {
        sharing = true;
        if (id != "-")
            playerId = id;
    }
    int limit;
    bool overlay;
    if(in>>token>>limit>>overlay && token=="RENDER" && limit>=0 && limit<int(std::size(limits))){
        limitIndex=limit;
        graph=overlay;
        if (in >> token >> overlay && token == "EXPERIMENTAL") {
            style = overlay;
            int degrees;
            if (in >> token >> degrees && token == "FOV" && degrees >= minFov && degrees <= maxFov)
                verticalFov = degrees;
            int preset;
            if (in >> token >> preset && token == "RULES" && preset >= FlightRules::Assist &&
                preset <= FlightRules::Peaceful) {
                FlightRules saved;
                std::getline(in, line);
                std::istringstream values(line);
                for (int i = 0; i < int(std::size(fields)); ++i) {
                    // Early profiles only contain the first page of sliders.
                    if (i == rulesPerPage && (values >> std::ws).eof())
                        break;
                    const auto &field = fields[i];
                    int &v = saved.*field.member;
                    if (!(values >> v) || v < field.low || v > field.high)
                        return;
                }
                customRules = saved;
                selectPreset(FlightRules::Preset(preset));
                // Optional trailing extension. Keep older settings intact.
                if (in.peek() != std::char_traits<char>::eof() && in >> token && token == "ENDLESS1") {
                    endless.read(in);
                    int voice, air;
                    bool night, focus;
                    if (in >> token >> voice >> air >> night >> focus && token=="MIX1" &&
                        voice>=0 && voice<=100 && air>=0 && air<=100)
                        mix={voice/100.f,air/100.f,night,focus};
                    if (in.peek() != std::char_traits<char>::eof()) controller.read(in);
                    bool classic;
                    if (in >> token && token == "SCORE1" && in >> classic)
                        mix.classic = classic;
                }
            }
        }
    }
}

void Settings::pointer(Renderer &r, float width, float mx, float y, bool press, int button) {
    float x = mx - leftEdge(width, view) - leftPad;
    if (press) {
        if (pending()) {
            if (button == SDL_BUTTON_LEFT && option.has(x, y))
                cancel();
            else if (resetting || conflict >= 0) {
                if (button == SDL_BUTTON_LEFT && done(view).has(x, y))
                    confirm();
            } else
                assign(-button);
            return;
        }
        if (button != SDL_BUTTON_LEFT)
            return;
        sync(r);
        for (int i = 0; i < Views; i++)
            if (tab(i).has(x, y)) {
                view = View(i);
                return;
            }
        if (view < Difficulty && (!mobile || view != Display) && option.has(x, y)) {
            if (view == Display)
                fullscreen = !fullscreen;
            else
                resetting = true;
            return;
        }
        if (done(view).has(x, y)) {
            open = false;
            return;
        }
        if (view == Difficulty) {
            if (option.has(x, y)) {
                flipRules();
                return;
            }
            for (int i = 0; i < int(std::size(presets)); ++i)
                if (difficultyChoice(i).has(x, y)) {
                    ruleFocus = 0;
                    selectPreset(FlightRules::Preset(i));
                    return;
                }
            for (int i = 0; i < rulesPerPage; ++i) {
                for (int dir : {-1, 1})
                    if (nudge(i, dir).has(x, y)) {
                        ruleFocus = i + 1;
                        adjustRule(dir);
                        return;
                    }
                if (ruleBar(i).has(x, y)) {
                    ruleFocus = i + 1;
                    dragging = Rule;
                }
            }
        } else if (view == Data) {
            for (int i : {0, 1}) {
                if (dataChoice(0, i).has(x, y)) {
                    sharing = i;
                    if (!sharing)
                        playerId.clear();
                }
                if (sharing && dataChoice(1, i).has(x, y)) {
                    if (!i)
                        playerId.clear();
                    else if (playerId.empty())
                        playerId = Telemetry::identity();
                }
            }
        } else if (view == Controls) {
            for (int i = 0; i < Count; ++i)
                if (!mobile && action(i).has(x, y))
                    capture = i;
            if (slider(Sensitivity).has(x, y))
                dragging = Sensitivity;
        } else if (view == Audio) {
            if (scoreSwitch.has(x,y)) mix.classic = !mix.classic;
            if (nightSwitch.has(x,y)) mix.night=!mix.night;
            if (focusSwitch.has(x,y)) mix.focus=!mix.focus;
            if (toggle(Master).has(x, y))
                muted = !muted;
            if (toggle(Music).has(x, y))
                musicOff = !musicOff;
            for (Drag d : {Master, Music, Effects, Radio, Air})
                if (slider(d).has(x, y))
                    dragging = d;
        } else {
            if (slider(Fov).has(x, y))
                dragging = Fov;
            if (paceChoice.has(x,y)) limitIndex=(limitIndex+1)%std::size(limits);
            if (graphChoice.has(x, y))
                graph = !graph;
            if (styleChoice.has(x, y))
                style = !style;
            if (!mobile && field.has(x, y))
                editing = true;
            for (int i = 0; i < Sky::ModeCount; ++i)
                if (skyChoice(i).has(x, y))
                    r.sky.mode = Sky::Mode(i);
            for (int i = 0; i < int(std::size(themes)); ++i)
                if (preset(i).has(x, y)) {
                    r.setTheme(i);
                    sync(r);
                }
            if (patch.has(x, y))
                dragging = Shade;
            if (spectrum.has(x, y))
                dragging = Hue;
        }
    }
    if (dragging == Idle)
        return;
    if (dragging == Rule) {
        const auto &field = fields[rulePage * rulesPerPage + ruleFocus - 1];
        const Hit b = ruleBar(ruleFocus - 1);
        const float t = sat((x - b.x) / b.w);
        rules.*field.member = field.low + field.step * int(std::round(t * (field.high - field.low) / field.step));
        rules.peaceful = false;
        editingCustom = true;
        return;
    }
    if (dragging >= Fov) {
        auto b = slider(dragging);
        float t = sat((x - b.x) / b.w);
        if (dragging == Fov) {
            verticalFov = minFov + int(std::round(t * (maxFov - minFov)));
            return;
        }
        float amount = dragging == Sensitivity ? .1f + 2.9f * t : t;
        level(*this, dragging) = percent(amount) / 100.f;
        return;
    }
    if (dragging == Shade) {
        saturation = sat((x - patch.x) / patch.w);
        value = 1.f - sat((y - patch.y) / patch.h);
    } else {
        hue = sat((x - spectrum.x) / spectrum.w);
    }
    custom(r, rgb(glm::mix(vec3(1), primary(hue), saturation) * (255.f * value)));
}

void Settings::draw(HUD &ui, Renderer &r) {
    // Replace the previous menu instead of dimming the live preview.
    ui.hot = None;
    ui.rows.clear();
    const auto &p = r.theme();
    const float x = leftEdge(ui.width, view) + leftPad;
    const float w = sizeOf(view), panel = w + 2 * leftPad;
    auto frame = [&](Hit b, unsigned fill, unsigned edge, float w = 2) {
        ui.rect(x + b.x - w, b.y - w, b.w + 2 * w, b.h + 2 * w, edge);
        ui.rect(x + b.x, b.y, b.w, b.h, fill);
    };
    auto over = [&](Hit b) { return b.has(ui.mouseX - x, ui.mouseY); };
    ui.rect(x - leftPad + 8, 43, panel, 724, p.ink);
    frame({-leftPad, 35, panel, 724}, p.paper, p.ink, 3);
    ui.text(x, 81, "SETTINGS", 41, p.ink, true, -.05f);
    constexpr const char *titles[] = {"DISPLAY", "CONTROLS", "AUDIO", "DIFFICULTY", "DATA"};
    for (int i = 0; i < Views; i++) {
        Hit b = tab(i);
        bool active = view == i;
        if (active || (!pending() && over(b)))
            ui.rect(x + b.x, b.y, b.w, b.h, active ? p.ink : p.disabled);
        ui.center(x + b.x + b.w * .5f, b.y + 28, titles[i], 13, active ? p.paper : p.ink);
    }
    ui.rect(x, 146, w, 2, p.ink);
    std::string alt = view == Display ? (fullscreen ? "FULLSCREEN  ON" : "FULLSCREEN  OFF")
                      : view == Audio ? "RESET AUDIO"
                                      : "RESET CONTROLS";
    if (mobile && view == Controls)
        alt = "RESET LOOK";
    if (pending())
        alt = "CANCEL   [ESC]";
    auto end = done(view);
    bool confirmable = resetting || conflict >= 0;
    std::string accept = resetting       ? "RESTORE DEFAULTS   [ENTER]"
                         : conflict >= 0 ? "SWAP KEYS   [ENTER]"
                         : capture >= 0  ? "PRESS KEY OR MOUSE BUTTON"
                                         : "DONE   [ESC]";
    if (mobile) {
        if (pending())
            alt = "CANCEL";
        accept = resetting ? "RESTORE DEFAULTS" : "DONE";
    }
    if (view < Difficulty && (!mobile || view != Display)) {
        frame(option, over(option) ? p.disabled : p.paper, p.ink);
        ui.center(x + option.w / 2, option.y + 35, alt, 19, p.ink);
    }
    bool darkButton = over(end) || (pending() && !confirmable);
    frame(end, darkButton ? p.ink : p.accent, p.ink);
    ui.center(x + end.x + end.w / 2, end.y + 35, accept, resetting && view == Audio ? 15 : 19,
              darkButton ? p.paper : accentText(p));
    auto track = [&](Hit b, float t, bool focus) {
        auto y = b.y + b.h * .5f;
        frame({b.x, y - 6, b.w, 12}, p.disabled, p.ink);
        ui.rect(x + b.x, y - 6, b.w * t, 12, p.accent);
        float thumb = x + b.x + b.w * t;
        ui.line({thumb, y - 18}, {thumb, y + 18}, 16, p.ink);
        ui.line({thumb, y - 14}, {thumb, y + 14}, 8, focus || over(b) ? legibleAccent(p) : p.paper);
        return y;
    };
    if (view == Difficulty) {
        ui.center(x + span - 37, 76, rulePage ? "2 / 2" : "1 / 2", 18, p.ink);
        frame(option, over(option) ? p.disabled : p.paper, p.ink);
        ui.center(x + option.w * .5f, option.y + 35, rulePage ? "<  PREVIOUS PAGE" : "NEXT PAGE  >", 19, p.ink);
        for (int i = 0; i < int(std::size(presets)); ++i) {
            Hit b = difficultyChoice(i);
            bool active = currentPreset() == i;
            frame(b, active ? p.ink : over(b) ? p.disabled : p.paper, p.ink);
            ui.center(x + b.x + b.w * .5f, b.y + 30, presets[i], 16, active ? p.paper : p.ink);
            if (!ruleFocus && active)
                ui.rect(x + b.x + 8, b.y + b.h - 7, b.w - 16, 3, legibleAccent(p));
        }
        for (int i = 0; i < rulesPerPage; ++i) {
            const auto &field = fields[rulePage * rulesPerPage + i];
            const Hit b = ruleBar(i);
            const int value = rules.*field.member;
            const float t = float(value - field.low) / (field.high - field.low);
            const bool focus = ruleFocus == i + 1;
            ui.text(x, b.y - 7, field.name, 19, p.ink);
            const bool infinite = rules.peaceful && field.member == &Rules::rewinds;
            ui.center(x + span - 40, b.y - 7, infinite ? "INFINITE" : std::to_string(value) + field.unit,
                      infinite ? 15 : 18, p.ink);
            for (int dir : {-1, 1}) {
                Hit button = nudge(i, dir);
                frame(button, over(button) ? p.disabled : p.paper, p.ink);
                ui.center(x + button.x + button.w * .5f, button.y + 30, dir < 0 ? "-" : "+", 25, p.ink);
            }
            track(b, infinite ? 1.f : t, focus);
        }
        return;
    }
    auto bar = [&](Drag d) {
        Hit b = slider(d);
        float v = d == Fov ? float(verticalFov - minFov) / (maxFov - minFov) : level(*this, d);
        float t = d == Sensitivity ? (v - .1f) / 2.9f : v;
        const float y = track(b, t, dragging == d);
        if (d == Fov) {
            ui.text(x, y + 7, "VERTICAL FOV", 18, p.ink);
            ui.center(x + w - 39, y + 7, std::to_string(verticalFov) + " DEG", 17, p.ink);
            return;
        }
        auto value = std::to_string(percent(v)) + "%";
        if (d == Sensitivity)
            ui.center(x + w - 31, y + 7, value, 20, p.ink);
        else
            ui.center(x + w - 36, y - 32, value, 24, p.ink);
    };
    if (view == Controls && mobile) {
        constexpr const char *gestures[][2] = {
            {"LEFT STICK", "Move. Drag anywhere clear to look around."},
            {"JUMP", "Tap to jump. Hold in the air to glide."},
            {"GRIP", "Hold to catch. Release to drop."},
            {"FIRE", "Drag to aim. Hold to fire both drawn guns."},
            {"USE", "Board, repair. Hold on a missile for burst."},
            {"RPG", "With burst, double tap to recover a fall."},
            {"LEFT / RIGHT", "Draw or stow. Free a hand to climb."},
            {"VIEW", "Switch first and third person."},
            {"YB", "Hold in the air to slow time."},
            {"JOBS", "Show contract rewards and details."},
        };
        float top = 187;
        for (auto &row : gestures) {
            ui.text(x, top, row[0], 20, p.ink);
            ui.text(x + 170, top, row[1], 19, p.ink);
            ui.rect(x, top + 14, w, 1, p.disabled);
            top += 39;
        }
        if (resetting)
            ui.text(x, 595, "RESTORE LOOK SENSITIVITY?", 18, p.ink);
        ui.text(x, 633, "LOOK SENSITIVITY", 19, p.ink);
        bar(Sensitivity);
        return;
    }
    if (view == Controls) {
        std::string message = "CLICK AN ACTION TO CHANGE ITS KEY OR MOUSE BUTTON.";
        if (resetting)
            message = "RESET ALL BINDINGS AND MOUSE SENSITIVITY?";
        else if (conflict >= 0)
            message = std::string("SWAP ") + names[capture] + " AND " + names[conflict] + "?";
        else if (reserved)
            message = "KEY RESERVED. PRESS A DIFFERENT KEY OR MOUSE BUTTON.";
        else if (capture >= 0)
            message = std::string("BINDING   /   ") + names[capture];
        ui.text(x, 183, message, 18, p.ink);
        for (int i = 0; i < Count; ++i) {
            Hit b = action(i);
            bool active = i == capture || i == conflict;
            bool hover = !pending() && over(b);
            if (active || hover)
                ui.rect(x + b.x, b.y, b.w, b.h, active ? p.ink : p.disabled);
            ui.text(x + b.x + 8, b.y + 24, names[i], 18, active ? p.paper : p.ink);
            bool accent = active || hover;
            auto key = label(Bind(i));
            if (active) {
                if (conflict >= 0)
                    key = label(Bind(i == capture ? conflict : capture));
                else
                    key = "...";
            }
            ui.rect(x + b.x + b.w - 139, b.y + 2, 137, b.h - 4, accent ? p.accent : p.disabled);
            ui.center(x + b.x + b.w - 70, b.y + 23, key, key.size() > 10 ? 15 : 18,
                      accent ? accentText(p) : p.ink);
        }
        ui.text(x, 633, "MOUSE SENSITIVITY", 19, p.ink);
        bar(Sensitivity);
        return;
    }
    if (view == Data) {
        auto choice = [&](int row, bool selected) {
            bool available = row == 0 || sharing;
            for (int i : {0, 1}) {
                Hit b = dataChoice(row, i);
                bool chose = selected == bool(i);
                unsigned ink = available ? p.ink : p.disabled;
                unsigned fill = chose ? (i ? p.accent : ink) : available && over(b) ? p.disabled : p.paper;
                frame(b, fill, ink);
                ui.center(x + b.x + b.w * .5f, b.y + 30, i ? "ON" : "OFF", 20,
                          chose ? (i ? accentText(p) : p.paper) : ink);
            }
        };
        ui.text(x, 202, "STAGE SUMMARIES", 34, p.ink, true);
        choice(0, sharing);
        ui.text(x, 251, "Help tune difficulty from your next run.", 19, p.ink);
        ui.text(x, 288, "Send play time, actions, gear, shop totals", 18, p.ink);
        ui.text(x, 315, "and outcomes to aridlin.pl with a random", 18, p.ink);
        ui.text(x, 342, "run ID, game version and platform.", 18, p.ink);
        ui.text(x, 369, "No names, key presses or save files.", 18, p.ink);
        ui.rect(x, 399, w, 2, p.disabled);
        ui.text(x, 457, "LINK RUNS", 34, p.ink, true);
        choice(1, !playerId.empty());
        ui.text(x, 506, "Include a random ID saved on this device", 18, p.ink);
        ui.text(x, 533, "to track progress across runs.", 18, p.ink);
        ui.rect(x, 562, w, 2, p.disabled);
        ui.text(x, 604, "Turning either option off clears queued", 18, p.ink);
        ui.text(x, 631, "summaries and the saved ID.", 18, p.ink);
        return;
    }
    if (view == Audio) {
        for (Drag d : {Master, Music, Effects, Radio, Air}) {
            float y = slider(d).y;
            constexpr const char *names[]{"MASTER","MUSIC","EFFECTS","RADIO","WIND + ENGINES"};
            ui.text(x, y - 10, names[d-Master], 29, p.ink, true);
            if (d == Master || d == Music) {
                Hit b = toggle(d);
                bool off = d == Master ? muted : musicOff;
                std::string state = off ? "UNMUTE" : "MUTE";
                if (!mobile)
                    state += d == Master ? "   [M]" : "   [B]";
                frame(b, off ? p.ink : over(b) && !resetting ? p.disabled : p.paper, p.ink);
                ui.center(x + b.x + b.w / 2, b.y + 26, state, 17, off ? p.paper : p.ink);
            }
            bar(d);
        }
        auto choice=[&](Hit b, const char *name, bool on) {
            frame(b, on ? p.ink : over(b) && !resetting ? p.disabled : p.paper, p.ink);
            ui.center(x+b.x+b.w/2,b.y+31,std::string(name)+(on ? "  ON" : "  OFF"),18,on?p.paper:p.ink);
        };
        frame(scoreSwitch, over(scoreSwitch) && !resetting ? p.disabled : p.paper, p.ink);
        ui.center(x + scoreSwitch.x + scoreSwitch.w / 2, scoreSwitch.y + 26,
                  mix.classic ? "<  CLASSIC  >" : "<  MACH CUT IVb  >", 17, p.ink);
        choice(nightSwitch,"NIGHT MIX",mix.night);
        choice(focusSwitch,"RADIO FOCUS",mix.focus);
        if (resetting)
            ui.text(x,656,"RESET MIX AND UNMUTE?",18,p.ink);
        else if (muted || master == 0)
            ui.text(x,656,"MASTER MUTED",18,p.ink);
        else if (over(scoreSwitch))
            ui.text(x,656,"Switch soundtrack",16,p.ink);
        else if (over(nightSwitch))
            ui.text(x,656,"Soften loud peaks and steady engine noise",16,p.ink);
        else if (over(focusSwitch))
            ui.text(x,656,"Lower the mix while the radio plays",16,p.ink);
        else if (musicOff || music == 0)
            ui.text(x,656,"MUSIC MUTED",18,p.ink);
        return;
    }
    ui.text(x, 183, "ACCESSIBILITY   /   SKY", 19, p.ink);
    if (!mobile)
        ui.text(x + span - 118, 183, "[F2]  CYCLE", 17, p.ink);

    // Keep active choices unambiguous in every hue, including black and white.
    constexpr const char *names[] = {"HORIZON", "SMOOTH", "HALFTONE"};
    constexpr const char *details[] = {"Smooth clouds with a printed sun and mountains",
                                       "No sky patterns and less camera movement",
                                       "Print texture across the whole sky"};
    static_assert(std::size(names) == Sky::ModeCount && std::size(details) == Sky::ModeCount);
    for (int i = 0; i < Sky::ModeCount; ++i) {
        auto b = skyChoice(i);
        bool active = r.sky.mode == i;
        frame(b, active ? p.ink : over(b) ? p.disabled : p.paper, p.ink);
        ui.center(x + b.x + b.w * .5f, b.y + 26, names[i], 17, active ? p.paper : p.ink);
        if (active) {
            vec2 tip{x + b.x + 19, b.y + 25};
            ui.line(tip + vec2(-6, -6), tip + vec2(1, 1), 3, legibleAccent(p));
            ui.line(tip, tip + vec2(12, -13), 3, legibleAccent(p));
        }
    }
    ui.center(x + span * .5f, 265, details[r.sky.mode], 15, p.ink);
    ui.rect(x, 275, span, 2, p.ink);
    ui.text(x, 320, "ACCENT", 34, p.ink, true);
    bar(Fov);
    auto displayChoice = [&](Hit b, const std::string &text, bool on) {
        frame(b, on ? p.ink : over(b) ? p.disabled : p.paper, p.ink);
        ui.center(x + b.x + b.w * .5f, b.y + 29, text, 16, on ? p.paper : p.ink);
    };
    displayChoice(paceChoice, limit() ? "LIMIT " + std::to_string(limit()) + " FPS" : "LIMIT DISPLAY", false);
    displayChoice(graphChoice, std::string(mobile ? "GRAPH " : "[F3] GRAPH ") + (graph ? "ON" : "OFF"), graph);
    displayChoice(styleChoice, style ? "STYLE METER ON" : "STYLE METER OFF", style);
    frame(field, p.paper, p.ink, editing ? 4 : 2);
    frame({field.x + 9, field.y + 8, 40, 32}, p.accent, p.ink, 1);
    char label[8];
    std::snprintf(label, sizeof label, "#%06X", p.accent);
    std::string code = editing ? "#" + hex + std::string(6 - hex.size(), '_') : label;
    ui.text(x + field.x + 70, field.y + 32, code, 25, p.ink);
    for (int i = 0; i < int(std::size(themes)); i++) {
        auto b = preset(i);
        bool active = !r.customActive && r.themeIndex == size_t(i);
        frame(b, active ? p.ink : over(b) ? p.disabled : p.paper, p.ink, 1.5f);
        ui.rect(x + b.x + 6, b.y + 6, 10, 28, themes[i].accent);
        ui.center(x + b.x + 57, b.y + 25, themes[i].name, 15, active ? p.paper : p.ink);
    }
    // A hue strip and a continuous two-axis colour field use interpolated
    // vertex colours. An independent opacity ramp supplies the value axis.
    auto ramp = [&](Hit b, glm::vec4 a, glm::vec4 c, bool vertical) {
        for (int i : {0, 1, 3, 0, 3, 2}) {
            vec2 pt{x + b.x + ((i & 1) ? b.w : 0), b.y + ((i & 2) ? b.h : 0)};
            ui.rows.push_back({pt, {-1, -1}, (i & (vertical ? 2 : 1)) ? c : a});
        }
    };
    frame(patch, p.ink, p.ink);
    ramp(patch, glm::vec4(1), glm::vec4(primary(hue), 1), false);
    ramp(patch, glm::vec4(0), glm::vec4(0, 0, 0, 1), true);
    frame(spectrum, p.ink, p.ink);
    for (int i = 0; i < 6; i++) {
        Hit b = spectrum;
        b.w /= 6;
        b.x += i * b.w;
        ramp(b, glm::vec4(primary(i / 6.f), 1), glm::vec4(primary((i + 1) / 6.f), 1), false);
    }
    auto circle = [&](vec2 center, float size, unsigned color) {
        auto at = [&](int i) {
            float angle = i * (6.283185307f / 32.f);
            return center + size * vec2(cosf(angle), sinf(angle));
        };
        for (int i = 0; i < 32; i++)
            ui.quad(center, at(i), at(i + 1), center, color);
    };
    auto handle = [&](vec2 pos, unsigned color) {
        circle(pos, 11, 0x0c0c0c);
        circle(pos, 9, 0xffffff);
        circle(pos, 6, color);
    };
    handle({x + patch.w * saturation, patch.y + patch.h * (1 - value)}, p.accent);
    handle({x + spectrum.w * hue, spectrum.y + spectrum.h * .5f}, rgb(primary(hue) * 255.f));
}
