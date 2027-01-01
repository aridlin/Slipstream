// Match the walking trials in tests/ace.cpp. Capture both views on the same
// tick so a cue hidden by an aspect ratio is easy to spot.
void verifyAce() {
    auto check = [](bool ok, const char *why) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(why);
    };
    check(testing && !inheritedDisplay, "Ace check requires its own window");
    hud.settings.selectPreset(FlightRules::Expert);
    applyRules();
    game.run.root = 1;
    act(Play);
    hud.console.practice = true;
    auto pair = [&](const char *id) {
        std::string name = std::string("work/ace-") + id;
        tm = game.time;
        frame(name + ".png");
        keydown(SDLK_F9);
        frame(name + "-tall.png");
        keydown(SDLK_F9);
        check(!game.dead && !rewind.active, "Lost pilot while framing attack");
    };
    for (int kind : {Harrier, Mortar}) {
        Run leg;
        leg.begin(1, {});
        leg.stage = 12;
        game.stage(leg, 0);
        game.trigger = 99;
        auto *e = game.spawn(kind, 1, 4.f);
        check(e && e->hp, "Could not stage attack");
        rewind.reset();
        int lock = -1, wave = -1, volleys = 0, hits = 0;
        for (int t = 0; t < 423; ++t) {
            input = {};
            if (t < 53)
                input.f = 1;
            if (lock >= 0 && kind == Harrier && t <= lock + 40)
                input.x = 1;
            if (lock >= 0 && kind == Mortar && t <= lock + 50)
                input.f = 1;
            input.jump = wave >= 0 && t == wave + 1;
            physics();
            if (lock < 0 && e->locked)
                lock = t;
            if (wave < 0 && e->pattern == Enemy::Pressure)
                wave = t;
            volleys += !!(game.flags & Volley);
            hits += !!(game.flags & Impact);
            check(!game.dead && !rewind.active, "Unexpected rewind");
            if (kind == Harrier && lock >= 0 && t == lock + 10) {
                check(e->pattern == Enemy::Bracket, "Missing two lane sight");
                pair("bracket");
            }
            if (kind == Harrier && lock >= 0 && t == lock + 154) {
                check(e->locked && e->pattern == Enemy::FollowUp, "Missing second sight");
                pair("follow");
            }
            if (kind == Mortar && lock >= 0 && t == lock + 60) {
                check(e->pattern == Enemy::Fuse, "Missing mortar sight");
                pair("fuse");
            }
            if (wave == t)
                pair("jump");
            if (wave >= 0 && t == wave + 58) {
                check(e->pattern == Enemy::Pressure && game.floor < 0, "Missing airborne pass");
                pair("ring");
                // Look back at the front crossing under the runner.
                const float yaw = game.yaw, pitch = game.pitch;
                game.yaw += 3.14159265f;
                game.pitch = -.64f;
                keydown(SDLK_v);
                check(world.chase, "Chase camera unavailable");
                pair("chase");
                keydown(SDLK_v);
                game.yaw = yaw;
                game.pitch = pitch;
            }
        }
        check(lock >= 0 && (kind == Harrier ? volleys == 2 && hits == 1 : wave >= 0 && !hits),
              "Attack did not resolve as expected");
    }
    puts("Expert bracket, follow-up, mortar and airborne escape checked in both views");
}
