// Exercise SDL window changes and real touch, pause and camera handlers.
void verifyPortrait() {
    auto require = [](bool ok, const char *why) {
        if (!ok)
            throw std::runtime_error(why);
    };
    require(testing && !inheritedDisplay, "Portrait test requires an isolated SDL window");
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    keydown(SDLK_F9);
    frame("work/portrait-1-menu.png");
    require(world.w * 16 == world.h * 9 && world.h >= 960, "Window did not switch to 9:16");
    auto tap = [&](float x, float y) {
        SDL_Event finger{};
        finger.tfinger.fingerId = 123;
        finger.tfinger.x = x;
        finger.tfinger.y = y;
        for (auto type : {SDL_FINGERDOWN, SDL_FINGERUP}) {
            finger.type = type;
            touchEvent(finger);
        }
    };
    tap(.40f, .036f);
    require(hud.settings.open, "Portrait options tap missed");
    frame("work/portrait-2-settings.png");
    keydown(SDLK_ESCAPE);
    hud.settings.selectPreset(FlightRules::Peaceful);
    applyRules();
    frame();
    tap(.18f, .858f);
    require(game.convoy.active && game.rules.peaceful && mode == Mode::Running, "Endless tap missed");
    frame("work/portrait-3-touch.png");
    tap(.548f, 132.f / 1920.f);
    require(mode == Mode::Paused, "Portrait pause tap missed");
    frame("work/portrait-4-pause.png");
    keydown(SDLK_h);
    keydown(SDLK_ESCAPE);
    frame("work/portrait-5-clean.png");
    require(hud.cleanFlight && hud.rows.empty(), "Overlay visible in clean mode");
    keydown(SDLK_v);
    frame("work/portrait-6-chase.png");
    require(world.chase && hud.rows.empty(), "Chase camera or hidden touch overlay");
    SDL_SetWindowSize(window, 390, 844);
    frame("work/portrait-7-phone.png");
    require(world.w == 390 && world.h == 844 && hud.rows.empty(), "Phone rotation failed");
    keydown(SDLK_F9);
    frame("work/portrait-8-restored.png");
    require(world.w == w && world.h == h && hud.rows.empty() && game.convoy.active, "Failed to restore window");
    act(Home);
    require(!hud.cleanFlight && mode == Mode::Menu, "Returning to title kept the HUD hidden");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    keydown(SDLK_F9);
#ifdef SLIPSTREAM_PLAYTEST
    require(std::string(profileName(false)) == "Slipstream-095-test" && !telemetry.enabled(),
            "Playtest profile is not isolated");
    keydown(SDLK_p);
    if (playtest::relay().empty()) {
        require(hud.school.open && !hud.room.active(), "Flight School did not open");
        frame("work/playtest-school.png");
        keydown(SDLK_ESCAPE);
        terminalToggle();
        hud.console.edit = "flight 25";
        keydown(SDLK_RETURN);
    } else {
        require(hud.room.state == RoomView::Lobby && !hud.console.open, "LAN lobby unavailable");
        frame("work/playtest-lan.png");
        keydown(SDLK_ESCAPE);
        require(!hud.room.active(), "LAN lobby exit");
        hud.console.edit = "flight 25";
        hud.console.open = true;
        executeCommand();
    }
#else
    hud.console.edit = "flight 25";
    hud.console.open = true;
    executeCommand();
#endif
    world.chase = false;
    game.started = true;
    for (int i = 0; i < 228; ++i)
        game.step({});
    require(game.sorties[0] > 1 && !game.rules.peaceful, "Missing combat pass");
    keydown(SDLK_ESCAPE);
    frame("work/portrait-9-combat-pause.png");
    int before = game.run.scrap;
    act(BuyAirburst);
    require(before == game.run.scrap && !game.run.fitted(Run::Airburst), "Peaceful purchase in combat");
    keydown(SDLK_h);
    keydown(SDLK_ESCAPE);
    frame("work/portrait-10-combat.png");
    require(mode == Mode::Running && hud.cleanFlight && hud.rows.empty(), "Combat overlay visible");
    keydown(SDLK_ESCAPE);
    frame();
    keydown(SDLK_h);
    keydown(SDLK_ESCAPE);
    frame("work/portrait-11-combat-restored.png");
    require(!hud.cleanFlight && !hud.rows.empty(), "Missing restored combat HUD");
    std::cout << "Portrait, tall phone, touch, clean Peaceful, combat HUD and landscape restore passed\n";
}
