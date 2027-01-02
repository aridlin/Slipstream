ReplaySession review;

void reviewAudio(bool finishing = false) {
    const auto &v = hud.reel;
    sound.preview(review.tape, review.position, v.speeds[v.rate],
                  (v.playing || finishing) && !v.exporting && !review.scrubbing, hud.settings.master, hud.settings.effects, hud.settings.mix);
}

bool reviewAllowed() const {
    return hud.reel.available && !hud.room.active() && !hud.stunt.active() && !hud.settings.open &&
           !hud.atm.open && !hud.console.open && !hud.wires.open && hud.command.empty() &&
           ((mode==Mode::Paused && resume==Mode::Running) || mode==Mode::Lost ||
            (hud.trial.open && race.watch && !hud.trial.checking));
}
void reviewAction(int id) {
    auto &v=hud.reel;
    if (!v.open) {
        if (id!=ReelOpen || !reviewAllowed()) return;
        cancelReset();
        input={};
        hud.pad.clear();
        review.open(v,world.chase,hud.settings.verticalFov);
#ifdef SLIPSTREAM_LOCAL_MOVIE
        const char *dir=std::getenv("SLIPSTREAM_CLIP_DIR");
        v.canSave=dir && *dir;
#endif
        reviewAudio();
        return;
    }
    hud.hot=None;
#ifdef SLIPSTREAM_LOCAL_MOVIE
    if (v.exporting) {
        if (id==ReelExport || id==ReelClose) stopClip("SAVE CANCELLED");
        return;
    }
    if (id==ReelExport && v.canSave) {
        v.playing=false;
        reviewAudio();
        startClip();
        return;
    }
#endif
    v.message.clear();
    if (id==ReelClose) {
        v.open=false;
        hud.pad.clear();
        sound.endPreview();
        return;
    } else if (id==ReelPlay) {
        if (v.tick==v.last) review.seek(v,0);
        if (v.camera==2 && v.playing) review.lens=review.sample(v);
        v.playing=!v.playing;
    } else if (id==ReelView) {
        review.view(v,(v.camera+1)%4);
    } else if (id==ReelRate) {
        v.rate=(v.rate+1)%4;
    } else if (id==ReelHide) {
        v.clean=!v.clean;
    } else if (id==ReelKey) {
        v.playing=false;
        review.view(v,2);
        review.key(v);
    } else if (id==ReelPrev || id==ReelNext) {
        int to=id==ReelPrev?0:v.last;
        for(auto m:v.marks) {
            if (id==ReelPrev && m.tick<v.tick) to=m.tick;
            if (id==ReelNext && m.tick>v.tick) {to=m.tick;break;}
        }
        v.playing=false;
        review.seek(v,to);
    }
    reviewAudio();
}
void reviewKey(SDL_Keycode k) {
    auto &v=hud.reel;
    if (v.exporting && k!=SDLK_ESCAPE) return;
    switch(k) {
    case SDLK_x: reviewAction(ReelExport); break;
    case SDLK_ESCAPE: case SDLK_F8: reviewAction(ReelClose); break;
    case SDLK_SPACE: reviewAction(ReelPlay); break;
    case SDLK_h: reviewAction(ReelHide); break;
    case SDLK_v: reviewAction(ReelView); break;
    case SDLK_s: if(v.camera<2) reviewAction(ReelRate); break;
    case SDLK_TAB: reviewAction(ReelRate); break;
    case SDLK_k: reviewAction(ReelKey); break;
    case SDLK_LEFTBRACKET: reviewAction(ReelPrev); break;
    case SDLK_RIGHTBRACKET: reviewAction(ReelNext); break;
    case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: review.view(v,int(k-SDLK_1)); break;
    case SDLK_HOME: case SDLK_END: case SDLK_RIGHT: case SDLK_LEFT: case SDLK_COMMA: case SDLK_PERIOD:
        v.playing=false;
        review.seek(v,k==SDLK_HOME ? 0 : k==SDLK_END ? v.last :
            v.tick + (k==SDLK_LEFT?-144:k==SDLK_RIGHT?144:k==SDLK_COMMA?-1:1));
        reviewAudio();
        break;
    default:break;
    }
}
void reviewEvent(const SDL_Event &e) {
    auto &v=hud.reel;
    if (e.type==SDL_QUIT) running=false;
    if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        v.playing=false;
        review.dragging=review.scrubbing=false;
        reviewAudio();
    }
    if (e.type==SDL_KEYDOWN && (!e.key.repeat || e.key.keysym.sym==SDLK_LEFT ||
        e.key.keysym.sym==SDLK_RIGHT || e.key.keysym.sym==SDLK_COMMA || e.key.keysym.sym==SDLK_PERIOD))
        reviewKey(e.key.keysym.sym==SDLK_AC_BACK ? SDLK_ESCAPE : e.key.keysym.sym);
    if (!v.exporting && e.type==SDL_MOUSEWHEEL) review.lens.fov=clamp(review.lens.fov-3*e.wheel.y,28.f,110.f);
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    if (w<=0 || h<=0) return;
    const bool tap=e.type==SDL_FINGERDOWN;
    const bool down=tap || (e.type==SDL_MOUSEBUTTONDOWN && e.button.which!=SDL_TOUCH_MOUSEID &&
                            e.button.button==SDL_BUTTON_LEFT);
    const bool finger=tap || e.type==SDL_FINGERMOTION || e.type==SDL_FINGERUP;
    if (e.type==SDL_FINGERUP || e.type==SDL_MOUSEBUTTONUP) review.dragging=review.scrubbing=false;
    const bool move=e.type==SDL_FINGERMOTION || (e.type==SDL_MOUSEMOTION && e.motion.which!=SDL_TOUCH_MOUSEID);
    if (!down && !move) return;
    float x=finger?e.tfinger.x:float(down?e.button.x:e.motion.x)/w;
    float y=finger?e.tfinger.y:float(down?e.button.y:e.motion.y)/h;
    if (finger) hud.pad.cursor={x,y};
    if (down) {
        if (v.clean) {v.clean=false;return;}
        hud.draw(review.scene,world,mode,x,y,true,0);
        if (v.exporting) {
            if (hud.hot==ReelExport) reviewAction(ReelExport);
            return;
        }
        review.scrubbing=hud.hot==ReelSeek;
        review.dragging=hud.hot==None;
        if (!review.dragging && !review.scrubbing) {reviewAction(hud.hot);return;}
    }
    if (review.scrubbing) {
        v.playing=false;
        float span=min(hud.width-30,964.f)-42;
        review.seek(v,int(std::lround(sat(.5f+(x-.5f)*hud.width/span)*v.last)));
        reviewAudio();
    } else if (review.dragging && move) {
        if (v.camera<2) review.view(v,2);
        auto &l=review.lens;
        l.yaw-=5*(finger?e.tfinger.dx:float(e.motion.xrel)/w);
        l.pitch=clamp(l.pitch-3*(finger?e.tfinger.dy:float(e.motion.yrel)/h),-1.47f,1.47f);
    }
}
void reviewFrame(const std::string &save) {
    int w,h,x,y,ww,hh;
    SDL_GL_GetDrawableSize(window,&w,&h);
    SDL_GetWindowSize(window,&ww,&hh);
#ifdef SLIPSTREAM_QUEST
    if(vrFlight) vrFlight->canvas(w,h);
#endif
    if (w<=0 || h<=0 || ww<=0 || hh<=0) return;
#ifdef SLIPSTREAM_LOCAL_MOVIE
    if (hud.reel.exporting) movieFrame(w,h);
    else
#endif
        review.render(hud.reel,world,w,h);
    SDL_GetMouseState(&x,&y);
    auto point=hud.pad.enabled ? hud.pad.cursor : vec2(float(x)/ww,float(y)/hh);
    hud.draw(review.scene,world,mode,point.x,point.y,true,0);
    if (!save.empty()) world.screenshot(save);
#ifdef SLIPSTREAM_VR
    if(vrFlight) vrFlight->present(*this,w,h,false);
#endif
#ifdef SLIPSTREAM_QUEST
    if(!vrFlight)
#endif
    SDL_GL_SwapWindow(window);
}
