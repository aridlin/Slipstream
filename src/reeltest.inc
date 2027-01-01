// Keyboard, pointer, clean capture and side effects through the actual App.
void verifyReel() {
    auto check=[](bool pass,const char *label) { if (!pass) throw std::runtime_error(label); };
    check(testing && !inheritedDisplay,"Isolated viewer test only");
    auto dir = savefile::path("work/reel-" + std::to_string(savefile::processId()));
    check(std::filesystem::create_directories(dir),"Reel test isolation");
    logPath=savefile::utf8(dir/"beacon.txt");
    scorePath=savefile::utf8(dir/"times.txt");
    themePath=savefile::utf8(dir/"theme.txt");
    loadCheckpoint();
    act(Play);
    act(Home);
    const auto saved = savedRun.encode();
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    EndlessPlan test;
    test.values[EndlessPlan::Difficulty]=4;
    startDistance(false,&test);
    auto &v=hud.reel;
    // Keep an idle lead-in beyond the buffer, then run and leap.
    for(int i=0;i<4490;i++) physics();
    for(int i=0;i<120;i++){input.f=1;physics();}
    input.jump=true;
    for(int i=0;i<61;i++){input.hold=true;input.f=1;physics();}
    check(mode==Mode::Running && !game.dead && !rewind.active && review.tape.size()==4320 && game.floor<0,
          "Record 30 s up to the jump");
    keydown(SDLK_ESCAPE);
    const auto original=game;
    const auto oldTicks=rewind.count;
    bool chase=world.chase;
    frame("work/reel-paused.png");
    keydown(SDLK_F8);
    check(mode==Mode::Paused && v.open && v.playing && v.tick==0, "Enter viewer");
    advance(.25f);
    check(v.tick==36,"Realtime clock");
    keydown(SDLK_SPACE);keydown(SDLK_END);keydown(SDLK_COMMA);
    check(!v.playing && v.tick==4318, "Single step");
    keydown(SDLK_PERIOD);
    check(review.scene.p==original.p && review.scene.velocity==original.velocity && review.scene.floor==original.floor,"Final frame");
    frame("work/reel-view.png");
    keydown(SDLK_LEFT);
    keydown(SDLK_3);
    review.lens.yaw=1.27f;
    keydown(SDLK_k);
    keydown(SDLK_END);
    review.lens.yaw=-.83f;
    keydown(SDLK_k);
    keydown(SDLK_LEFT);keydown(SDLK_TAB);
    check(std::abs(review.lens.yaw-1.27f)<.001f, "Scrub to lens key");
    keydown(SDLK_SPACE);advance(1);
    check(v.rate==1 && v.tick==v.last-72 && v.playing && v.camera==2 && v.keys.size()==2 &&
          std::abs(review.sample(v).yaw-.22f)<.001f, "Slow camera arc");
    frame("work/reel-orbit.png");
    keydown(SDLK_h);frame("work/reel-clean.png");
    check(hud.rows.empty(),"Hidden viewer");
    keydown(SDLK_h);keydown(SDLK_4);frame("work/reel-free.png");
    check(world.following && !world.reelCamera && world.chase==chase,"Free look leaks into paused game");
    keydown(SDLK_ESCAPE);
    check(!v.open && game.p==original.p && game.time==original.time && game.run.scrap==original.run.scrap &&
          game.run.hearts==original.run.hearts && oldTicks==rewind.count && game.elapsed==original.elapsed &&
          game.convoy.metres==original.convoy.metres && savedRun.encode()==saved,"Viewer changed the flight");
    hud.pad.enabled=true;
    keydown(SDLK_F9);
    keydown(SDLK_F8);keydown(SDLK_END);
    keydown(SDLK_3);frame("work/reel-tall.png");
    auto touch=[&](Uint32 type,float x,float y) {
        SDL_Event finger{};
        finger.type=type;
        finger.tfinger.x=x;
        finger.tfinger.y=y;
        reviewEvent(finger);
    };
    float track = 1.f-132/(810.f+2*hud.extra);
    touch(SDL_FINGERDOWN,.2f,track);
    touch(SDL_FINGERMOTION,.5f,track);
    touch(SDL_FINGERUP,.5f,track);
    check(!v.playing && abs(v.tick-2160)<=1,"Touch scrub");
    frame("work/reel-scrub.png");
    touch(SDL_FINGERDOWN,.9f,49.f/(810+2*hud.extra));
    check(!v.open && game.p==original.p && mode==Mode::Paused,"Touch back");
    keydown(SDLK_ESCAPE);
    physics();
    check(game.time!=original.time && mode==Mode::Running,"Resume");
    act(Home);
    check(review.tape.empty() && !v.available && !v.open && savedRun.encode()==saved, "Leftover viewer");
    std::cout<<"PASS 4320 ticks, replay camera arc, free view, slow motion, scrub, touch, clean frame and resume.\n";
}
