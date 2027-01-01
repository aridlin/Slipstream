// Run through real menu, save and retry paths with an isolated profile.
// This branch is entered by --verify journey with networking disabled.
void verifyJourney() {
    auto require = [](bool ok, const char *reason) {
        if (!ok)
            throw std::runtime_error(reason);
    };
    require(testing, "Journey test requires offscreen mode");
    auto dir = savefile::path("work/flight-test-" + std::to_string(savefile::processId()));
    require(std::filesystem::create_directories(dir), "Could not isolate test records");
    logPath = savefile::utf8(dir / "beacon.txt");
    scorePath = savefile::utf8(dir / "times.txt");
    loadCheckpoint();
    frame("work/journey-menu.png");
    act(Play);
    require(hud.hasSave && savedRun.active, "Missing campaign");
    const auto snapshot = savedRun.encode();
    for (int n : {1, 2, 3, 4, 5, 6, 20, 21, 28}) {
        Run r = game.run;
        r.stage = n;
        r.root = 1;
        game.stage(r, 1);
        game.started = true;
        game.flakClock = 0;
        for (int j = 0; j < (n == 4 ? int(144 * (7.04f - (game.seed % 31) * .1f)) : 118); ++j)
            game.step({});
        frame("work/journey-" + std::to_string(n) + ".png");
        require(glGetError() == GL_NO_ERROR, "Journey frame failed");
    }
    game.stage(game.run, 2);
    game.floor = game.last = 3;
    game.p = game.fleet[3].pose.p;
    game.yaw = -.08f;
    game.pitch = -.17f;
    game.started = true;
    frame("work/journey-turn.png");
    game.flakClock = 0;
    game.hazards();
    game.yaw = -.48f;
    game.pitch = -.61f;
    frame("work/journey-front.png");
    game.run.stage = 1;
    game.stage(game.run, 1);
    game.perfects = game.run.objective();
    game.run.settle(Run::Mission);
    game.elapsed = game.goal() * 2;
    if (game.boxCraft >= 0)
        game.fleet[game.boxCraft].wreck = 1;
    hud.contracts = true;
    frame("work/journey-jobs.png");
    act(Home);
    frame("work/journey-continue.png");
    keydown(SDLK_e);
    require(mode == Mode::Running && game.convoy.active && !game.convoy.day && game.convoy.ranked,
            "Endless launch failed");
    frame("work/journey-endless.png");
    for (int j = 0; j < 135; ++j) {
        input.f = 1;
        physics();
    }
    int metres = game.convoy.metres;
    require(metres > 7 && game.floor >= 0, "No distance");
    game.floor = -1;
    game.p.y = -100;
    physics();
    require(game.dead && !game.convoy.writeFailed && !rewind.active, "Distance or death handling failed");
    for (int j = 0; j < 80 && mode == Mode::Running; ++j)
        physics();
    require(mode == Mode::Lost && game.convoy.personal == metres, "Missing record");
    frame("work/journey-loss.png");
    act(Retry);
    require(mode == Mode::Running && !game.started && game.convoy.personal == metres, "Missing saved ghost");
    for (int j = 0; j < 85; ++j) {
        input.f = .1f;
        physics();
    }
    frame("work/journey-ghost.png");
    require(world.partner && world.partner->p.z < game.p.z - 3 && glGetError() == GL_NO_ERROR,
            "Ghost did not run");
    saveCheckpoint();
    act(Home);
    keydown(SDLK_d);
    require(mode == Mode::Running && game.convoy.day == Distance::utcDay() && !game.convoy.personal &&
                distanceRun.best.empty(),
            "Daily board was not isolated");
    auto seed = game.seed;
    hud.pad.enabled = true;
    frame("work/journey-daily-touch.png");
    hud.pad.enabled = false;
    setMode(Mode::Paused);
    frame("work/journey-paused.png");
    act(Retry);
    require(game.seed == seed && game.convoy.day, "Daily retry changed seed");
    sandbox();
    require(!game.convoy.ranked && distanceRun.finished, "Practice can submit a run");
    act(Home);
    loadCheckpoint();
    require(hud.hasSave && savedRun.encode() == snapshot, "Distance attempts changed the campaign save");
    act(ContinueRun);
    require(mode == Mode::Running && !game.convoy.active && game.run.root == savedRun.run.root,
            "Continue failed");
    // Make sure long records keep their opening as well as late turns.
    Game longRun;
    longRun.endless(0, 2, {});
    longRun.started = true;
    Distance marathon;
    auto folder = savefile::utf8(dir) + "/";
    marathon.start(longRun, folder, true);
    for (int j = 0; j < Distance::limit * 25; ++j) {
        longRun.elapsed = j * timestep;
        longRun.p.z = -17 * longRun.elapsed;
        longRun.convoy.metres = int(-longRun.p.z);
        marathon.tick(longRun, true);
    }
    longRun.dead = true;
    longRun.elapsed += timestep;
    marathon.tick(longRun, true);
    require(!longRun.convoy.writeFailed && marathon.stride == 48, "Ghost decimation failed");
    longRun.endless(0, 2, {});
    marathon.start(longRun, folder, true);
    require(!marathon.best.empty() && marathon.best.front().t == 0 && marathon.best.back().z > 23000 &&
                marathon.best.size() <= Distance::limit,
            "Truncated ghost");

    std::filesystem::remove_all(dir);
    std::cout << "PASS weather, contracts, endless, daily, replay ghost and unchanged campaign save.\n";
}
