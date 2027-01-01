// Launch and play a fresh campaign through the normal SDL path. Each
// fixture has a fixed seed and uses only the isolated --verify profile.
void verifyFirstRead() {
    auto require = [](bool ok, const char *why) {
        if (!ok) throw std::runtime_error(why);
    };
    require(testing && !inheritedDisplay, "First flight requires an isolated SDL window");
    auto capture = [&](std::string name) {
        frame("work/first-" + name + ".png");
        require(glGetError() == GL_NO_ERROR, "First flight render error");
        std::cout << name << "   " << hud.rows.size() << " vertices\n";
        return hud.rows.size();
    };
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    game.run.root = 0x71253u;
    act(Play);
    require(!game.started && game.run.stage == 1 && !game.convoy.active, "Expected first launch");
    const auto fresh = game;
    const auto still = capture("start");
    keydown(hud.settings.keys[Settings::Contracts]);
    require(hud.contracts, "Contract shortcut failed");
    const auto detailed = capture("jobs");
    keydown(hud.settings.keys[Settings::Contracts]);
    require(!hud.contracts, "Contract shortcut failed to close");
    Input i;
    i.f = 1;
    for (int n = 0; n < 100; ++n) game.step(i);
    const auto running = capture("run");
    i.jump = i.hold = true;
    game.step(i);
    i.jump = false;
    for (int n = 0; n < 46; ++n) game.step(i);
    require(game.floor < 0 && !game.dead, "First jump missed");
    const auto jumping = capture("jump");
    for (int n = 0; n < 90; ++n) game.step(i);
    const auto gliding = capture("glide");
    require(game.gliding, "Missing first glide");
    const auto inAir = game;
    for (int n = 0; n < 135 && !game.last && !game.dead; ++n) game.step(i);
    require(game.floor == 1 && game.last == 1 && !game.dead, "First transfer failed");
    const auto landed = capture("land");
    game = inAir;
    game.timeStep(.6f, true);
    require(game.slowed && game.yb < 1, "Time Slip unavailable");
    const auto slowed = capture("slow");
    game = fresh;
    Input shoot;
    shoot.rocket = true;
    game.step(shoot);
    for (int n = 0; n < 10; ++n) game.step({});
    require(game.summon > 0 || game.rocket.active, "Launcher unavailable");
    const auto rocket = capture("rocket");
    game = fresh;
    game.run.book.bestStage = 1;
    const auto returning = capture("returning");
    require(still * 2 < returning && detailed > returning, "Launch instruments not staged");
    require(running < still && jumping < still && gliding < still, "Extra prompts on first leap");
    require(slowed > gliding && rocket > running, "Active resource meter missing");
    require(landed > running && landed < returning, "First landing instruments missing");
    // Isolate progression by comparing the same pose with different route history.
    game = fresh;
    game.started = true;
    game.last = 2;
    const auto meters = capture("meters");
    game.last = 3;
    const auto full = capture("further");
    require(landed < meters && meters < full, "Resources and objectives not phased in");
    game.run.book.bestStage = 1;
    frame();
    require(hud.rows.size() == full, "Objectives still hidden after three transfers");
    game = fresh;
    hud.console.practice = true;
    frame();
    require(hud.rows.size() > returning, "Practice launch lost its instruments");
    hud.console.practice = false;
    game = fresh;
    game.run.stage = 2;
    game.stage(game.run, 1);
    frame();
    require(hud.rows.size() > still * 2, "Intro persisted into flight 2");
    game = fresh;
    hud.pad.enabled = true;
    const auto touch = capture("touch");
    require(touch > still, "Missing touch controls");
    keydown(SDLK_F9);
    capture("portrait");
    SDL_SetWindowSize(window, 390, 844);
    const auto phone = capture("phone");
    auto tapJobs = [&] {
        hud.pad.buttons(hud.width, [&](int role, float x, float y, float, const auto &) {
            if (role != Settings::Contracts) return;
            SDL_Event e{};
            e.tfinger.fingerId = 127;
            e.tfinger.x = x / hud.width;
            e.tfinger.y = (y + hud.extra) / (810 + 2 * hud.extra);
            for (auto type : {SDL_FINGERDOWN, SDL_FINGERUP}) {
                e.type = type;
                touchEvent(e);
            }
        });
        frame();
    };
    tapJobs();
    require(hud.contracts && hud.rows.size() > phone, "Touch Jobs failed to expand");
    tapJobs();
    require(!hud.contracts, "Touch Jobs failed to close");
    keydown(SDLK_ESCAPE);
    keydown(SDLK_h);
    keydown(SDLK_ESCAPE);
    capture("clean");
    require(hud.cleanFlight && hud.rows.empty(), "Clean recording hid only part of the HUD");
}
