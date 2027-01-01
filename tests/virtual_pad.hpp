#pragma once
#include <cassert>
using C=Settings::Controller;
using S=Settings;
struct VirtualPad {
    App &a;
    int index=-1;
    SDL_Joystick *js=nullptr;
    void pump() {
        SDL_GameControllerUpdate();
        a.events();
        a.events();
    }
    void attach() {
        index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,SDL_CONTROLLER_BUTTON_MAX,0);
        assert(index>=0);
        js=SDL_JoystickOpen(index);
        assert(js);
        assert(!SDL_JoystickSetVirtualAxis(js,4,-32768) && !SDL_JoystickSetVirtualAxis(js,5,-32768));
        pump();
        assert(a.flightPad.handle && a.flightPad.id==SDL_JoystickInstanceID(js));
    }
    void remove() {
        SDL_JoystickClose(js);
        assert(!SDL_JoystickDetachVirtual(index));
        pump();
        assert(!a.hud.controller.attached && !a.flightPad.handle);
    }
    void axis(int which,float v) {
        assert(!SDL_JoystickSetVirtualAxis(js,which,Sint16(v*32767)));
        pump();
    }
    void edge(C::Button b,bool on) {
        if(b==C::LT || b==C::RT) {axis(b==C::LT?4:5,on?1:-1);return;}
        for(int i=0;i<SDL_CONTROLLER_BUTTON_MAX;i++) if(FlightPad::button(i)==b) {
            assert(!SDL_JoystickSetVirtualButton(js,i,on));
            pump();
            return;
        }
        assert(false);
    }
    void tick(float dt=.016f) {pump();a.advance(dt);}
    void tap(C::Button b) {edge(b,true);edge(b,false);tick();}
    void focus(bool gain) {
        SDL_Event e{};
        e.type=SDL_WINDOWEVENT;
        e.window.event=gain?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
        assert(SDL_PushEvent(&e)==1);
        pump();
    }
    void point(vec2 target) {
        // Move only through the analog stick. The test controller steers the
        // live cursor toward a rectangle as a player would.
        auto &nav=a.hud.controller;
        for(int i=0;i<200;i++) {
            vec2 d=(target-(nav.pointer?nav.pos:vec2(.5f)))*vec2(a.world.w,a.world.h);
            if(nav.pointer && glm::length(d)<2.f) break;
            vec2 stick=glm::length(d)<1?vec2(.2f,0):glm::normalize(d)*min(.98f,.19f+glm::length(d)/20.f);
            axis(0,stick.x);axis(1,stick.y);
            tick(.008f);
        }
        axis(0,0);axis(1,0);tick();
        assert(glm::distance(target,nav.pos)<.008f);
    }
    void go(Action id) {
        a.frame();
        for(auto t:a.hud.controller.targets) if(t.id==id) {
            point(t.center);
            a.frame();
            assert(a.hud.hot==id);
            tap(C::A);
            return;
        }
        std::cerr<<"missing button "<<int(id)<<"\n";
        assert(false);
    }
};
