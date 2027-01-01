#pragma once
#include "settings.hpp"
#include <SDL_touch.h>
#include <array>
struct HUD;
struct TouchPad {
#if defined(__ANDROID__) || defined(SLIP_TEST_ES)
    bool enabled = true;
#else
    bool enabled = false;
#endif
    static constexpr int Move = -2, Look = -3, Free = -4;
    struct Finger {
        SDL_FingerID id = 0;
        int role = Free;
        vec2 at{};
    };
    std::array<Finger, 10> fingers{};
    vec2 thumb{}, cursor{};
    SDL_FingerID pointer = 0;
    bool pressing = false;
    bool secondRocketTap = false;
    // Both presses can arrive before a physics tick. Only spend the
    // buffered tap during the launcher draw the first press started.
    void sampleRocket(Input &input, const Game &g) {
        if (!secondRocketTap || input.rocket)
            return;
        secondRocketTap = false;
        input.rocket = g.run.airburst && g.summon > 0;
    }
    int pressedAction = 0;
    // Keep an event-ordered count. SDL's global touch count may already
    // reflect later events in the same poll batch.
    std::array<SDL_FingerID, 10> contacts{};
    int count = 0;
    bool contact(SDL_FingerID id, bool down) {
        for (int i = 0; i < count; ++i) {
            if (contacts[i] != id)
                continue;
            if (down)
                return false;
            contacts[i] = contacts[--count];
            return true;
        }
        if (!down || count == int(contacts.size()))
            return false;
        contacts[count++] = id;
        return true;
    }
    void clear() {
        fingers = {};
        secondRocketTap = false;
        thumb = {};
        pressing = false;
        count = pressedAction = 0;
    }
    bool down(int role) const {
        for (auto f : fingers)
            if (f.role == role)
                return true;
        return false;
    }
    static std::string label(Settings::Bind id) {
        static constexpr const char *names[] = {
            "STICK", "STICK", "STICK", "STICK", "JUMP", "DASH", "SLIDE", "GRIP", "USE", "FIRE", "RPG",
            "EMP", "DRAG", "DRAG", "DRAG", "DRAG", "VIEW", "RESET", "PAUSE", "JOBS", "YB", "LEFT", "RIGHT"};
        static_assert(std::size(names) == Settings::Count);
        return names[id];
    }
    static float scale(float width) { return clamp(width / 1370.f, .77f, 1.f); }
    float extra = 0;
    vec2 stick(float width) const { return {145 * scale(width), 571 + extra}; }
    template <class F> void buttons(float width, F button) const {
        using S = Settings;
        float k = scale(width);
        auto face = [&](S::Bind role, float x, float y, float radius) {
            button(role, x < 0 ? width + k * x : k * x, y + extra, radius * k, label(role));
        };
        // A central sightline stays clear even with the two hands active.
        // USE and GRIP can be held by opposite thumbs at the power box.
        face(S::Jump, -107, 610, 74);
        face(S::Grab, -263, 610, 67);
        face(S::Fire, -97, 461, 66);
        face(S::Dash, -250, 461, 59);
        face(S::Rocket, -97, 346, 56);
        face(S::Pulse, -237, 346, 53);
        face(S::Swap, -237, 247, 44);
        face(S::RightGun, -97, 247, 44);
        face(S::Board, 313, 464, 55);
        face(S::Dive, 312, 619, 55);
        face(S::TimeSlip, 205, 357, 54);
        face(S::Contracts, 78, 357, 49);
        button(S::Camera, extra ? width * .5f - 52 : width - 421, 132 - extra, 43, label(S::Camera));
        button(S::Pause, extra ? width * .5f + 52 : width - 318, 132 - extra, 43, label(S::Pause));
    }
    static bool visible(int role, const Game &g) {
        if (role == Settings::Contracts && (g.convoy.active || g.team.drill)) return false;
        if ((g.inCabin() || g.aboard()) && (role == Settings::Rocket || role == Settings::Pulse))
            return false;
        if (g.aboard() && (role == Settings::Board || role == Settings::Grab || role == Settings::Swap ||
                           role == Settings::RightGun || role == Settings::Dive ||
                           (role == Settings::Fire && g.flyingLift())))
            return false;
        if (g.rules.peaceful && (role == Settings::Swap || role == Settings::RightGun ||
                                 role == Settings::Pulse || (role == Settings::Board && !g.run.rotary && !g.atBox)))
            return false;
        if (role == Settings::Swap)
            return g.run.stage >= 3 || g.run.gun != Riveter;
        if (role == Settings::RightGun)
            return g.run.second != 0;
        return true;
    }
    int roleAt(vec2 pos, float w, const Game *g = nullptr) const {
        int result = pos.x < 275.f * scale(w) && pos.y > 408 + extra ? Move : Look;
        float best = 1.f;
        buttons(w, [&](int role, float x, float y, float radius, const std::string &) {
            if (g && !visible(role, *g))
                return;
            float score = glm::distance(pos, vec2(x, y)) / (radius + 9);
            if (score < best) {
                best = score;
                result = role;
            }
        });
        return result;
    }
    void draw(HUD &ui, const Theme &theme, const Game &g) const;
};
