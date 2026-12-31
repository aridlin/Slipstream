void verifySupplies() {
    auto check = [](bool ok, const char *label) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(label);
    };
    check(testing, "Supply check requires hidden mode");
    log = {};
    for (int stage = 2; stage < stages; stage += 2) {
        begin(1, 0);
        auto leg = game.run;
        leg.stage = stage;
        leg.hearts = stage % 6 == 0 ? 1 : 3;
        leg.lives = stage % 4 ? 1 : 2;
        game.stage(leg, 0);
        game.won = game.started = true;
        game.floor = game.last = int(game.fleet.size()) - 1;
        game.p = game.fleet.back().pose.world({0, 0, 1});
        game.time = game.elapsed = 16;
        setMode(Mode::Running);
        finish();
        check(mode == Mode::Supplies, "Missing supply hold");
        auto before = game.run;
        auto ids = before.supplyChoices();
        keydown(SDLK_ESCAPE);
        keydown(SDLK_ESCAPE);
        check(mode == Mode::Supplies && game.run.supplyChoices() == ids, "Pause changed shipment");
        if (stage == 2) {
            game.shopTime = .13f;
            frame("work/sealed.png");
        }
        game.shopTime = 2.2f;
        if (stage == 10)
            SDL_SetWindowSize(window, 960, 720);
        frame("work/supply-" + std::to_string(stage) + ".png");
        if (stage == 10)
            SDL_SetWindowSize(window, 1440, 810);
        int slot = (stage / 2) % 4;
        auto expected = before;
        check(expected.takeSupply(slot == 3 ? before.suggestSupply() : slot), "Draft failed");
        keydown(slot == 3 ? SDLK_RETURN : SDLK_1 + slot);
        auto &r = game.run;
        check(mode == Mode::Running && r.stage == stage + 1 && r.cash == before.cash &&
                  r.lives == expected.lives && r.hearts == expected.hearts && r.scrap == expected.scrap &&
                  r.loaded == expected.loaded && r.shields == expected.shields && r.kit == expected.kit &&
                  r.saves == expected.saves,
              "Wrong shipment contents");
        if (r.kit) {
            game.started = true;
            hud.contracts = true;
            frame("work/kit-hud.png");
            hud.contracts = false;
        }
    }
    std::cout << "14 supply holds, pause, choice keys, recommended pick and departures passed\n";
}
