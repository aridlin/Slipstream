void verifyCrossing() {
    if (!testing)
        throw std::runtime_error("Run the crossing test offscreen");
    auto require = [](bool pass, const char *label) {
        if (!pass)
            throw std::runtime_error(label);
    };
    {
        Settings previous, restored;
        previous.keys[Settings::Jump] = SDLK_BACKQUOTE;
        previous.keys[Settings::Board] = SDLK_SPACE;
        std::stringstream config;
        previous.graph = true;
        previous.limitIndex = 3;
        previous.write(config);
        restored.read(config);
        require(restored.graph && restored.limit() == 120, "Frame options lost");
        require(restored.keys[Settings::Board] == SDLK_SPACE &&
                    restored.keys[Settings::Jump] == Settings::defaults[Settings::Board],
                "Backtick migration failed");
        restored.capture = Settings::Jump;
        restored.assign(SDLK_BACKQUOTE);
        require(restored.reserved, "Console key allowed as a flight binding");
    }
    // The mouse buttons follow the two hands through every draw/stow
    // combination, including taps that start and end between physics ticks.
    {
        const auto snapshot = game;
        const auto saved = input;
        const auto keys = hud.settings.keys;
        const auto touch = hud.pad.enabled;
        hud.settings.keys = Settings::defaults;
        hud.pad.enabled = false;
        auto click = [&](int button) {
            input = {};
            runKey(-button);
            sampleBindings();
            return input;
        };
        game.run.stage = 7;
        game.run.gun = Riveter;
        game.run.second = Shotgun;
        game.run.handsOut = 3;
        game.syncHands();
        auto l = click(SDL_BUTTON_LEFT), r = click(SDL_BUTTON_RIGHT);
        require(l.fire && !l.altFire && !l.grab && !r.fire && r.altFire && !r.grab, "Dual triggers");
        runKey(SDLK_1);
        require(game.rightOnly(), "Right hand draw");
        l = click(SDL_BUTTON_LEFT);
        r = click(SDL_BUTTON_RIGHT);
        require(l.grab && !l.fire && !l.altFire && game.grabHands(l) == 1 &&
                !r.grab && r.fire && !r.altFire && !game.grabHands(r), "Right-only gun");
        require(hud.gripKey(game) == HUD::cap("LMB") && hud.triggerKey(game) == HUD::cap("RMB"),
                "Right-only hand prompts");
        game.step(l);
        require(!(game.flags & Fire), "Left grip fired right gun");
        game.step(r);
        require((game.flags & Fire) && game.altCool && !game.cool, "Right trigger failed");
        runKey(SDLK_2);
        l = click(SDL_BUTTON_LEFT);
        r = click(SDL_BUTTON_RIGHT);
        require(!game.weapon && game.grabHands(l) == 1 && game.grabHands(r) == 2, "Unarmed grips");
        runKey(SDLK_1);
        l = click(SDL_BUTTON_LEFT);
        r = click(SDL_BUTTON_RIGHT);
        require(l.fire && !l.grab && !r.fire && !r.altFire && r.grab && game.grabHands(r) == 2,
                "Left-only gun");
        // Resolve a remapped press after the loadout changes on the same tick.
        input = {};
        hud.settings.keys[Settings::Fire] = -SDL_BUTTON_X1;
        runKey(-SDL_BUTTON_X1);
        runKey(SDLK_1);
        runKey(SDLK_2);
        sampleBindings();
        require(game.rightOnly() && input.grab && !input.fire &&
                hud.gripKey(game) == HUD::cap("MOUSE 4"), "Remapped left hand");
        game = snapshot;
        input = saved;
        hud.settings.keys = keys;
        hud.pad.enabled = touch;
    }
    auto cmd = [&](std::string value) {
        if (!hud.console.open)
            keydown(SDLK_BACKQUOTE);
        for (char key : value)
            keydown(key);
        keydown(SDLK_RETURN);
    };
    {
        cmd("gunship");
        require(game.foes[0].kind == Gunship && game.foes[0].hp && hud.console.practice, "Gunship exercise");
        keydown(SDLK_F3);
        for (int n = 0; n < 12; ++n) {
            advance(.02f);
            // Sample the replay's 20 ms step. A software renderer may
            // exceed the 500 ms pause threshold between real frames.
            hud.history.last = SDL_GetPerformanceCounter() - SDL_GetPerformanceFrequency() / 50;
            frame(n == 11 ? "work/performance.png" : "");
        }
        require(hud.history.used && glGetError() == GL_NO_ERROR, "Frame graph");
        keydown(SDLK_F3);
        cmd("exit");
        for (int kind = Harrier; kind <= Scythe; ++kind) {
            cmd("flight 9");
            game.trigger = 99;
            game.pitch = .03f;
            auto &e = *game.spawn(kind, 1.f, 4);
            for (int j = 0; j < 238; ++j)
                game.step({});
            frame(std::string("work/") + e.name() + ".png");
            require(glGetError() == GL_NO_ERROR, "Attack render");
            cmd("exit");
        }
        // Enter through a real grab. The camera, fire and escape use live input.
        cmd("flight 12");
        game.trigger = 99;
        game.p.y += 7;
        game.floor = -1;
        game.started = true;
        auto &heli = *game.spawn(Gunship, 1.f, 4);
        heli.pos = game.p + vec3(1.7f, 1.52f, -3.6f);
        Input hand;
        hand.grab = true;
        game.step(hand);
        require(game.inCabin(), "Cabin grip");
        for (int n = 0; n < 75; ++n)
            game.step({});
        frame("work/gunship-cabin.png");
        Input fire;
        fire.fire = true;
        for (int n = 0; n < 60 && heli.pilot; ++n)
            game.step(fire);
        require(!heli.pilot, "Pilot aim");
        Input tear;
        tear.board = true;
        for (int n = 0; n < 38; ++n)
            game.step(tear);
        frame("work/gunship-pull.png");
        for (int n = 0; n < 28; ++n)
            game.step(tear);
        require(heli.stolen && game.run.rotary, "Cannon extraction");
        Input escape;
        escape.jump = true;
        game.step(escape);
        for (int n = 0; n < 26; ++n)
            game.step(tear);
        require(game.ride == -1 && game.spinning, "Bailout");
        frame("work/gunship-boost.png");
        cmd("exit");
    }
    cmd("floormart");
    require(mode==Mode::Shop && game.run.floormart(),"Market command");
    frame("work/floormart.png");
    require(checkpointFile.empty() && transact(bko::Deposit, 100) && account.balance == 100,
            "Practice bank is not isolated");
    keydown(SDLK_1);
    require(game.run.pendingGun==Shotgun && !game.run.second,"Delayed order");
    frame("work/floormart-reserved.png");
    {
        auto &r = game.run;
        const int paid = r.cash;
        keydown(SDLK_r);
        keydown(SDLK_2);
        require(r.cash == paid && r.pendingGun == Shotgun && !r.reshuffles, "Reserved counter took payment");
        r.stage = 7;
        r.pickup();
        r.restock();
        frame("work/floormart-full.png");
        keydown(SDLK_1);
        keydown(SDLK_r);
        require(r.gun == Shotgun && r.second == Riveter && !r.pendingGun && r.cash == paid,
                "Gun counter charged a full loadout");
        keydown(SDLK_5);
        require(!r.second && r.takingOrders() && r.cash == paid + 2, "Right-hand sale failed");
        r.stage = 27;
        r.restock();
        keydown(SDLK_1);
        require(r.pendingGun && r.pickupStage == 29, "Last order missed the pickup counter");
        r.stage = 29;
        r.pickup();
        r.restock();
        frame("work/floormart-pickup.png");
        require(!r.pendingGun && r.second == Shotgun && !r.canReroll() && !r.canOrder(Scatter),
                "Final pickup counter opened new orders");
    }
    cmd("boss");
    for(int i=0;i<380;++i) game.step({});
    require(game.bossShielded() && game.lockout(),"Boss did not approach");
    game.pitch=.095f;
    frame("work/cathedral.png");
    cmd("missile");
    Input catchRocket;
    catchRocket.jump=true;
    game.step(catchRocket);
    for(int j=0;j<1450 && game.foes[0].remaining()>.56f;++j) game.step({});
    catchRocket.board=true;
    game.step(catchRocket);
    catchRocket.jump=false;
    for(int j=0;j<270 && game.panelProgress<.73f;++j) game.step(catchRocket);
    require(game.panelOpen(),"Missile hatch");
    frame("work/missile-hatch.png");
    for(int j=0;j<65;++j) game.step(catchRocket);
    require(game.run.airburst,"Missile module lost");
    frame("work/module.png");
    cmd("exit");
    cmd("help");
    require(hud.console.help && hud.console.open, "Console did not open");
    frame("work/console.png");
    cmd("floor 30");
    require(mode == Mode::Running && game.run.stage == 30 && hud.console.practice && !hud.console.open,
            "Jump failed");
    auto before = game.time;
    keydown(SDLK_BACKQUOTE);
    advance(.04f);
    require(before == game.time, "Console advanced play");
    cmd("aurelia");
    require(world.room == 0, "Room command failed");
    keydown(SDLK_SPACE);
    require(hud.offer.active(), "Room skip bypassed the tutorial");
    keydown(SDLK_ESCAPE);
    keydown(SDLK_n);
    keydown(SDLK_ESCAPE);
    keydown(SDLK_SPACE);
    advance(.38f);
    frame();
    hud.pad.enabled = true;
    auto poke = [&](int type, int id, float x, float y) {
        SDL_Event finger{};
        finger.type = type;
        finger.tfinger.fingerId = id;
        finger.tfinger.x = x / hud.width;
        finger.tfinger.y = y / 810;
        touchEvent(finger);
    };
    for (float width : {1050.f, 1080.f, 1296.f, 1440.f, 1890.f})
        hud.pad.buttons(width, [&](int role, float x, float y, float radius, const std::string &) {
            for (vec2 delta : {vec2(0), vec2(-.73f, 0), vec2(.73f, 0), vec2(0, -.73f), vec2(0, .73f)})
                require(hud.pad.roleAt(vec2(x, y) + delta * radius, width) == role,
                        "Touch face overlaps another control");
        });
    const auto w = hud.width;
    using S = Settings;
    auto button = [&](S::Bind role, int type, int id) {
        bool hit = false;
        hud.pad.buttons(w, [&](int action, float x, float y, float, const std::string &) {
            if (action == role) {
                hit = true;
                poke(type, id, x, y);
            }
        });
        require(hit, "Required touch action missing");
    };
    {
        const auto snapshot = game;
        const auto savedInput = input;
        const bool chase = world.chase;
        auto tap = [&](S::Bind role) {
            button(role, SDL_FINGERDOWN, 16);
            button(role, SDL_FINGERUP, 16);
        };
        tap(S::Camera);
        require(world.chase != chase, "Touch camera");
        tap(S::Camera);
        game.run.stage = 3;
        game.run.unlock(Harpoon);
        game.run.handsOut = 3;
        game.syncHands();
        button(S::Fire, SDL_FINGERDOWN, 16);
        input = {};
        sampleBindings();
        require(input.fire && input.altFire, "Touch dual fire");
        button(S::Fire, SDL_FINGERUP, 16);
        input = {};
        tap(S::Swap);
        require(!game.run.leftGun() && game.run.rightGun(), "Touch left stow");
        input = {};
        tap(S::Fire);
        sampleBindings();
        require(input.fire && !input.altFire && !input.grab, "Touch right-only fire");
        input = {};
        tap(S::Grab);
        sampleBindings();
        require(input.grab && !input.fire && game.grabHands(input)==1, "Touch left grip");
        input = {};
        tap(S::RightGun);
        require(!game.run.leftGun() && !game.run.rightGun(), "Touch right stow");
        tap(S::Swap);
        require(game.run.leftGun() && !game.run.rightGun(), "Touch left draw");
        game.ride = 0;
        game.foes[0].kind = Dart;
        game.rideLength = 2;
        game.rideTime = .3f;
        game.run.airburst = false;
        button(S::Board, SDL_FINGERDOWN, 16);
        for (int tick = 0; tick < int(1.3f / timestep); ++tick) {
            input = {};
            sampleBindings();
            game.extractModule(input);
        }
        button(S::Board, SDL_FINGERUP, 16);
        require(game.run.airburst, "Touch USE did not hold through panel removal");
        game = snapshot;
        game.floor = game.mantle = game.ride = -1;
        game.run.airburst = game.run.loaded = true;
        game.velocity.y = -10;
        game.fallGrace = Game::fallWindow;
        input = {};
        tap(S::Rocket);
        tap(S::Rocket);
        for (int tick = 0; tick < 10; ++tick) {
            sampleBindings();
            require(input.rocket == (tick < 2), "Two RPG taps coalesced or repeated");
            game.missileTick(input);
            input = {};
        }
        require(game.recoveryFX > 0 && game.velocity.y > 0, "Touch airburst missed its rescue window");
        game = snapshot;
        input = savedInput;
    }
    poke(SDL_FINGERDOWN, 1, 145, 460);
    button(S::Jump, SDL_FINGERDOWN, 2);
    button(S::Fire, SDL_FINGERDOWN, 3);
    button(S::Grab, SDL_FINGERDOWN, 4);
    require(!hud.console.open, "Four fingers must not interrupt a flight");
    sampleBindings();
    require(input.f > .8f && input.jump && input.hold && input.fire && input.grab, "Touch controls failed");
    frame("work/touch.png");
    auto yaw = game.yaw;
    poke(SDL_FINGERMOTION, 3, w - 150, 465);
    require(game.yaw != yaw, "Could not aim while firing");
    for (int id = 1; id <= 4; id++)
        poke(SDL_FINGERUP, id, 1, 1);
    require(!hud.pad.down(TouchPad::Move) && !hud.pad.down(Settings::Grab), "Stuck touch");
    button(S::Grab, SDL_FINGERDOWN, 8);
    keydown(SDLK_BACKQUOTE);
    poke(SDL_FINGERUP, 8, 1, 1);
    keydown(SDLK_ESCAPE);
    sampleBindings();
    require(!input.grab && !hud.pad.down(S::Grab), "Opening console left grip held");
    button(S::TimeSlip, SDL_FINGERDOWN, 11);
    button(S::Dash, SDL_FINGERDOWN, 12);
    require(input.dash && hud.pad.down(S::TimeSlip), "Echo burst buttons conflicted");
    SDL_Event lost{};
    lost.type = SDL_WINDOWEVENT;
    lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    touchEvent(lost);
    require(!input.dash && !hud.pad.down(S::TimeSlip), "Stuck action on focus loss");
    button(S::Pause, SDL_FINGERDOWN, 9);
    poke(SDL_FINGERUP, 9, 1, 1);
    require(mode == Mode::Paused, "Pause tap failed");
    for (int id = 1; id <= 4; id++)
        poke(SDL_FINGERDOWN, id, w * .5f, 452);
    require(hud.console.open && mode == Mode::Paused, "Pause console gesture failed");
    for (int id = 1; id <= 4; id++)
        poke(SDL_FINGERUP, id, w * .5f, 452);
    cmd("heal");
    require(!hud.console.open && mode == Mode::Paused && game.run.hearts == game.run.capacity,
            "Paused heal failed");
    cmd("ending");
    require(mode == Mode::Finish && world.ending == 0, "Extraction didn't start");
    for (int j = 0; j < 519; ++j) {
        if (j % 30 == 0 || j == 495)
            frame("work/return-" + std::to_string(j) + ".png");
        advance(1.f / 30);
    }
    require(world.ending < 0 && mode == Mode::Finish, "Results lost");
    frame("work/extraction.png");
    cmd("exit");
    require(!hud.console.practice && mode == Mode::Menu && !log.convoys && !account.balance, "Practice affected progress");
    frame();
    // Start the gesture on the actual play button. A stray first tap
    // must not launch a new campaign or overwrite a save.
    poke(SDL_FINGERDOWN, 1, 196, 631);
    require(hud.hot == Play && mode == Mode::Menu, "Menu committed on finger down");
    for (int id = 2; id <= 4; id++)
        poke(SDL_FINGERDOWN, id, 100 + 50 * id, 502);
    for (int id = 1; id <= 4; id++)
        poke(SDL_FINGERUP, id, 196, 631);
    require(hud.console.open && mode == Mode::Menu, "Menu gesture triggered action");
    cmd("help");
    frame("work/touch-console.png");
    require(!hud.console.keys.empty(), "Keyboard missing");
    auto k = hud.console.keys.front();
    poke(SDL_FINGERDOWN, 4, 3 * k.x + 15, 3 * k.y + 15);
    poke(SDL_FINGERUP, 4, 3 * k.x + 15, 3 * k.y + 15);
    require(hud.console.edit == "1" && glGetError() == GL_NO_ERROR, "Console key failed or GL error");
    keydown(SDLK_ESCAPE);
    poke(SDL_FINGERDOWN, 5, 196, 631);
    poke(SDL_FINGERUP, 5, 196, 631);
    require(mode == Mode::Running && !hud.pad.pressing, "Single tap failed to start");
    std::cout << "Shared console, simultaneous controls, room, extraction and sandbox exit passed\n";
}
