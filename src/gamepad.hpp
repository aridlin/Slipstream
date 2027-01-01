#pragma once
#include <SDL.h>
#include "settings.hpp"

// SDL's first open controller owns the local seat. A host such as Rookfall
// may already own the subsystem, so balance only our own reference.
struct FlightPad {
    using C=Settings::Controller;
    SDL_GameController *handle=nullptr;
    SDL_JoystickID id=-1;
    bool started=false, focused=true, dragging=false, virtualOnly=false;
    std::array<bool,C::Unknown> buttons{}, lock{};
    std::array<float,SDL_CONTROLLER_AXIS_MAX> axes{};
    bool center[2]{};
    unsigned context=0;
    float repeat=0;
    C::Button direction=C::Unknown;
    void close() {
        if (handle) SDL_GameControllerClose(handle);
        handle=nullptr;
        id=-1;
        buttons={}; axes={}; lock={};
        dragging=false;
        direction=C::Unknown;
    }
    void stop() {
        close();
        if (started) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
        started=false;
    }
    static C::Button button(int b) {
        switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return C::A;
        case SDL_CONTROLLER_BUTTON_B: return C::B;
        case SDL_CONTROLLER_BUTTON_X: return C::X;
        case SDL_CONTROLLER_BUTTON_Y: return C::Y;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return C::LB;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return C::RB;
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: return C::LS;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return C::RS;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return C::Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return C::Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return C::Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return C::Right;
        case SDL_CONTROLLER_BUTTON_BACK: return C::View;
        case SDL_CONTROLLER_BUTTON_START: return C::Start;
        default: return C::Unknown;
        }
    }
    static C::Button trigger(int axis) {
        return axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT ? C::LT :
               axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? C::RT : C::Unknown;
    }
    void sync() {
        if (!handle) return;
        buttons={};
        for(int j=0;j<SDL_CONTROLLER_BUTTON_MAX;j++) {
            auto b=button(j);
            if(b!=C::Unknown) buttons[b]=SDL_GameControllerGetButton(handle,SDL_GameControllerButton(j));
        }
        for(int j=0;j<SDL_CONTROLLER_AXIS_MAX;j++) {
            axes[j]=SDL_GameControllerGetAxis(handle,SDL_GameControllerAxis(j))/32768.f;
            if(trigger(j)!=C::Unknown) buttons[trigger(j)]=axes[j]>.2f;
        }
        lock=buttons;
        center[0]=glm::length(vec2(axes[0],axes[1]))>.16f;
        center[1]=glm::length(vec2(axes[2],axes[3]))>.16f;
        dragging=false;
        direction=C::Unknown;
    }
    bool open(int device) {
        if (!started || handle || !SDL_IsGameController(device)) return false;
#if SDL_VERSION_ATLEAST(2,0,14) && !defined(__EMSCRIPTEN__)
        if (virtualOnly && !SDL_JoystickIsVirtual(device)) return false;
#endif
        handle=SDL_GameControllerOpen(device);
        if (!handle) return false;
        id=SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(handle));
        sync();
        return true;
    }
    void scan() {
        if (!started || handle) return;
        int n=SDL_NumJoysticks();
        for (int j=0;j<n && !handle;++j) open(j);
    }
    vec2 stick(int j,const C &config) const {
        if (!handle || !focused || center[j]) return {};
        vec2 v(axes[2*j],axes[2*j+1]);
        float n=glm::length(v), radius=config.dead*.01f;
        if(n<=radius) return {};
        float span=(min(n,1.f)-radius)/(1.f-radius);
        // Keep full turn speed but make small aim corrections easier.
        return v*((j?span*(.33f+.67f*span):span)/n);
    }
    bool held(C::Button b) const {
        return focused && b<C::Unknown && buttons[b] && !lock[b];
    }
};
