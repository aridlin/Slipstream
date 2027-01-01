// Run through real menu, save and retry paths with an isolated profile.
// This branch is entered by --verify journey with networking disabled.
void verifyJourney() {
    auto require = [](bool ok, const char *reason) {
        if (!ok)
            throw std::runtime_error(reason);
    };
    require(testing, "Journey test requires offscreen mode");
#ifdef SLIPSTREAM_PLAYTEST
    // The local preview deliberately disables every public board.
    constexpr bool stockRanked = false;
#else
    constexpr bool stockRanked = true;
#endif
    auto dir = savefile::path("work/flight-test-" + std::to_string(savefile::processId()));
    require(std::filesystem::create_directories(dir), "Could not isolate test records");
    logPath = savefile::utf8(dir / "beacon.txt");
    scorePath = savefile::utf8(dir / "times.txt");
    loadCheckpoint();
    frame("work/journey-menu.png");
    act(Play);
    require(hud.hasSave && savedRun.active, "Missing campaign");
    const auto snapshot = savedRun.encode();
    for (int n : {1, 2, 3, 4, 5, 6, 10, 14, 20, 21, 23, 28}) {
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
    // All three sky settings and a second ink palette in the city.
    game.yaw = 1.34f;
    game.pitch = -.32f;
    world.setTheme(1);
    world.sky.mode = Sky::Halftone;
    frame("work/journey-foundry.png");
    world.setTheme(0);
    world.sky.mode = Sky::Smooth;
    game.yaw = -1.05f;
    game.pitch = -.46f;
    frame("work/journey-yard.png");
    world.sky.mode = Sky::Horizon;
    require(glGetError() == GL_NO_ERROR, "District frame failed");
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
    require(mode == Mode::Running && game.convoy.active && !game.convoy.day && game.convoy.ranked == stockRanked && !game.convoy.custom,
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
    // Change a live campaign with a boarding target, a spent charge and
    // both weapons drawn. The original state must survive the round trip.
    auto original = game;
    game.run.unlock(Shotgun);
    game.run.handsOut = 3;
    game.run.lives = 1;
    game.syncHands();
    require(game.spawn(Gunship, 1, 3), "Could not set up a live switch");
    game.ride = 0;
    game.shellLeft = 1;
    hud.settings.selectPreset(FlightRules::Peaceful);
    applyRules();
    require(!game.weapon && !game.foes[0].hp && game.ride == -1 && !game.shellLeft && !game.toggleHand(1),
            "Switch left enemies or armed hands");
    game.floor = -1;
    game.p.y = -100;
    physics();
    require(rewind.active && !game.dead, "Midair Peaceful switch failed");
    rewind.advance(game, 2);
    require(!rewind.active && game.floor >= 0 && game.run.lives == 1, "No safe campaign deck");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    require(game.weapon == Shotgun && game.run.rightGun() == Riveter && game.run.lives == 1,
            "Preset switch lost gun or spent charge");
    game = original;
    act(Home);
    hud.settings.selectPreset(FlightRules::Peaceful);
    applyRules();
    keydown(SDLK_e);
    require(game.convoy.active && !game.convoy.ranked && distanceRun.file.empty() && distanceRun.finished &&
                distanceRun.best.empty() && !game.weapon && !game.run.lives,
            "Peaceful reused the leaderboard or a hand weapon");
    frame("work/peaceful-start.png");
    keydown(SDLK_ESCAPE);
    keydown(SDLK_2);
    require(!game.run.rotary, "Free minigun");
    keydown(SDLK_ESCAPE);
    for (int j = 0; j < 144 * Game::scrapSeconds * 9; ++j)
        physics();
    require(game.run.scrap == 9 && !game.dead && !game.wave, "Wrong scrap cadence on the starting deck");
    keydown(SDLK_ESCAPE);
    frame("work/peaceful-menu.png");
    keydown(SDLK_2);
    keydown(SDLK_2);
    keydown(SDLK_1);
    require(game.run.airburst && game.run.rotary && game.run.scrap == 1, "Module purchase failed");
    keydown(SDLK_h);
    frame("work/peaceful-equipped.png");
    keydown(SDLK_ESCAPE);
    frame("work/peaceful-clean.png");
    require(hud.cleanFlight && hud.rows.empty() && !world.partner, "Recording overlay or ghost visible");
    for (int fall = 0; fall < 12; ++fall) {
        for (int i = 0; i < 24; ++i)
            physics();
        game.floor = -1;
        game.p.y = -100;
        physics();
        require(rewind.active && !game.dead && mode == Mode::Running, "Unlimited rewind did not start");
        for (int i = 0; i < 180 && rewind.active; ++i)
            advance(1 / 60.f);
        require(!rewind.active && !game.dead && game.convoy.active && game.floor >= 0 &&
                    !game.run.lives && game.run.rotary && game.run.airburst && game.run.scrap <= 1,
                "Unlimited rewind lost a purchase or duplicated currency");
    }
    keydown(SDLK_ESCAPE);
    keydown(SDLK_h);
    keydown(SDLK_ESCAPE);
    hud.pad.enabled = true;
    frame("work/peaceful-touch.png");
    require(!hud.rows.empty() && !TouchPad::visible(Settings::Swap, game) &&
                !TouchPad::visible(Settings::Pulse, game) && TouchPad::visible(Settings::Board, game),
            "Missing Peaceful touch controls");
    hud.pad.enabled = false;
    // The flight clock periodically changes origin to keep coordinates
    // precise. Rewinding across that boundary must use the continuous clock.
    game.started = true;
    for (int i = 0; i < 144 * 104 && game.weatherClock() < 96.9f; ++i)
        physics();
    const float clock = game.weatherClock();
    require(clock > 96 && game.time < 40 && game.floor == 0, "Convoy clock did not rebase");
    game.floor = -1;
    game.p.y = -100;
    physics();
    require(rewind.active && rewind.seconds > 2.9f && rewind.seconds < 3.1f, "Clock reset broke rewind");
    rewind.advance(game, 2);
    require(!game.dead && game.floor == 0 && game.time > 90 && game.weatherClock() < clock,
            "Could not cross the convoy clock reset");
    act(Home);
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    keydown(SDLK_e);
    require(game.convoy.ranked == stockRanked && game.convoy.personal == metres && !distanceRun.best.empty(),
            "Peaceful changed the player's distance record");
    act(Home);
    loadCheckpoint();
    require(hud.hasSave && savedRun.encode() == snapshot, "Peaceful rewrote the campaign");
    std::cout << "PASS 12 free Endless rewinds, isolated record, purchases, HUD, campaign gear and rewind balance.\n";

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
