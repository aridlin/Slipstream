void verifyRigs() {
    auto require = [&](bool ok, const char* message) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(message);
    };
    require(testing && !inheritedDisplay, "Rig test needs an isolated SDL window");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    begin(1,1);
    game.run.stage = 5;
    game.stage(game.run,1);
    game.run.cash = 60;
    game.elapsed = game.time = 10;
    game.started = game.won = true;
    finish();
    require(mode == Mode::Shop && game.run.rig == 0, "Incorrect Lev stop");
    auto &run = game.run;
    auto tap = [&](float x, float y) {
        for (auto action : {SDL_FINGERDOWN, SDL_FINGERUP}) {
            SDL_Event e{};
            e.type = action;
            e.tfinger.fingerId = 99;
            e.tfinger.x = x;
            e.tfinger.y = y;
            require(SDL_PushEvent(&e) == 1, "Could not queue touch");
        }
        events();
    };
    std::array<bool, Count> seen{};
    for (int k = 0; k < 3; ++k) {
        int id = run.offers[2];
        if (k == 2 && id >= FirstRig && id < Count && seen[id]) {
            keydown(SDLK_r);
            id = run.offers[2];
        }
        require(id >= FirstRig && id < Count && !seen[id], "Missing rig rotation");
        seen[id] = true;
        auto name = "work/rig-" + std::to_string(k);
        frame(name + ".png");
        keydown(SDLK_F9);
        frame(name + "-tall.png");
        const int bill = run.cost(id), before = run.cash;
        if (k == 1)
            tap(.51f, .773f);
        else
            keydown(SDLK_3);
        keydown(SDLK_F9);
        require(run.rig == id && run.cash == before - bill, "Incorrect rig purchase");
        keydown(SDLK_3);
        require(run.cash == before - bill, "Duplicate rig payment");
        if (k < 2)
            keydown(SDLK_r);
    }
    const int rig = run.rig;
    keydown(SDLK_RETURN);
    require(mode == Mode::Running && game.rigActive(rig), "New flight lost the rig");
    setMode(Mode::Paused);
    frame("work/rig-pause.png");
    setMode(Mode::Running);
    keydown(SDLK_F9);
    auto stop = [&](int n) {
        run.stage = n;
        game.stage(run, 1);
        game.started = game.won = true;
        game.elapsed = game.time = 10;
        finish();
    };
    stop(6);
    require(mode == Mode::Supplies, "Expected supply hold");
    frame("work/rig-supply.png");
    tap(.52f, .68f);
    require(mode == Mode::Running && run.stage == 7, "Missed supply tap");
    run.second = RailLance;
    stop(7);
    require(mode == Mode::Shop && run.floormart(), "Expected gun counter");
    frame("work/rig-counter.png");
    tap(.56f, .26f);
    require(!run.second && run.gun != RailLance, "Wrong weapon sold");
    frame();
    tap(.5f, .91f);
    require(mode == Mode::Running && run.stage == 8, "Missed departure tap");
    puts("Lev rotation, three swaps, touch purchase, supplies, counter sale and departure passed");
}
