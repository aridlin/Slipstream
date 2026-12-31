void verifyRewind() {
    auto require = [](bool pass, const char *label) {
        if (!pass || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(label);
    };
    require(testing, "Rewind test requires offscreen mode");
    auto dir = std::filesystem::path("work") / ("test-rewind-" + std::to_string(seeds()));
    std::filesystem::create_directories(dir);
    logPath = (dir / "beacon.txt").string();
    scorePath = (dir / "times.txt").string();
    loadCheckpoint();
    begin(1, 0);
    act(Play);
    auto fall = [&] {
        game.floor = -1;
        game.p.y -= 50;
        physics();
    };
    for (int lives = 2; lives > 0; lives--) {
        require(game.run.lives == lives, "Wrong number of lives");
        game.started = true;
        for (int j = 0; j < 644; j++)
            physics();
        game.run.settle(Run::Power);
        float start = game.time;
        for (int i = 0; i < 130; i++) {
            input.jump = i == 0;
            input.f = 1;
            physics();
        }
        fall();
        require(rewind.active && !game.dead, "Missing rewind");
        float previous = game.time;
        for (int i = 0; i < 180 && rewind.active; i++) {
            advance(1 / 60.f);
            require(game.time <= previous + .001f, "Reverse playback out of order");
            previous = game.time;
            if (i == 52 && lives == 2)
                frame("work/rewind.png");
        }
        require(!rewind.active && game.time < start - 1.f && game.floor >= 0 && game.run.cash == 0 &&
                    !game.dead && game.run.lives == lives - 1,
                "Unsafe rewind destination");
        act(Home);
        keydown(SDLK_RETURN);
        require(mode == Mode::Running && game.run.lives == lives - 1, "Spent life returned after loading");
    }
    fall();
    require(game.dead && !hud.hasSave, "Final death failed");
    for (int i = 0; i < 80; i++)
        physics();
    require(mode == Mode::Lost, "No game over");
    act(Retry);
    require(game.run.lives == 2, "Fresh run did not restore lives");
    std::filesystem::remove_all(dir);
    std::cout << "Both rewinds, discarded contracts, reload and last death passed\n";
}
