FlightPad flightPad;
using PadKey=Settings::Controller;
bool padFlight() const {
    return mode==Mode::Running && !hud.wires.open && !hud.atm.open && !hud.console.open &&
           !hud.room.overlay() && !hud.reel.open && world.opening<0 && world.ending<0;
}
bool padHeld(Settings::Bind key) const {
    return flightPad.handle && flightPad.held(hud.settings.controller.button(key));
}
void startPad() {
    #ifdef SLIPSTREAM_QUEST
    flightPad.virtualOnly=true;
#else
    flightPad.virtualOnly=testing;
#endif
    if (!flightPad.started) flightPad.started=SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)==0;
    flightPad.scan();
    hud.controller.attached=flightPad.handle!=nullptr;
}
void releasePad(bool removed) {
    auto &nav=hud.controller;
    if (nav.active) {
        input={};
        cancelReset();
        review.scrubbing=review.dragging=false;
        hud.settings.dragging=Settings::Idle;
        hud.wires.lead=-1;
        if (removed && mode==Mode::Running && !hud.wires.open && !hud.room.active() && world.opening<0)
            setMode(Mode::Paused);
    }
    if (nav.open) saveTheme();
    if (!testing && nav.active && (mode!=Mode::Running || hud.wires.open || hud.offer.active())) SDL_ShowCursor(SDL_ENABLE);
    nav={};
    if (removed) {
        flightPad.close();
        flightPad.scan();
    } else flightPad.sync();
    nav.attached=flightPad.handle!=nullptr;
}
void takePad() {
    auto &nav=hud.controller;
    if (!hud.pad.count && !hud.pad.pressing) hud.pad.enabled=false;
    if (!testing && !nav.active) SDL_ShowCursor(SDL_DISABLE);
    nav.active=true;
}
void padContext() {
    auto &nav=hud.controller;
    const unsigned scope=1+int(mode)+16*(hud.offer.active() ? (hud.offer.choice()?35:34) : hud.slots.open ? (hud.slots.confirm?33:32) : hud.school.open ? 31 : hud.reel.open ? 1 : hud.wardrobe.open ? 2 : hud.planner.numberPad || hud.trial.numberPad ? 3 :
        hud.planner.open ? 4 : hud.trial.open || (hud.trial.active && mode==Mode::Paused) ? 5 :
        hud.settings.open ? 6 : hud.console.open ? 7 : hud.wires.open ? 8 : hud.atm.open ? 9 :
        hud.room.overlay() ? 10+int(hud.room.state) : world.opening>=0 || world.ending>=0 ? 30 : 0);
    if(scope==flightPad.context) return;
    flightPad.context=scope;
    flightPad.direction=PadKey::Unknown;
    flightPad.dragging=false;
    flightPad.lock=flightPad.buttons;
    nav.pointer=false;
    nav.targets.clear();
}
void padSetup(PadKey::Button b) {
    using C=PadKey;
    auto &nav=hud.controller;
    auto &cfg=hud.settings.controller;
    if (b==C::View || b==C::Start || (!nav.waiting && b==C::B)) {
        if (!nav.waiting) {
            nav.open=false;
            saveTheme();
        }
        nav.waiting=false;
    } else if (nav.waiting && b<C::Slots) {
        for (int j=0;j<C::Slots;j++) if (cfg.key[j]==b) {
            std::swap(cfg.key[j],cfg.key[nav.row]);
            break;
        }
        nav.waiting=false;
    } else if (b==C::Down || b==C::Up) {
        constexpr int count=C::Slots+3;
        nav.row=(nav.row+(b==C::Down?1:count-1))%count;
    } else if (b==C::A && nav.row<C::Slots) {
        flightPad.direction=C::Unknown;
        nav.waiting=true;
    }
    else if (b==C::Left || b==C::Right || b==C::A) {
        int d=b==C::Left?-1:1;
        if(nav.row==C::Slots) cfg.dead=std::clamp(cfg.dead+d,5,40);
        if(nav.row==C::Slots+1) cfg.speed=std::clamp(cfg.speed+5*d,30,200);
        if(nav.row==C::Slots+2) cfg.invert=!cfg.invert;
    }
}
void padNavigate(PadKey::Button b) {
    using C=PadKey;
    auto &nav=hud.controller;
    if (nav.open) { padSetup(b); return; }
    int x=(b==C::Right)-(b==C::Left), y=(b==C::Down)-(b==C::Up);
    SDL_Keycode key=x ? (x>0?SDLK_RIGHT:SDLK_LEFT) : (y>0?SDLK_DOWN:SDLK_UP);
    if(hud.reel.open) {
        reviewKey(x?key:y<0?SDLK_LEFTBRACKET:SDLK_RIGHTBRACKET);
        return;
    }
    if(hud.slots.open || hud.school.open || hud.settings.open || hud.wardrobe.open || (hud.planner.open && !hud.planner.numberPad) ||
       (hud.trial.open && !hud.trial.numberPad && !hud.trial.active)) {
        nav.pointer=false;
        keydown(key);
        return;
    }
    if(hud.wires.open) {
        auto layout=hud.layout(world.w,world.h,mode);
        int row=nav.pointer ? int(std::lround((layout.at(nav.pos.x,nav.pos.y).y-286)/88)) : 0;
        row=std::clamp(row+y,0,3);
        bool right=x ? x>0 : nav.pointer && nav.pos.x>.5f;
        nav.pos={.5f+(right?211.f:-211.f)/layout.width,(286+88*row+layout.extra)/(810+2*layout.extra)};
        nav.pointer=true;
        return;
    }
    // Hit rectangles come from the rendered layout, including tall screens
    // and both transformed columns in the supplies and repair shops.
    vec2 scale{hud.width,810.f+2*hud.extra};
    vec2 origin=nav.pos;
    const int primary=hud.room.state==RoomView::Lobby?HostRace:
        mode==Mode::Menu?(hud.hasSave?ContinueRun:Play):mode==Mode::Paused?Play:
        mode==Mode::Lost?Retry:Depart;
    if(!nav.pointer) {
        origin=vec2(.5f);
        for(auto t:nav.targets) if(t.id==primary) {origin=t.center;break;}
    }
    float best=1e12f;
    for(auto t:nav.targets) {
        auto delta=(t.center-origin)*scale;
        float along=delta.x*x+delta.y*y;
        float across=abs(delta.x*y-delta.y*x);
        if(along<3 || t.center.x<0 || t.center.x>1 || t.center.y<0 || t.center.y>1) continue;
        float d=along+across*2+across*across/max(12.f,along);
        if(d<best) {
            nav.pos=t.center;
            best=d;
        }
    }
    if(best==1e12f && !nav.pointer) nav.pos=origin;
    nav.pointer=true;
}
void padMouse(SDL_Event &e,bool down) {
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    auto point=hud.controller.pos;
    e={}; e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
    e.button.button=SDL_BUTTON_LEFT;
    e.button.x=int(point.x*w);
    e.button.y=int(point.y*h);
    flightPad.dragging=down;
}
// Translate local events in place. Never post synthetic input to the SDL
// queue shared with other windows or with the Rookfall launcher.
bool padButton(SDL_Event &e,PadKey::Button b,bool down) {
    using C=PadKey;
    auto &pad=flightPad;
    auto &nav=hud.controller;
    if(b==C::Unknown || pad.buttons[b]==down) return true;
    pad.buttons[b]=down;
    if(!down) {
        pad.lock[b]=false;
        if(pad.direction==b) pad.direction=C::Unknown;
        if(b==C::A && pad.dragging) {padMouse(e,false);return false;}
        if(hud.settings.controller.action(b)==Settings::Restart && !resetPointer)
            cancelReset();
        return true;
    }
    if(!pad.focused || pad.lock[b]) return true;
    takePad();
    if(nav.open && nav.waiting) {padSetup(b);return true;}
    if(padFlight()) {
        auto &cfg=hud.settings.controller;
        if(b==C::Start) keydown(SDLK_ESCAPE);
        else if(pad.held(C::View) && hud.room.coop && (b==C::Left || b==C::Right)) {
            pad.lock[b]=true;
            if(!hud.room.peerDown && !game.dead) passItem(b==C::Left);
        } else if(!rewind.active && b<C::Slots) {
            int role=cfg.action(b);
            if(role==Settings::Camera && hud.room.coop && hud.room.peerDown) roomAction(RoomRevive);
            else if(role>=0) runKey(hud.settings.keys[role]);
        }
        return true;
    }
    if(hud.offer.active()) {
        if(b==C::B || b==C::Start) offerKey(SDLK_ESCAPE);
        else if(b==C::A) offerKey(SDLK_RETURN);
        else if(b==C::Left || b==C::Up) offerKey(SDLK_LEFT);
        else if(b==C::Right || b==C::Down) offerKey(SDLK_RIGHT);
        return true;
    }
    if(world.opening>=0 || world.ending>=0) {
        if(b==C::A || b==C::Start || b==C::B) keydown(SDLK_SPACE);
        return true;
    }
    if(b>=C::Up && b<=C::Right) {
        if(!hud.settings.pending()) {
            pad.direction=b;
            pad.repeat=.34f;
            padNavigate(b);
        }
        return true;
    }
    if(nav.open) {padSetup(b);return true;}
    if(hud.reel.open) {
        if(b==C::A || b==C::Start) reviewKey(SDLK_SPACE);
        if(b==C::B) reviewKey(SDLK_ESCAPE);
        if(b==C::X) reviewKey(SDLK_k);
        if(b==C::Y) reviewKey(SDLK_v);
        if(b==C::View) reviewKey(SDLK_h);
        if(b==C::LB) reviewKey(SDLK_TAB);
        if(b==C::RB) reviewKey(SDLK_x);
        return true;
    }
    if(hud.console.open) {
        if(b==C::B) consoleKey(SDLK_ESCAPE);
        if(b==C::Start) consoleKey(SDLK_RETURN);
        if(b==C::X) consoleKey(SDLK_BACKSPACE);
        if(b==C::A && nav.pointer) {
            auto p=hud.layout(world.w,world.h,mode).at(nav.pos.x,nav.pos.y);
            int k=hud.console.at(p/3.f);
            if(k>=0) consoleKey(k);
        }
        return true;
    }
    // A always cancels confirmation, even with the stick over Replace.
    if(b==C::A && nav.pointer && !(hud.slots.open && hud.slots.confirm)) {
        padMouse(e,true);
        return false;
    }
    if(hud.atm.open) {
        SDL_Keycode key=b==C::B?SDLK_ESCAPE:b==C::X?SDLK_BACKSPACE:b==C::Y?SDLK_p:
                       b==C::LB?SDLK_LEFT:b==C::RB?SDLK_RIGHT:b==C::Start?SDLK_RETURN:SDLK_UNKNOWN;
        if(key==SDLK_UNKNOWN) return true;
        e={};e.type=SDL_KEYDOWN;e.key.keysym.sym=key;
        return false;
    }
    if(hud.wires.open) {
        if(b==C::B || b==C::Start) keydown(SDLK_ESCAPE);
        return true;
    }
    if(hud.settings.open) {
        if(b==C::B) keydown(SDLK_ESCAPE);
        else if(!hud.settings.pending()) {
            if(b==C::RB) keydown(SDLK_TAB);
            if(b==C::LB) keydown(SDLK_PAGEDOWN);
            if(b==C::Start) keydown(SDLK_RETURN);
        } else if(b==C::A && (hud.settings.conflict>=0 || hud.settings.resetting)) keydown(SDLK_RETURN);
        return true;
    }
    if(hud.slots.open) {
        if(b==C::A || b==C::Start) slotKey(SDLK_RETURN);
        if(b==C::B) slotKey(SDLK_ESCAPE);
        if(b==C::Y) slotKey(SDLK_y);
        return true;
    }
    if(hud.school.open) {
        if(b==C::A || b==C::Start) schoolAction(SchoolGo);
        if(b==C::B) schoolAction(SchoolBack);
        if(b==C::Y) schoolAction(SchoolHints);
        if(b==C::X) schoolAction(hud.school.flying ? SchoolRetry : SchoolBriefing);
        return true;
    }
    bool title=mode==Mode::Menu && !hud.wardrobe.open && !hud.planner.open && !hud.trial.open &&
               !hud.room.active() && hud.command.empty();
    if (b==C::View && (title || (mode==Mode::Paused && !hud.room.active() && !hud.trial.active && !hud.stunt.active()))) {
        nav.open=true;
        nav.pointer=false;
        cancelReset();
    } else if(b==C::B) {
        if(!title) keydown(SDLK_ESCAPE);
    } else if(b==C::Start || b==C::A) {
        if(hud.room.state==RoomView::Lobby) roomAction(HostRace);
        else keydown(SDLK_RETURN);
    } else if(hud.wardrobe.open) {
        if(b==C::X) act(SuitPose);
    } else if(hud.trial.numberPad || hud.planner.numberPad || hud.room.state==RoomView::Join) {
        if(b==C::X) keydown(SDLK_BACKSPACE);
    } else if (hud.trial.open || (hud.trial.active && mode==Mode::Paused)) {
        if(b==C::X) keydown(hud.trial.active?SDLK_r:SDLK_w);
        if(b==C::Y) keydown(hud.trial.active?SDLK_g:SDLK_l);
        if(b==C::LB) keydown(SDLK_c);
        if(b==C::RB) keydown(hud.trial.active?SDLK_s:SDLK_v);
        if(b==C::View) keydown(SDLK_F8);
    } else if(hud.planner.open) {
        if(b==C::LB || b==C::RB) keydown(SDLK_TAB);
        if(b==C::X) keydown(SDLK_n);
        if(b==C::Y) keydown(SDLK_r);
    } else if(hud.room.overlay()) {
        if(hud.room.state==RoomView::Lobby) {
            if(b==C::X) roomAction(HostCoop);
            if(b==C::Y) roomAction(HostSprint);
            if(b==C::RB) roomAction(JoinRoom);
        }
    } else if(title) {
        if(b==C::LB) keydown(SDLK_LEFT);
        if(b==C::RB) keydown(SDLK_RIGHT);
        if(b==C::X) keydown(SDLK_v);
        if(b==C::Y) keydown(SDLK_u);
        if(b==C::LS) keydown(SDLK_F1);
        if(b==C::RS) keydown(SDLK_i);
    } else if(mode==Mode::Shop || mode==Mode::Supplies) {
        if(b==C::X) act(OpenBank);
        if(b==C::Y && mode==Mode::Shop) act(Shuffle);
    } else if(mode==Mode::Paused) {
        if(b==C::X && reviewAllowed()) keydown(SDLK_F8);
        if(b==C::Y && !hud.room.active()) keydown(SDLK_F1);
    }
    return true;
}
bool padEvent(SDL_Event &e) {
    using C=PadKey;
    auto &p=flightPad;
    auto &nav=hud.controller;
    if(!p.started) return false;
    if(e.type==SDL_CONTROLLERDEVICEADDED) {
        p.open(e.cdevice.which);
        nav.attached=p.handle!=nullptr;
        return true;
    }
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) p.focused=false;
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) p.focused=true;
    if(!p.handle) return false;
    padContext();
    if(e.type==SDL_CONTROLLERDEVICEREMOVED && e.cdevice.which==p.id) {
        releasePad(true);
        return true;
    }
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        releasePad(false);
    }
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) {
        p.sync();
    }
    if(e.type==SDL_CONTROLLERBUTTONDOWN || e.type==SDL_CONTROLLERBUTTONUP) {
        if(e.cbutton.which!=p.id) return true;
        return padButton(e,p.button(e.cbutton.button),e.type==SDL_CONTROLLERBUTTONDOWN);
    }
    if(e.type==SDL_CONTROLLERAXISMOTION && e.caxis.which==p.id) {
        int a=e.caxis.axis;
        if(a>=SDL_CONTROLLER_AXIS_MAX) return true;
        float value=p.axes[a]=e.caxis.value/32768.f;
        auto button=p.trigger(a);
        if(button!=C::Unknown)
            return padButton(e,button,value>(p.buttons[button]?.22f:.42f));
        int j=a/2;
        if(glm::length(vec2(p.axes[2*j],p.axes[2*j+1]))<=hud.settings.controller.dead*.01f)
            p.center[j]=false;
        return true;
    }
    if(e.type==SDL_KEYDOWN || e.type==SDL_MOUSEBUTTONDOWN || e.type==SDL_FINGERDOWN ||
       (e.type==SDL_MOUSEMOTION && (e.motion.xrel || e.motion.yrel) && !nav.open)) {
        if(nav.open && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE) {
            padSetup(C::View);
            return true;
        }
        if(nav.open) saveTheme();
        if (!testing && nav.active && (mode!=Mode::Running || hud.wires.open || hud.offer.active())) SDL_ShowCursor(SDL_ENABLE);
        nav.active=nav.pointer=nav.waiting=nav.open=false;
        p.direction=C::Unknown;
    }
    return false;
}
void padTick(float dt) {
    using C=PadKey;
    auto &p=flightPad;
    auto &nav=hud.controller;
    if(!p.handle || !p.focused) return;
    padContext();
    if(!SDL_GameControllerGetAttached(p.handle)) {releasePad(true);return;}
    dt=clamp(dt,0.f,.08f);
    if(p.direction!=C::Unknown && p.held(p.direction) && (p.repeat-=dt)<=0) {
        p.repeat=.105f;
        padNavigate(p.direction);
    }
    auto &cfg=hud.settings.controller;
    auto move=p.stick(0,cfg);
    auto look=p.stick(1,cfg);
    if (move!=vec2(0) || look!=vec2(0)) takePad();
    if(nav.open || world.opening>=0 || world.ending>=0) return;
    float speed=cfg.speed*.01f;
    if(cfg.invert) look.y=-look.y;
    if(padFlight()) {
        if(!rewind.active && !game.dead && hud.command.empty()) {
            game.yaw-=dt*speed*4.9f*look.x;
            game.pitch=clamp(game.pitch-dt*speed*3.1f*look.y,-1.47f,1.37f);
        }
        return;
    }
    if(hud.reel.open) {
        auto &v=hud.reel;
        auto &lens=review.lens;
        if(!v.exporting) {
            float lift=float(p.held(C::RT))-float(p.held(C::LT));
            if(v.camera==3) lens.eye+=dt*mat3(Y(lens.yaw))*vec3(move.x,lift,move.y)*10.f;
            if(v.camera==2) lens.length=clamp(lens.length+dt*move.y*10.f,1.6f,55.f);
            if(v.camera>=2) {
                lens.yaw-=dt*look.x*2.7f*speed;
                lens.pitch=clamp(lens.pitch-dt*look.y*2.2f*speed,-1.47f,1.47f);
            }
            if(v.camera!=3) lens.fov=clamp(lens.fov-dt*lift*42.f,28.f,110.f);
        }
        return;
    }
    if (move==vec2(0)) return;
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    if(w<=0 || h<=0) return;
    if(!nav.pointer) nav.pos={.5f,.5f};
    nav.pointer=true;
    const auto distance=move*dt*(.25f+1.02f*glm::length(move))*float(min(w,h));
    nav.pos=glm::clamp(nav.pos+distance/vec2(w,h),vec2(.002f),vec2(.998f));
    if(p.dragging && hud.settings.open) {
        SDL_Event e{};
        e.type=SDL_MOUSEMOTION;
        e.motion.x=nav.pos.x*w;
        e.motion.y=nav.pos.y*h;
        e.motion.state=SDL_BUTTON_LMASK;
        settingsEvent(e);
    }
}
