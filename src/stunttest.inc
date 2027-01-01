void introSmoke() {
    auto check = [](bool ok, const char *why) {
        if (!ok)
            throw std::runtime_error(why);
    };
    auto original = game;
    auto seed = seeds;
    bool chase = world.chase;
    auto padTap = [&](float x, float y) {
        SDL_Event e{};
        e.tfinger.fingerId = 127;
        e.tfinger.x = x / hud.width;
        e.tfinger.y = (y + hud.extra) / (810 + 2 * hud.extra);
        for (auto t : {SDL_FINGERDOWN, SDL_FINGERUP}) {
            e.type = t;
            touchEvent(e);
        }
    };
    auto press = [&](Settings::Bind b) {
        if (!hud.pad.enabled) {
            keydown(hud.settings.keys[b]);
            return;
        }
        hud.pad.buttons(hud.width, [&](int role, float x, float y, float, const auto &) {
            if (role == b)
                padTap(x, y);
        });
    };
    auto waitTicks = [&](int frames) {
        for (int i = 0; i < frames; ++i)
            advance(1.f / 60);
    };
    auto run = [&](std::string prefix) {
        auto shot = [&](std::string label) { frame("work/" + prefix + label + ".png"); };
        shot("menu");
        if (hud.pad.enabled) {
            // The portrait row is shared. Check both destinations and
            // return from Ghost Race before playing the missile sequence.
            padTap(hud.width * .75f, 810 + hud.extra - 331 - 45);
            check(hud.trial.open && !hud.stunt.active(), "Ghost Race touch target");
            keydown(SDLK_ESCAPE);
            check(!hud.trial.open && mode==Mode::Menu, "Ghost Race exit");
            frame();
            padTap(hud.width * .25f, 810 + hud.extra - 331 - 45);
        } else
            keydown(SDLK_g);
        check(hud.stunt.active(), "menu activation failed");
        waitTicks(274);
        shot("jump");
        press(Settings::Jump);
        waitTicks(113);
        shot("board");
        check(hud.stunt.phase == Stunt::Catch, "first jump missed");
        press(Settings::Board);
        waitTicks(40);
        shot("ride");
        check(game.onMissile(), "use failed");
        waitTicks(158);
        shot("launch");
        press(Settings::Jump);
        waitTicks(31);
        shot("coast");
        waitTicks(152);
        shot("won");
        check(hud.stunt.phase == Stunt::Landed && mode == Mode::Paused, "landing failed");
    };
    hud.pad.enabled = false;
    frame();
    hud.hasSave = true;
    hud.savedStage = 13;
    checkpointFile = "work/intro-precious.save";
    {
        std::ofstream f(checkpointFile);
        f << "untouched";
    }
    run("kb");
    keydown(SDLK_RETURN);
    check(!hud.stunt.active() && mode == Mode::Menu && hud.hasSave && game.run.root == original.run.root &&
              game.run.tender == original.run.tender && world.chase == chase && seed == seeds,
          "campaign state lost");
    {
        std::ifstream f(checkpointFile);
        std::string s;
        f >> s;
        check(s == "untouched", "save touched");
    }
    keydown(SDLK_g);
    waitTicks(20);
    keydown(SDLK_ESCAPE);
    check(!hud.stunt.active() && mode == Mode::Menu && !input.jump && !input.board, "skip leaked");
    keydown(SDLK_g);
    keydown(SDLK_p);
    check(mode == Mode::Paused, "pause failed");
    keydown(SDLK_RETURN);
    check(mode == Mode::Running, "resume failed");
    keydown(SDLK_ESCAPE);
    hud.hasSave = false;
    checkpointFile = "";
    frame("work/nosave.png");
    keydown(SDLK_F9);
    hud.pad.enabled = true;
    run("pad");
    padTap(hud.width * .5f - 115, 500);
    check(hud.stunt.phase == Stunt::Approach && mode == Mode::Running, "replay tap");
    frame();
    padTap(.954f * hud.width - 66, 58 - hud.extra);
    check(!hud.stunt.active() && mode == Mode::Menu && !input.jump, "skip tap");
    check(game.run.root == original.run.root && seed == seeds, "route changed");
    hud.settings.rules = FlightRules::preset(FlightRules::Peaceful);
    act(Intro);
    check(!hud.stunt.active() && mode == Mode::Menu, "peaceful hijacked");
    frame("work/intro-peaceful-menu.png");
    // LAN and public titles share the former intro row with Flight School.
    // The offline preview instead places School on the multiplayer key.
    const float row=810+hud.extra-331;
#ifdef SLIPSTREAM_PLAYTEST
    if(playtest::relay().empty())
        padTap(hud.width*.81f,row+149);
    else
#endif
        padTap(hud.width*.25f,row-45);
    check(hud.school.open && !hud.stunt.active() && !hud.trial.open, "Peaceful school target");
    keydown(SDLK_ESCAPE);
    frame();
    padTap(hud.width*.75f,row-45);
    check(hud.trial.open && !hud.stunt.active() && !hud.school.open, "Peaceful race target");
    keydown(SDLK_ESCAPE);
    std::cout
        << "stunt title, keyboard, touch, landing, skip, replay, pause, untouched save and pose passed.\n";
}
