void verifyATM() {
    auto require = [](bool pass, const char *reason) {
        if (!pass || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(reason);
    };
    require(testing, "ATM test requires offscreen mode");
    auto dir = std::filesystem::path("work") / ("atm-" + std::to_string(savefile::processId()));
    require(std::filesystem::create_directories(dir), "Cannot create isolated ATM test directory");
    logPath = (dir / "beacon.txt").string();
    scorePath = (dir / "times.txt").string();
    loadCheckpoint();
    account.balance = 15000;
    begin(1, 1);
    game.run.settle(Run::Power);
    game.elapsed = game.time = 10;
    game.started = game.won = true;
    finish();
    auto &a = hud.atm;
    auto press = [&](SDL_Keycode k) {
        SDL_Event e{};
        e.type = SDL_KEYDOWN;
        e.key.keysym.sym = k;
        a.event(e, window, game, [&](bko::Action action, int n) { return transact(action, n); });
    };
    auto type = [&](const std::string &text) {
        for (char c : text)
            press(c);
    };
    auto click = [&](int x, int y) {
        SDL_Event e{};
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = x;
        e.button.y = y;
        a.event(e, window, game, [&](bko::Action action, int n) { return transact(action, n); });
    };
    auto enter = [&] { press(SDLK_RETURN); };
    int initial = game.run.walletPLN();
    keydown(SDLK_a);
    require(mode == Mode::Shop && a.open, "ATM did not open in shop");
    frame("work/atm.png");
    click(400, 339); // Deposit on the touchscreen.
    click(913, 277); // 3 on the physical keypad.
    type(",25");
    frame("work/atm-deposit.png");
    enter();
    require(a.page == ATM::Receipt && account.balance == 15325 && game.run.walletPLN() == initial - 325,
            "ATM fractional deposit failed");
    enter();
    type("w26");
    enter();
    require(a.page == ATM::CashOut && account.balance == 15325, "Withdrawal limit bypassed");
    press(SDLK_BACKSPACE);
    type(".05");
    enter();
    require(a.page == ATM::Pin && !a.code, "Unexpected automatic PLIK");
    click(1174, 764); // Raise the phone.
    require(a.code >= 100000 && a.code <= 999999, "PLIK not issued");
    type("000000");
    enter();
    require(a.page == ATM::Pin && account.balance == 15325 && !game.run.withdrawn, "Wrong PLIK accepted");
    auto valid = std::to_string(a.code);
    SDL_Delay(320);
    type(valid.substr(0, 3));
    frame("work/atm-plik.png");
    type(valid.substr(3));
    click(850, 580); // Enter on the keypad.
    require(a.page == ATM::Receipt && !a.code && account.balance == 15120 && game.run.withdrawn == 205 &&
                game.run.walletPLN() == initial - 120,
            "PLIK withdrawal failed");
    frame("work/atm-receipt.png");
    enter();
    type("w23");
    enter();
    require(a.page == ATM::CashOut, "Cumulative limit bypassed");
    press(SDLK_ESCAPE);
    press(SDLK_u);
    frame("work/atm-upgrades.png");
    press(SDLK_1);
    enter();
    require(a.page == ATM::Receipt && account.has(0) && account.balance == 15120 - bko::perks[0].price,
            "Permanent upgrade failed");
    press(SDLK_ESCAPE);
    press(SDLK_ESCAPE);
    require(!a.open, "ATM failed to close");
    act(Home);
    account = {};
    loadCheckpoint();
    require(account.has(0) && account.balance == 15120 - bko::perks[0].price, "Bank failed to persist");
    act(ContinueRun);
    require(game.run.withdrawn == 205 && game.run.walletPLN() == initial - 120, "Wrong wallet after load");
    setMode(Mode::Supplies);
    keydown(SDLK_a);
    require(a.open && !a.code, "ATM failed to open in supplies");
    press(SDLK_ESCAPE);
    std::filesystem::remove(checkpointFile);
    std::filesystem::remove(logPath);
    std::filesystem::remove(scorePath);
    std::filesystem::remove(dir);
    std::cout << "ATM deposits, PLIK verification, run cap and permanent upgrades passed\n";
}
