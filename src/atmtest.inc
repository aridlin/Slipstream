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
    // Reproduce the fifth flight and the exact wallet from the KMF report.
    // Use real button hits and reload from disk after each boundary.
    preview = true;
#ifdef SLIPSTREAM_PLAYTEST
    require(std::string(profileName(true)) == "Slipstream-095-test-preview", "Missing playtest preview profile");
#else
    require(std::string(profileName(true)) == "Slipstream-preview", "Missing preview profile");
#endif
    preview = false;
    require(std::string(profileName(true)) != profileName(false), "Merged campaign profiles");
    Run fifth;
    fifth.begin(740, log);
    fifth.perks = account.upgrades;
    fifth.stage = 5;
    fifth.lives = 0;
    fifth.pendingGun = Shotgun;
    fifth.pickupStage = 7;
    fifth.cash = 27;
    for (unsigned ticket = 0; ticket < 8192; ++ticket)
        if (bank::price(ticket, 27) == "12499 KMF") {
            fifth.tender = ticket;
            break;
        }
    game.stage(fifth, 1);
    setMode(Mode::Running);
    saveCheckpoint();
    require(hud.hasSave && hud.savedStage == 5 && !hud.saveFailed, "Flight five not saved at entry");
    game.floor = -1;
    game.p.y -= 50;
    physics();
    for (int i = 0; i < 80; ++i)
        physics();
    require(mode == Mode::Lost && hud.hasSave && hud.savedStage == 5, "Lost fifth approach");
    frame("work/fifth-retry.png");
    keydown(SDLK_RETURN);
    require(mode == Mode::Running && !game.time && !game.run.lives && game.run.stage == 5 &&
                game.run.root == fifth.root && game.run.pendingGun == Shotgun,
            "Fifth retry changed seed, rewinds or equipment");
    game.started = game.won = true;
    game.elapsed = game.time = game.goal() * 2;
    finish();
    require(mode == Mode::Shop && game.run.lives == 2 && game.run.walletPLN() == 11259 &&
                game.run.balance() == "12499 KMF", "KMF wallet conversion changed");
    const auto prior = account.balance;
    keydown(SDLK_a);
    click(400, 339);
    click(610, 415); // MAX
    frame("work/kmf-max.png");
    {
        savefile::ProfileLock busy(checkpointFile);
        enter();
        require(a.page == ATM::CashIn && account.balance == prior && game.run.walletPLN() == 11259 &&
                    hud.saveFailed, "Busy profile changed KMF balance");
    }
    click(400, 562); // Retry the same amount
    require(a.page == ATM::Receipt && account.balance == prior + 11259 && !game.run.walletPLN() &&
                !hud.saveFailed, "KMF MAX deposit failed");
    frame("work/kmf-receipt.png");
    act(Home);
    account = {};
    log = {};
    loadCheckpoint();
    act(ContinueRun);
    require(mode == Mode::Shop && game.run.stage == 5 && account.balance == prior + 11259 &&
                !game.run.walletPLN() && game.run.lives == 2 && game.run.pendingGun == Shotgun,
            "Fifth stop or bank did not survive reload");
    frame("work/fifth-autosave.png");

    // Go through the same finger-to-pointer dispatch as a tap on a phone.
    auto touch = [&](float x, float y) {
        for (auto type : {SDL_FINGERDOWN, SDL_FINGERUP}) {
            SDL_Event e{};
            e.type = type;
            e.tfinger.fingerId = 1;
            e.tfinger.x = x / 1440.f;
            e.tfinger.y = y / 810.f;
            require(!touchEvent(e), "ATM touch was not forwarded");
            a.event(e, window, game, [&](bko::Action action, int n) { return transact(action, n); });
        }
    };
    keydown(SDLK_a);
    press(SDLK_u);
    press(SDLK_RIGHT);
    frame("work/atm-upgrades-2.png");
    touch(615, 575); // Next
    frame("work/atm-upgrades-3.png");
    click(400, 490);
    require(a.page == ATM::Review, "Last upgrade was not selectable");
    press(SDLK_ESCAPE);
    touch(400, 490);
    enter();
    int remaining = prior + 11259 - bko::perks[bko::Depot].price;
    require(a.page == ATM::Receipt && account.has(bko::Depot) && account.balance == remaining,
            "Back lost the selected upgrade page");
    enter();
    press(SDLK_u);
    click(260, 575); // Previous
    click(400, 300);
    enter();
    remaining -= bko::perks[bko::Stash].price;
    require(a.page == ATM::Receipt && account.has(bko::Stash) && account.balance == remaining,
            "Second page addressed the wrong account slot");
    enter();
    frame("work/atm-upgrades-owned.png");
    press(SDLK_u);
    press(SDLK_KP_9);
    enter();
    require(a.page == ATM::Review && account.balance == remaining, "Owned upgrade charged twice");
    press(SDLK_ESCAPE);
    press(SDLK_ESCAPE);
    press(SDLK_ESCAPE);
    require(!a.open, "Cannot leave upgrade pages");
    act(Depart);
    act(Home);
    loadCheckpoint();
    act(ContinueRun);
    require(mode == Mode::Running && game.run.stage == 6 && savedRun.anchored &&
                game.run.root == fifth.root && account.balance == remaining && !game.run.walletPLN() &&
                account.has(bko::Shipments) && account.has(bko::Stash) && account.has(bko::Depot),
            "Beacon failed to restore sixth launch");
    std::cout << "Flight five retry, 12499 KMF MAX, busy rollback, stop and flight six reload passed\n";
    std::filesystem::remove(checkpointFile);
    std::filesystem::remove(logPath);
    std::filesystem::remove(scorePath);
    std::filesystem::remove(dir);
    std::cout << "ATM deposits, PLIK verification, run cap and permanent upgrades passed\n";
}
