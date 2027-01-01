// The menu game is held intact while racing. No profile, economy, room,
// leaderboard, rewind, console or contract interaction crosses the boundary.
struct TrialSession {
    std::unique_ptr<Game> before;
    Game rival;
    FlightCard run, target, pending, personal;
    std::vector<int> splits, candidate;
    int checked=0, peak=0;
    bool watch=false, oldChase=false, rematch=false;
} race;
std::string trialFile() const {
    return logPath.empty()?"":savefile::utf8(savefile::path(logPath).parent_path()/"ghost-race.slip");
}
void trialTarget() {
    auto &v=hud.trial;
    bool match=v.course==race.target.course;
    v.rivalTicks=match?int(race.target.inputs.size()):0;
    v.rivalPeak=match?race.target.peak:0;
}
void trialSetUp() {
    auto &v=hud.trial;
    if (race.before) {
        game=std::move(*race.before);
        race.before.reset();
        world.chase=race.oldChase;
    }
    race.run={};
    v.active=v.result=false;
    v.open=true;
    v.message.clear();
    v.ticks=v.peak=v.split=v.digits=0;
    rewind.reset();
    review.tape.window();
    notes=0;
    setMode(Mode::Menu);
    trialTarget();
}
void trialStart() {
    auto &v=hud.trial;
    if (!race.before) {
        race.before=std::make_unique<Game>(std::move(game));
        race.oldChase=world.chase;
    }
    v.open=v.result=v.best=false;
    v.active=true;
    v.ticks=v.peak=v.station=v.split=0;
    v.message.clear();
    race.run={};
    race.run.course=v.course;
    v.course.launch(game);
    trialTarget();
    if(v.rivalTicks) v.course.launch(race.rival);
    review.tape.window();
    rewind.reset();
    notes=0;
    setMode(Mode::Running);
}
void trialCancelCheck(std::string error) {
    auto &v=hud.trial;
    race.pending={};
    v.checking=false;
    v.message=std::move(error);
    review.clear(hud.reel);
    review.tape.window();
}
void trialCheck(FlightCard incoming,bool watch=false) {
    auto &v=hud.trial;
    v.message.clear();
    race.pending=std::move(incoming);
    race.watch=watch;
    race.rematch=false;
    race.checked=race.peak=0;
    race.candidate.clear();
    v.checking=true;
    race.pending.course.launch(race.rival);
    review.clear(hud.reel);
    if(watch) review.tape.window(race.pending.inputs.size());
}
// Validate the finish in bounded batches on a detached world. File fields
// can only describe controls and options. Nothing can assign a win or pose.
void trialValidate() {
    auto &v=hud.trial;
    auto &incoming=race.pending;
    Game &runner=race.rival;
    const int count=int(incoming.inputs.size());
    const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(6);
    for(int n=0;n<432 && race.checked<count;n++) {
        const auto &f=incoming.inputs[race.checked++];
        auto keys=f.apply(runner);
        if(race.watch) review.record(runner,keys,hud.reel);
        else runner.step(keys);
        while(int(race.candidate.size())<=runner.last) race.candidate.push_back(race.checked);
        race.peak=max(race.peak,runner.style.score());
        if (runner.dead || runner.won!=(race.checked==count)) {
            trialCancelCheck("REPLAY OUT OF SYNC");
            return;
        }
        if(!(n%16) && std::chrono::steady_clock::now()>until) break;
    }
    if (race.checked<count) {
        v.message="CHECKING FLIGHT   "+std::to_string(race.checked*100/count)+"%";
        return;
    }
    if(race.peak!=incoming.peak) {trialCancelCheck("STYLE OUT OF SYNC");return;}
    v.course=incoming.course;
    v.digits=0;
    race.target=std::move(incoming);
    race.splits=std::move(race.candidate);
    v.checking=false;
    trialTarget();
    if(race.rematch) {race.rematch=false;trialStart();return;}
    v.message=count?"GHOST READY":"COURSE READY";
    if (race.watch && count) {
        reviewAction(ReelOpen);
        if(!hud.reel.open) v.message="REPLAY UNAVAILABLE";
    }
}
bool trialRead(std::string_view text) {
    FlightCard card;
    if(!FlightCard::decode(text,card)) {
        hud.trial.message=text.starts_with("SLIP") && !text.starts_with(FlightCard::version)?
            "DIFFERENT GAME VERSION":"INVALID FLIGHT CODE";
        return false;
    }
    trialCheck(std::move(card));
    return true;
}
void trialLoad() {
    auto &v=hud.trial;
    if (!race.personal.inputs.empty()) {trialCheck(race.personal);return;}
    auto file=trialFile();
#ifdef __EMSCRIPTEN__
    if (!file.empty()) browserRestore(file.c_str());
#endif
    std::ifstream in(savefile::path(file),std::ios::binary|std::ios::ate);
    auto n=in.tellg();
    if(!in || n<1 || n>std::streamoff(FlightCard::maxText)) {v.message="NO SAVED RACE";return;}
    std::string text(size_t(n),' ');
    if(in.seekg(0).read(text.data(),n)) trialRead(text);
    else v.message="COULD NOT READ RACE";
}
void trialFinish() {
    auto &v=hud.trial;
    v.result=true;
    setMode(Mode::Paused);
    if (!game.won) return;
    auto &c=race.run;
    c.peak=v.peak;
    race.personal=c;
    const auto file=trialFile();
    v.best=!file.empty() && savefile::write(file,c.code());
    if(!v.best) v.message="COPY YOUR RUN TO KEEP IT";
}
// Save only into the explicit recording folder. Open exclusively so a
// repeated click can never overwrite another challenge.
void trialSave() {
#ifdef SLIPSTREAM_LOCAL_MOVIE
    auto &v=hud.trial;
    const auto *dir=std::getenv("SLIPSTREAM_CLIP_DIR");
    v.message="CHECK CLIP FOLDER";
    if(!dir || dir[0]!='/') return;
    int folder=::open(dir,O_DIRECTORY|O_RDONLY|O_CLOEXEC);
    if(folder<0) return;
    struct stat root{},home{},here{};
    struct statvfs space{};
    if(fstat(folder,&here) || stat("/",&root) || stat("/home",&home) ||
       here.st_dev==root.st_dev || here.st_dev==home.st_dev ||
       fstatvfs(folder,&space) || !space.f_frsize || space.f_bavail < (8ULL<<20)/space.f_frsize) {
        close(folder);return;
    }
    const auto &run=v.result && game.won?race.run:race.target;
    const auto text=run.code();
    const auto flight=1+run.course[TrialCourse::Flight];
    auto name="Flight-"+std::to_string(flight)+"-"+std::to_string(
        std::chrono::system_clock::now().time_since_epoch().count())+".slip";
    int fd=openat(folder,name.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd>=0) {
        bool ok=::write(fd,text.data(),text.size())==ssize_t(text.size());
        if(::close(fd)) ok=false;
        if(!ok) unlinkat(folder,name.c_str(),0);
        else v.message="SAVED TO CLIPS   /   FLIGHT "+std::to_string(flight);
    }
    ::close(folder);
#endif
}
void trialDrop(const std::string &name) {
    auto &v=hud.trial;
    if(v.checking || v.numberPad || mode!=Mode::Menu || hud.reel.open || world.opening>=0 ||
       world.room>=0 || world.ending>=0 || !name.ends_with(".slip")) return;
    if (!v.open) act(TrialOpen);
    if(!v.open) return;
    std::error_code ec;
    auto path=savefile::path(name);
    if(!std::filesystem::is_regular_file(path,ec)) {v.message="CHECK FLIGHT FILE";return;}
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto n=in.tellg();
    if(!in || n<1 || n>std::streamoff(FlightCard::maxText)) {v.message="INVALID FLIGHT FILE";return;}
    std::string text(size_t(n),' ');
    if(in.seekg(0).read(text.data(),n)) trialRead(text);
    else v.message="COULD NOT READ RACE";
}
void trialAction(int id) {
    auto &v=hud.trial;
    hud.hot=None;
    if (v.checking) {
        if(id==TrialBack) trialCancelCheck("CANCELLED");
        return;
    }
    v.message.clear();
    if (v.open && seedAction(v,id,v.course.option[TrialCourse::Seed])) {
        if(id==PlanAccept) trialTarget();
        return;
    }
    if (v.open && id==PlanSeedInput) {
        v.row=TrialCourse::Seed;
        v.digits=v.entered=0;
        v.numberPad=true;
        return;
    }
    if (id==TrialOpen) {
        if (mode!=Mode::Menu || hud.room.active() || hud.settings.open || hud.planner.open ||
            hud.console.open || hud.console.practice || !hud.command.empty()) return;
#ifdef SLIPSTREAM_LOCAL_MOVIE
        const char *dir=std::getenv("SLIPSTREAM_CLIP_DIR");
        v.files=dir && dir[0]=='/';
#endif
        if(!v.imported) {
            v.course.option[TrialCourse::Route]=game.difficulty;
            const auto p=hud.settings.rules.mode();
            v.course.turn(TrialCourse::Rules,(p==FlightRules::Custom?1:p==FlightRules::Peaceful?3:int(p))
                          -v.course[TrialCourse::Rules]);
            v.imported=true;
        }
        trialSetUp();
    } else if (id==TrialBack) {
        if(v.active) trialSetUp();
        else {v.open=false;review.clear(hud.reel);review.tape.window();}
    } else if(id==TrialCopy) {
        FlightCard setup;
        setup.course=v.course;
        auto code=(v.result && game.won?race.run:v.rivalTicks?race.target:setup).code();
#ifdef __EMSCRIPTEN__
        EM_ASM({ Module['showFlight'](UTF8ToString($0)); },code.c_str());
#else
        v.message=SDL_SetClipboardText(code.c_str())?"CLIPBOARD UNAVAILABLE":
            v.rivalTicks || (v.result && game.won)?"RUN COPIED":"COURSE COPIED";
#endif
    } else if(id==TrialSave && v.files && ((v.result && game.won) || v.rivalTicks)) {
        trialSave();
    } else if(id==TrialLaunch) {
        trialStart();
    } else if(v.active) {
        if(id==Play && !v.result) setMode(Mode::Running);
        else if(id==TrialRematch && v.result && game.won) {
            trialSetUpWithRun();
        }
    } else if(id==TrialRead) {
#ifdef __EMSCRIPTEN__
        EM_ASM({ Module['showFlight'](null); });
#else
        char *data=SDL_GetClipboardText();
        if (data) {trialRead(data);SDL_free(data);}
        else v.message="CLIPBOARD UNAVAILABLE";
#endif
    } else if(id==TrialMine) {
        trialLoad();
    } else if(id==TrialWatch && v.rivalTicks) {
        trialCheck(race.target,true);
    } else if(id==TrialRoll) {
        v.row=TrialCourse::Seed;
        v.digits=0;
        v.course.turn(v.row,1+int(seeds()%9999));
        trialTarget();
    } else if(id>=TrialMinus && id<=TrialLast) {
        v.row=(id-TrialMinus)/2;
        if (v.locked(v.row)) return;
        v.digits=0;
        v.course.turn(v.row,(id-TrialMinus)%2?1:-1);
        trialTarget();
    }
}
void trialSetUpWithRun() {
    auto card=std::move(race.run);
    trialSetUp();
    trialCheck(std::move(card));
    race.rematch=true;
}
bool trialKey(SDL_Keycode k) {
    auto &v=hud.trial;
    if(!v.open && !v.active) {
        if(k!=SDLK_v || mode!=Mode::Menu || hud.room.active() || hud.settings.open || hud.planner.open ||
           hud.console.open || hud.console.practice || !hud.command.empty()) return false;
        act(TrialOpen);
        return true;
    }
    if(v.checking) {
        if(k==SDLK_ESCAPE) act(TrialBack);
        return true;
    }
    if(v.active && mode==Mode::Running) {
        if (k==SDLK_ESCAPE) setMode(Mode::Paused);
        else runKey(k);
        return true;
    }
    if(v.open && seedKey(v,k)) return true;
    if(k==SDLK_ESCAPE) act(v.active && !v.result?Play:TrialBack);
    else if(k==SDLK_RETURN || k==SDLK_KP_ENTER) act(v.active && !v.result?Play:TrialLaunch);
    else if(k==SDLK_r) act(TrialLaunch);
    else if(k==SDLK_c) act(TrialCopy);
    else if(k==SDLK_s) act(TrialSave);
    else if(v.active) {
        if(k==SDLK_g) act(TrialRematch);
        else if(k==SDLK_b) act(TrialBack);
    } else if(k==SDLK_v) act(TrialRead);
    else if(k==SDLK_l) act(TrialMine);
    else if(k==SDLK_w) act(TrialWatch);
    else if(k==SDLK_n) act(TrialRoll);
    else if(k==SDLK_UP || k==SDLK_DOWN) {
        do v.row=(v.row+(k==SDLK_UP?5:1))%6; while(v.locked(v.row));
        v.digits=0;
    } else if(k==SDLK_LEFT || k==SDLK_RIGHT) act(TrialMinus+v.row*2+(k==SDLK_RIGHT));
    else if(k>=SDLK_0 && k<=SDLK_9) {
        auto &seed=v.course.option[TrialCourse::Seed];
        if(v.row!=TrialCourse::Seed || !v.digits || v.digits==4) {seed=0;v.digits=0;}
        v.row=TrialCourse::Seed;
        seed=seed*10+k-SDLK_0;
        ++v.digits;
        trialTarget();
    }
    return true;
}
bool trialCapture() {
    auto &v=hud.trial;
    if(!v.ticks && abs(input.x)+abs(input.f)<=.05f && !input.jump && !input.dash && !input.rocket &&
       !input.fire && !input.altFire && !input.pulse && !input.board) return false;
    race.run.inputs.emplace_back(game,input);
    if(v.ticks<v.rivalTicks) race.rival.step(race.target.inputs[v.ticks].apply(race.rival));
    ++v.ticks;
    return true;
}
void trialProgress() {
    auto &v=hud.trial;
    v.peak=max(v.peak,game.style.score());
    if(v.rivalTicks && game.last>0 && game.last<int(race.splits.size()) && game.last>v.station) {
        v.station=game.last;
        v.split=v.ticks-race.splits[game.last];
    }
    if(game.won || game.dead || v.ticks>=int(FlightCard::maxTicks)) trialFinish();
}
