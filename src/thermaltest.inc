// Real controls after placement at the outboard fork. Suppress combat
// knockback so the same test pilot can repeat the glide in both climates.
void verifyThermal() {
    auto check = [](bool ok, const char *why) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(why);
    };
    check(testing && !inheritedDisplay, "Updraft test requires its own window");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    for (int leg : {18, 24}) {
        begin(1, 1);
        game.run.stage = leg;
        game.stage(game.run, 1);
        setMode(Mode::Running);
        hud.console.practice = true;
        game.trigger = int(game.fleet.size());
        game.floor = game.last = 4;
        game.p = game.fleet[4].pose.p;
        game.started = true;
        const int before = game.run.scrap;
        const auto label = "work/thermal-" + std::to_string(leg) + "-";
        auto capture = [&](std::string shot) {
            frame(label + shot + ".png");
            check(!game.dead && !rewind.active, "Lost the high route");
        };
        bool climbing = false, crest = false, dive = false;
        for (int n = 0; n < 960 && game.floor <= 4; ++n) {
            vec3 target = game.updraftAt(game.updraft.climbing ? Game::Updraft::height : 0);
            if (game.updraft.crest)
                target = game.fleet[7].pose.p;
            vec3 d = target - game.p;
            float range = glm::length(vec2(d.x, d.z));
            if (range > 4) {
                float yaw = atan2f(-d.x, -d.z);
                game.yaw = n ? moveTo(game.yaw, yaw, .034f) : yaw;
                game.pitch = moveTo(game.pitch, clamp(atan2f(d.y + 1.f, range), -1.32f, .76f), .04f);
            }
            vec3 stick = glm::transpose(mat3(Y(game.yaw))) * d / max(4.f, range);
            input = {};
            input.x = stick.x;
            input.f = -stick.z;
            input.jump = n == 3;
            input.hold = n >= 3;
            input.dive = game.updraft.crest && range < 7.5f;
            physics();
            if (n == 1) {
                capture("launch");
                world.setTheme(4);
                capture("mono");
                world.setTheme(0);
                keydown(SDLK_F9);
                capture("portrait");
                keydown(SDLK_F9);
            }
            if (n == 118) {
                hud.cleanFlight = true;
                capture("approach");
                check(hud.rows.empty(), "Updraft HUD leaked into clean capture");
                hud.cleanFlight = false;
            }
            if (game.updraft.climbing && !climbing) {
                climbing = true;
                capture("catch");
            }
            if (n == 248) {
                world.chase = hud.cleanFlight = true;
                capture("chase");
                world.chase = hud.cleanFlight = false;
            }
            if (game.updraft.crest && !crest) {
                crest = true;
                capture("crest");
            }
            if (n == 482) {
                capture("glide");
                keydown(SDLK_F9);
                capture("tall");
                keydown(SDLK_F9);
            }
            if (game.diving && !dive) {
                dive = true;
                capture("dive");
            }
        }
        check(climbing && crest && dive && game.floor == 7 && game.run.scrap == before + 3,
              "Updraft bypass missed its landing or reward");
        capture("land");
    }
    puts("Valley and storm updraft, glide, dive, salvage, portrait and clean frames passed");
}

// Place the same pilot on real decks on each side of the moving front.
// Recording positions come from the formation, independent of route length.
void verifyStorm() {
    if (!testing || inheritedDisplay)
        throw std::runtime_error("Storm check needs its own test window");
    hud.settings.selectPreset(FlightRules::Standard);
    applyRules();
    begin(1, 1);
    game.run.stage = 27;
    game.stage(game.run, 1);
    setMode(Mode::Running);
    game.started = true;
    game.time = 2 * Game::stormPeriod + .16f - (game.seed % 31) * .1f;
    for (auto &deck : game.fleet)
        deck.update(game.time);
    int index = 0;
    for (float fraction : {.27f, .61f, .88f, .61f}) {
        int best = 0;
        for (int j = 1; j < int(game.fleet.size()) - 1; ++j) {
            if (abs(game.fleet[j].base.z + fraction * game.dist) <
                abs(game.fleet[best].base.z + fraction * game.dist))
                best = j;
        }
        game.floor = game.last = best;
        game.p = game.fleet[best].pose.world({0, 0, 2});
        game.pitch = -.1f;
        game.yaw = 0;
        const float strength = game.stormStrength();
        if ((fraction < .4f && strength != 1) || (fraction > .8f && strength != 0) ||
            (fraction == .61f && (strength <= .05f || strength >= .95f)))
            throw std::runtime_error("Unexpected weather for this deck");
        frame("work/weather-" + std::to_string(++index) + ".png");
        if (glGetError() != GL_NO_ERROR || abs(world.sky.clearing + strength - 1) > .0001f)
            throw std::runtime_error("Sky did not follow weather on deck");
        std::cout << "Flight 27 deck " << best << " storm " << strength << "\n";
    }
    keydown(SDLK_F9);
    frame("work/weather-tall.png");
    if (glGetError() != GL_NO_ERROR || world.w >= world.h)
        throw std::runtime_error("Portrait weather check failed");
}
