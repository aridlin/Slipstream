// The same live physics, actions, saved flight state, mixer and cameras as
// normal play. Only the test pilot and screenshot times are scripted.
void verifyEcho() {
    auto check = [](bool ok, const char *why) {
        if (!ok || glGetError() != GL_NO_ERROR) throw std::runtime_error(why);
    };
    check(testing && !inheritedDisplay, "Echo test requires its own window");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    game.run.root = 1;
    act(Play);
    hud.console.practice = true;
    game.run.stage = 6;
    game.stage(game.run, 0);
    rewind.reset();
    int lives = game.run.lives;
    const auto fresh = game;
    for (int pass = 0; pass < 2; ++pass) {
        game = fresh;
        rewind.reset();
        for (int t = 0; t < 624; ++t) {
            input.f = pass && t >= 346 ? 1.f : 0.f;
            input.jump = pass && t == 452;
            input.hold = pass && t >= 452;
            input.fire = input.leftPress = t == 454 || t == 555;
            physics();
            check(!game.dead && !rewind.active, "Prior runner did not complete its take");
        }
        input = {};
        frame();
        check(hud.echoPrimed, "No echo prompt");
        if (pass) {
            keydown(SDLK_F9);
            frame();
            auto press = [&](float x, int finger) {
                SDL_Event e{};
                e.type = SDL_FINGERDOWN;
                e.tfinger.fingerId = finger;
                e.tfinger.x = x * TouchPad::scale(hud.width) / hud.width;
                e.tfinger.y = (357 + hud.extra * 2) / (810 + hud.extra * 2);
                check(touchEvent(e), "Finger was not accepted");
            };
            press(205, 2);
            press(78, 3);
            keydown(SDLK_F9);
        } else {
            hud.pad.fingers[0].role = Settings::TimeSlip;
            keydown(hud.settings.keys[Settings::Contracts]);
        }
        check(rewind.active && rewind.intentional && !hud.contracts, "Echo control did not branch");
        rewind.advance(game, .63f);
        frame(pass ? "work/echo-back.png" : "");
        while (rewind.active)
            rewind.advance(game, .06f);
        check(game.echo.active && game.echoUsed && game.yb <= .5f && game.run.lives == lives, "Branch payment failed");
        bool spring = false;
        int shots = 0;
        for (int t = 0; t < 440; ++t) {
            if (pass) {
                game.yaw = -.025f;
                game.pitch = -.08f;
            }
            input.jump = !pass && t == 17;
            input.hold = !pass && t >= 17;
            physics();
            shots += game.echo.fired;
            if (game.echo.stepped && !spring) {
                spring = true;
                frame("work/echo-jump.png");
            }
            if (pass && t == 245) {
                frame("work/echo-run.png");
                keydown(SDLK_F9);
                frame("work/echo-tall.png");
                keydown(SDLK_F9);
            }
            check(!game.dead && !rewind.active, "Lost the restored runner");
        }
        check(shots == 2 && !game.echo.active && spring == !pass, "Echo action mismatch");
    }
    puts("Two live branches, 4 repeated shots, spring, independent route and portrait passed");
}
