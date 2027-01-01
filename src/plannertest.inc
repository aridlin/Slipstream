// Exercise real bindings, touch, rewinds, isolated record writing and restart.
void verifyPlanner() {
    using P = EndlessPlan;
    auto require = [](bool ok, const char *why) {
        if (!ok) throw std::runtime_error(why);
    };
    require(testing && !inheritedDisplay, "Planner test needs an isolated profile");
    auto dir = savefile::path("work/plan-" + std::to_string(savefile::processId()));
    require(std::filesystem::create_directories(dir), "Isolate records");
    logPath = savefile::utf8(dir / "beacon.txt");
    scorePath = savefile::utf8(dir / "times.txt");
    themePath = savefile::utf8(dir / "theme.txt");
    loadCheckpoint();
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    frame("work/setup-title.png");
    act(Play);
    const auto saved = savedRun.encode();
    act(Home);
    frame("work/setup-saved.png");
    auto press = [&](std::initializer_list<SDL_Keycode> keys) {
        for (auto k : keys) keydown(k);
    };
    press({SDLK_u, SDLK_2, SDLK_0, SDLK_2, SDLK_7, SDLK_DOWN, SDLK_RIGHT, SDLK_RIGHT, SDLK_RIGHT,
           SDLK_DOWN, SDLK_LEFT, SDLK_DOWN, SDLK_RIGHT, SDLK_DOWN, SDLK_RIGHT, SDLK_DOWN, SDLK_RIGHT});
    require(hud.planner.open && hud.planner.draft[P::Seed] == 2027, "Seed digits");
    frame("work/setup-course.png");
    press({SDLK_TAB, SDLK_RIGHT, SDLK_DOWN, SDLK_RIGHT, SDLK_DOWN, SDLK_RIGHT, SDLK_DOWN,
           SDLK_RIGHT, SDLK_DOWN, SDLK_RIGHT});
    frame("work/setup-pilot.png");
    keydown(SDLK_RETURN);
    const auto p = hud.settings.endless;
    auto &c = game.convoy;
    require(c.custom && !c.day && !c.ranked && c.plan == p && !hud.planner.open &&
            p[P::Turns] == 3 && p[P::Sky] == 3 && p[P::Gaps] == 1 && p[P::Motion] == 1 &&
            p[P::Supplies] == 1 && game.weather == Weather::Valley &&
            game.weapon == Shotgun && game.rigActive(SlipCoil) && game.fleet[4].supply &&
            game.rules.mode() == FlightRules::Assist && game.run.lives == 1, "Custom flight launch");
    auto seed = game.seed;
    Settings check;
    std::ostringstream settingsText;
    hud.settings.write(settingsText);
    std::istringstream restore(settingsText.str());
    check.read(restore);
    require(check.endless == p && check.rules == FlightRules{}, "Independent planner persistence");
    std::string old = settingsText.str().substr(0,settingsText.str().find("ENDLESS1"));
    for (auto tail : {"", "ENDLESS1 1 4", "ENDLESS1 2 3 2 0 0 0 0 0 -99 0 0 0"}) {
        std::istringstream broken(old + tail);
        check.read(broken);
        require(check.endless == P{} && check.rules == FlightRules{}, "Invalid or legacy entry");
    }
    auto run = [&](int steps) {
        for (int j=0; j<steps; ++j) { input.f=1; physics(); }
    };
    auto fall = [&]() { game.floor=-1; game.p.y=-110; physics(); };
    run(124);
    frame("work/setup-flight.png");
    fall();
    require(rewind.active && !game.dead && !distanceRun.finished && !game.run.lives, "Last custom rewind");
    rewind.advance(game,3);
    require(!game.run.lives && game.run.rewindLimit==1 && savedRun.encode()==saved, "Campaign charge touched");
    run(102);
    fall();
    require(!rewind.active && game.dead && distanceRun.finished && !c.writeFailed && c.personal>0, "Custom result");
    for (int i=0;i<80 && mode==Mode::Running;++i) physics();
    require(mode==Mode::Lost, "Retry UI");
    act(Retry);
    require(game.seed==seed && c.custom && c.plan==p && c.personal>0 && game.run.lives==1 &&
            distanceRun.best.size()>1, "Retry or ghost lost");
    act(Home);
    press({SDLK_u, SDLK_7, SDLK_RETURN});
    require(game.seed!=seed && c.personal==0 && distanceRun.best.empty(), "Ghost leaked across seeds");
    act(Home);
    press({SDLK_u, SDLK_r, SDLK_TAB, SDLK_UP, SDLK_UP, SDLK_LEFT, SDLK_RETURN});
    require(c.infinite() && !game.rules.peaceful && game.weapon, "Infinite custom combat");
    for (int i = 0; i < 7; ++i) {
        run(22); fall();
        require(rewind.active && !distanceRun.finished && !game.dead, "Repeated custom rewind");
        rewind.advance(game,3);
        require(!game.run.lives && !game.run.rewindLimit, "Infinite rewind count");
    }
    act(Home);
    auto lastPlan=hud.settings.endless;
    press({SDLK_u, SDLK_r, SDLK_ESCAPE, SDLK_e});
    require(!c.custom && !c.day && game.rules==FlightRules{} && !game.run.lives &&
            !c.infinite() && c.plan==P{} && hud.settings.endless==lastPlan, "Classic or cancel");
    act(Home);
    keydown(SDLK_d);
    require(!c.custom && c.day && !c.infinite() && c.plan==P{}, "Daily contamination");
    act(Home);
    hud.pad.enabled=true;
    keydown(SDLK_F9);
    frame("work/setup-vertical.png");
    auto tap = [&](float x,float y) {
        SDL_Event finger{};
        finger.tfinger.fingerId = 123;
        finger.tfinger.x=x; finger.tfinger.y=y;
        for (auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
            finger.type=type;
            touchEvent(finger);
        }
    };
    tap(.295f,.858f);
    require(hud.planner.open,"Touch settings");
    frame("work/setup-tall-course.png");
    auto click = [&](int action) {
        auto dims = hud.layout(world.w,world.h,mode);
        for (float y=4-dims.extra; y<810+dims.extra; y+=26)
            for (float x=8; x<dims.width; x+=26) {
                const float u=x/dims.width,v=(y+dims.extra)/(810+2*dims.extra);
                hud.draw(game,world,mode,u,v,muted,0);
                if (hud.hot==action) { tap(u,v);return; }
            }
        throw std::runtime_error("Touch target missing");
    };
    click(PlanReset); click(PlanSeedInput);
    click(PlanDigit0); click(PlanDigit0+8); click(PlanDigit0+9); click(PlanErase);
    click(PlanDigit0+8); click(PlanDigit0+8);
    frame("work/setup-number.png");
    click(PlanAccept);
    require(!hud.planner.numberPad && hud.planner.draft.seedLabel()=="0888","Touch seed entry");
    click(PlanSeedInput); click(PlanDigit0+3); click(PlanBack);
    require(hud.planner.open && hud.planner.draft.seedLabel()=="0888","Touch seed cancellation");
    click(PlanPilot);click(PlanMinus);
    require(hud.planner.draft.rules(hud.settings.rules).peaceful,"Peaceful selection");
    click(PlanMinus+10);
    frame("work/setup-tall-film.png");
    click(PlanFly);
    require(c.custom && c.plan[P::Seed]==888 && game.rules.peaceful && !game.weapon && !game.run.rig &&
            world.chase && hud.cleanFlight && distanceRun.finished && !c.ranked,"Filming launch");
    frame("work/setup-clean.png");
    require(hud.rows.empty(),"Footage should be clean");
    act(Home);
    require(!world.chase && !hud.cleanFlight && hud.settings.rules == FlightRules{} &&
            savedRun.encode()==saved, "Filming or profile leaked");
    std::cout << "PASS Endless setup, real keyboard and touch, old settings, isolated ghosts, retry, "
                 "limited and infinite rewinds, Peaceful recording and campaign isolation.\n";
}
