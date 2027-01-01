// The selected slot already owns its first checkpoint. Keep the actual
// mission paused until departure. Practice borrows a separate Game.
bool skipWarmUp=false;
Mode afterOffer=Mode::Running;
bool fromMeeting=false;
void startOffer(bool mission, bool meeting=false) {
    fromMeeting=meeting;
    afterOffer=meeting ? mode : Mode::Running;
    auto &o=hud.offer;
    o={};
    o.mission=mission;
    o.show(TrainingOffer::Greeting);
    hud.school.open=false;
    world.opening=0;
    entryWipe=0;
    setMode(Mode::Running);
}
void departMission() {
    // Story launches already started their run and may have resumed at a shop.
    world.opening=afterOffer==Mode::Running ? 0 : -1;
    if(!fromMeeting && !hud.console.practice) telemetry.start(game);
    setMode(afterOffer);
}
void finishOffer(bool train) {
    const bool mission=hud.offer.mission;
    hud.offer={};
    world.opening=-1;
    if(!train && mission) { departMission(); return; }
    auto &s=hud.school;
    s.open=true;
    s.mission=mission;
    if(train) {
        s.guided=true;
        s.index=Lesson::Jump;
        schoolStart();
        entryWipe=.40f;
        sound.dash();
    } else setMode(Mode::Menu);
}
void offerNext() {
    auto &o=hud.offer;
    if(o.line==TrainingOffer::Luck) { finishOffer(false); return; }
    if(o.line==TrainingOffer::Count) { finishOffer(true); return; }
    // A player can advance the short "Follow me" line before the door
    // opens. Cut to the other side instead of starting the count mid-walk.
    if(o.line==TrainingOffer::Follow) o.walk=std::max(o.walk,3.55f);
    o.show(o.line+1);
    if(o.line==TrainingOffer::Follow) sound.floorCreak();
    if(o.line==TrainingOffer::Count) sound.grab();
}
void offerAction(int id) {
    using B=TrainingOffer;
    auto &o=hud.offer;
    if(!o.active() || o.line==B::Count) return;
    if(o.choice()) {
        if(id==OfferYes || id==OfferNo) o.show(id==OfferYes ? B::Accept : B::Refuse);
        return;
    }
    if(id==OfferSkip) {
        if(o.line<B::Answer) o.show(B::Answer);
        else if(o.line<B::Accept) finishOffer(false);
        else {
            // A skip preserves the three real seconds before taking control.
            o.walk=std::max(o.walk,3.55f);
            o.show(B::Count);
            sound.grab();
        }
    } else if(id==OfferNext) {
        if(o.visible()<std::strlen(o.page().words)) o.filled=true;
        else offerNext();
    }
}
void offerKey(SDL_Keycode k) {
    auto &o=hud.offer;
    const bool next=k==SDLK_SPACE || k==SDLK_RETURN || k==SDLK_KP_ENTER;
    const bool back=k==SDLK_ESCAPE || k==SDLK_BACKSPACE;
    if(k==SDLK_m) { act(Mute); return; }
    if(k==SDLK_F9) { togglePortrait(); return; }
    if(o.choice()) {
        if(k==SDLK_LEFT || k==SDLK_UP) o.yes=true;
        if(k==SDLK_RIGHT || k==SDLK_DOWN) o.yes=false;
        if(k==SDLK_y || (next && o.yes)) offerAction(OfferYes);
        else if(k==SDLK_n || back || next) offerAction(OfferNo);
    } else if(back || next) offerAction(back ? OfferSkip : OfferNext);
}
void offerPointer(float x,float y) {
    if(world.w<=0 || world.h<=0) return;
    hud.draw(game,world,mode,x,y,muted,displayedTime());
    offerAction(hud.hot);
}
void advanceOffer(float dt) {
    auto &o=hud.offer;
    o.age+=dt;
    if(o.choice()) return;
    o.elapsed+=dt;
    if(o.inRoom()) {
        const float was=o.walk;
        o.walk+=dt;
        for(float t : {.41f,.84f,1.26f,1.68f,2.1f,2.54f,3.01f})
            if(was<t && o.walk>=t) sound.step();
        if(o.line==TrainingOffer::Count) {
            if(int(o.elapsed)>int(o.countdown) && o.elapsed<3) sound.grab();
            o.countdown=o.elapsed;
        }
    }
    if(o.elapsed>=o.page().seconds) offerNext();
}
