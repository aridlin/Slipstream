// Flight School owns a disposable simulation and a small set of personal bests.
std::string schoolFile;
std::unique_ptr<Game> beforeSchool;
bool schoolChase=false;
void readSchool() {
    std::ifstream in(savefile::path(schoolFile));
    if(in) hud.school.read(in);
}
void saveSchool() {
    auto &s=hud.school;
    s.saveError=schoolFile.empty() ? !testing : !savefile::write(schoolFile,s.encode());
}
void schoolStart() {
    auto &s=hud.school;
    if (!s.open) return;
    if (!beforeSchool) {
        schoolChase=world.chase;
        beforeSchool=std::make_unique<Game>(std::move(game));
    }
    s.flying=true;
    s.improved=false;
    s.drill.begin(game,s.index);
    notes=0;
    world.chase=schoolChase;
    setMode(Mode::Running);
}
void schoolAction(int id) {
    auto &s=hud.school;
    if(!s.open) {
        if(id==SchoolOpen && mode==Mode::Menu && !hud.trial.open && !hud.planner.open &&
           !hud.wardrobe.open && !hud.room.active() && !hud.settings.open && !hud.console.open &&
           !hud.console.practice && world.opening<0 && world.room<0 && !hud.stunt.active()) {
            s.open=true;
            hud.hot=None;
            hud.command.clear();
            cancelReset();
        }
        return;
    }
    if(id==SchoolBack) {
        if(!s.flying) { s.open=false; hud.hot=None; return; }
        game=std::move(*beforeSchool);
        beforeSchool.reset();
        world.chase=schoolChase;
        notes=0;
        s.guided=false;
        s.flying=false;
        if(s.mission) {
            s.open=s.mission=false;
            departMission();
        } else setMode(Mode::Menu);
        return;
    }
    if(id==SchoolBriefing && !s.flying) { startOffer(false); return; }
    if(id==SchoolHints) {
        s.hints=!s.hints;
        saveSchool();
    } else if(id>=SchoolFirst && id<=SchoolLast && !s.flying) {
        if(s.index==id-SchoolFirst) schoolStart();
        else s.index=id-SchoolFirst;
    } else if(id==SchoolRetry && s.flying) schoolStart();
    else if(id==SchoolGo) {
        if(s.flying && !s.graded()) {
            if(mode==Mode::Paused) setMode(Mode::Running);
            return;
        }
        if(s.earned()) {
            if(s.index==Lesson::Count-1) { schoolAction(SchoolBack); return; }
            ++s.index;
        }
        schoolStart();
    }
}
void schoolKey(SDL_Keycode k) {
    auto &s=hud.school;
    if(k==SDLK_F9) { togglePortrait(); return; }
    if(mode==Mode::Running) {
        if(k==SDLK_ESCAPE) setMode(Mode::Paused);
        else if(k==SDLK_h && hud.settings.match(k)<0) schoolAction(SchoolHints);
        else runKey(k);
        return;
    }
    if(k==SDLK_ESCAPE || k==SDLK_BACKSPACE) schoolAction(SchoolBack);
    else if(k==SDLK_RETURN || k==SDLK_KP_ENTER || k==SDLK_SPACE) schoolAction(SchoolGo);
    else if(k==SDLK_t && !s.flying) schoolAction(SchoolBriefing);
    else if(k==SDLK_h) schoolAction(SchoolHints);
    else if(s.flying) {
        if(k==SDLK_r || hud.settings.match(k)==Settings::Restart) schoolStart();
    } else {
        const int dir=(k==SDLK_DOWN || k==SDLK_s || k==SDLK_RIGHT)-(k==SDLK_UP || k==SDLK_w || k==SDLK_LEFT);
        s.index=(s.index+Lesson::Count+dir)%Lesson::Count;
        if(k>=SDLK_1 && k<SDLK_1+int(Lesson::Count)) s.index=k-SDLK_1;
    }
}
void gradeSchool() {
    auto &s=hud.school;
    if(!s.graded()) return;
    if(s.record() || s.saveError) saveSchool();
    sound.schoolResult(s.earned(),s.improved);
    setMode(Mode::Paused);
}
