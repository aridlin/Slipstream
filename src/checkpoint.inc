std::string checkpointFile;
checkpoint::State savedRun;
std::mt19937 replayCurrencies{0x534c4950u};

void loadCheckpoint() {
    hud.hasSave = false;
    account = {};
    savedRun = {};
    if (logPath.empty()) {
        checkpointFile.clear();
        return;
    }
    checkpointFile = (std::filesystem::path(logPath).parent_path() / "bko-v1.save").string();
    if (!savedRun.read(checkpointFile))
        return;
    account = savedRun.account;
    if (!savedRun.active)
        return;
    // A shutdown between the beacon and run commits can leave an older
    // launch on disk. A banked delivery must never be repeatable.
    const auto &book = savedRun.run.book;
    if (log.parts > book.parts || log.convoys > book.convoys || log.bestStage > book.bestStage)
        return;
    hud.hasSave = true;
    hud.savedStage = savedRun.run.stage;
}
// Commit one immutable snapshot of the account and optional resumable run.
bool commitCheckpoint(checkpoint::State state) {
    state.revision = savedRun.revision;
    if (checkpointFile.empty() || !state.write(checkpointFile))
        return false;
    savedRun = state;
    account = state.account;
    hud.hasSave = state.active;
    hud.savedStage = state.run.stage;
    return true;
}
bool writeCheckpoint(const Run &run, bko::Bank funds) {
    if (game.dead)
        return false;
    bool aboard = mode == Mode::Shop || mode == Mode::Supplies;
    if (!aboard && (mode != Mode::Running || game.time != 0))
        return false;
    checkpoint::State state{run,       game.difficulty, game.attempt,  aboard, game.elapsed,
                            game.time, game.shopTime,   game.perfects, funds,  true};
    if (!aboard && run.leg() == 1 && run.stage > 1 && run.lives == 2) {
        // Snapshot the equipment and medical choice taken from this beacon.
        state.anchored = true;
        state.anchor = run;
    } else if (savedRun.anchored && savedRun.run.root == run.root && savedRun.run.tender == run.tender &&
               run.stage >= savedRun.anchor.stage) {
        state.anchored = true;
        state.anchor = savedRun.anchor;
        // Transfers cross timelines. Reflect them in the fallback wallet
        // while purchases made after the anchor belong to this timeline.
        auto &a = state.anchor;
        int withdrawal = run.withdrawn - savedRun.run.withdrawn;
        int deposit = max(0, funds.balance - account.balance);
        a.setWalletPLN(max(0, a.walletPLN() + withdrawal - deposit));
        a.withdrawn = run.withdrawn;
        a.perks = funds.upgrades;
    }
    return commitCheckpoint(state);
}
void saveCheckpoint() {
    if (!checkpointFile.empty() && !writeCheckpoint(game.run, account))
        std::cerr << "Could not save this run\n";
}
bool spendLife() {
    if (checkpointFile.empty())
        return testing;
    auto state = savedRun;
    if (!state.active || state.aboard || state.run.root != game.run.root ||
        state.run.tender != game.run.tender || state.run.stage != game.run.stage || state.run.lives <= 0)
        return false;
    --state.run.lives;
    return commitCheckpoint(state);
}
bool restoreBeacon() {
    if (!savedRun.anchored || savedRun.run.root != game.run.root || savedRun.run.tender != game.run.tender ||
        savedRun.anchor.stage > game.run.stage)
        return false;
    auto state = savedRun;
    state.run = state.anchor;
    state.run.book = log;
    state.attempt++;
    state.aboard = false;
    state.elapsed = state.time = state.shopTime = 0;
    state.perfects = 0;
    if (!commitCheckpoint(state)) {
        std::cerr << "Could not restore the time beacon\n";
        // Preserve the last accepted save if another instance owns it.
        loadCheckpoint();
    }
    return true;
}
void clearCheckpoint() {
    hud.hasSave = false;
    if (checkpointFile.empty())
        return;
    checkpoint::State closed;
    closed.account = account;
    if (!commitCheckpoint(closed))
        std::cerr << "Could not clear this run\n";
}
void resumeCheckpoint() {
    if (mode != Mode::Menu)
        return;
    loadCheckpoint();
    if (!hud.hasSave)
        return;
    auto &s = savedRun;
    // Profile and best times are independent. Never overwrite either from a save.
    s.run.book = log;
    game.stage(s.run, s.difficulty);
    rewind.reset();
    game.attempt = s.attempt;
    notes = 0;
    wait = 0;
    if (!s.aboard) {
        setMode(Mode::Running);
        return;
    }
    // stage() clears contract counters. Restore the exact settlement and
    // shop instead of calling deliver() or restock() for a second time.
    game.run = s.run;
    game.elapsed = s.elapsed;
    game.time = s.time;
    game.shopTime = s.shopTime;
    game.perfects = s.perfects;
    game.won = game.started = true;
    for (auto &craft : game.fleet)
        craft.old = craft.pose = craft.at(s.time);
    game.last = game.floor = int(game.fleet.size()) - 1;
    game.p = game.fleet.back().pose.world({0, 0, 1});
    setMode(s.run.stage % 2 ? Mode::Shop : Mode::Supplies);
}

void verifyCheckpoint() {
    auto require = [](bool pass, const char *reason) {
        if (!pass)
            throw std::runtime_error(reason);
    };
    require(testing, "Checkpoint test requires offscreen mode");
    auto dir = std::filesystem::path("work") / ("checkpoint-" + std::to_string(getpid()));
    require(std::filesystem::create_directories(dir), "Cannot create isolated checkpoint test directory");
    logPath = (dir / "beacon.txt").string();
    scorePath = (dir / "times.txt").string();
    loadCheckpoint();
    require(!hud.hasSave, "Unexpected existing checkpoint");
    // Fixture produced by the version 2 writer. Continue it, then save in the
    // new format without changing the displayed currency or grosz balance.
    std::ofstream(checkpointFile, std::ios::binary)
        << "SLIP-BKO 1 87 418 0 4144515155\n"
           "SLIP-RUN 2 4081411448 2 1 3 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 0 1 0 0 0 0 0 0 0 13 0 0 0 0 0 2 7 0 "
           "1906692518\n";
    loadCheckpoint();
    act(ContinueRun);
    require(mode == Mode::Running && game.run.stage == 3 && game.run.root == 0xf3456578u &&
                game.run.tender == game.run.root && game.run.balance() == bank::price(game.run.root, 13, 7) &&
                game.run.walletPLN() == 13 * bank::groszPerDollar + 7 && account.balance == 418,
            "Older run changed currency or funds");
    saveCheckpoint();
    loadCheckpoint();
    require(hud.hasSave && savedRun.revision == 88 && savedRun.run.tender == game.run.tender,
            "Older checkpoint migration failed");
    act(Home);
    std::ofstream(scorePath) << "27 16.25\n";
    readProfile();
    begin(0xf3456578u, 2);
    act(Play);
    auto original = game.run.money(1);
    auto route = game.seed;
    act(Retry);
    auto ticket = game.run.tender;
    require(game.seed == route && game.run.money(1) != original && savedRun.run.tender == ticket,
            "Retry should keep the route and draw a different currency");
    auto reload = [&](Mode expected, int stage) {
        act(Home);
        act(Next);
        log = {};
        scores.clear();
        readProfile();
        loadCheckpoint();
        require(hud.hasSave && hud.savedStage == stage, "Saved stage missing");
        act(ContinueRun);
        require(mode == expected && game.run.stage == stage && game.run.root == 0xf3456578u &&
                    game.difficulty == 2 && game.seed == game.run.nextSeed(),
                "Wrong flight restored");
        require(game.run.tender == ticket, "Currency changed on continue");
        require(scores[27] == 16.25f && log.parts == game.run.book.parts, "Profile changed on load");
    };
    auto arrive = [&] {
        game.started = game.won = true;
        game.time = game.elapsed = game.goal() * .831f;
        game.perfects = 4;
        game.run.settle(Run::Power);
        finish();
    };
    game.time = 13;
    game.run.settle(Run::Power);
    reload(Mode::Running, 1);
    require(!game.time && !game.run.cash && !game.run.completed, "Restart repeated a contract");
    arrive();
    auto earned = game.run.cash;
    auto clock = game.run.clock;
    reload(Mode::Shop, 1);
    require(game.won && game.elapsed == clock && game.run.cash == earned && log.parts == 3,
            "Delivery repeated on restore");
    act(BuyA);
    int balance = game.run.cash;
    reload(Mode::Shop, 1);
    require(game.run.gun == 2 && game.run.offers[0] == -1 && game.run.cash == balance && balance < earned,
            "Purchase not saved");
    act(Shuffle);
    auto offers = game.run.offers;
    reload(Mode::Shop, 1);
    require(game.run.offers == offers && game.run.reshuffles == 1 && game.run.cash == balance - 2,
            "Reroll not saved");
    act(Depart);
    reload(Mode::Running, 2);
    require(game.weapon == 2 && !game.run.completed && game.run.clock == clock, "Gear lost on restart");
    game.run.loaded = false;
    game.run.scrap = 1;
    arrive();
    reload(Mode::Supplies, 2);
    require(!game.run.loaded && game.run.scrap == 1, "Lost RPG state");
    act(Salvage);
    reload(Mode::Running, 3);
    require(game.run.loaded && !game.run.scrap, "Supply duplicated or lost");
    for (int stage = 3; stage <= stages; ++stage) {
        arrive();
        if (stage < stages) {
            if (stage % interval == 0) {
                require(game.run.lives == 2, "Time beacon did not recharge");
                frame("work/beacon-" + std::to_string(stage) + ".png");
            }
            act(Depart);
            if (stage % interval == 0) {
                require(savedRun.anchored && savedRun.anchor.stage == stage + 1, "Missing beacon");
                int money = game.run.walletPLN(), total = account.balance, used = game.run.withdrawn;
                int gear = game.run.upgrades;
                arrive();
                require(transact(bko::Deposit, 201) && transact(bko::Withdraw, 100), "Beacon transfers");
                act(Depart);
                game.run.lives = game.run.saves = 0;
                game.floor = -1;
                game.p.y -= 50;
                physics();
                require(game.dead && hud.hasSave && hud.savedStage == stage + 1, "Durable checkpoint lost");
                for (int j = 0; j < 80; ++j)
                    physics();
                require(mode == Mode::Lost, "Missing anchored defeat");
                if (stage == 5)
                    frame("work/anchor.png");
                if (stage == 15) {
                    act(Home);
                    loadCheckpoint();
                    act(ContinueRun);
                } else
                    keydown(SDLK_RETURN);
                require(mode == Mode::Running && game.run.stage == stage + 1 && game.run.lives == 2 &&
                            game.run.upgrades == gear && game.run.walletPLN() == money - 101 &&
                            game.run.withdrawn == used + 100 && account.balance == total + 101,
                        "Anchor duplicated money or gear");
                game.run.lives = 0;
            }
        }
    }
    loadCheckpoint();
    require(!hud.hasSave && mode == Mode::Finish && !savedRun.active, "Victory retained checkpoint");
    act(Retry);
    game.run.saves = 1;
    game.floor = -1;
    game.p.y -= 50;
    physics();
    require(!game.dead && (game.flags & Saved) && std::filesystem::exists(checkpointFile),
            "Automatic rescue cleared the save");
    act(Retry);
    game.run.saves = 0;
    game.run.lives = 0;
    game.floor = -1;
    game.p.y -= 50;
    physics();
    loadCheckpoint();
    require(game.dead && !hud.hasSave && !savedRun.active, "Defeat retained checkpoint");

    act(Retry);
    act(Home);
    loadCheckpoint();
    require(hud.hasSave, "Retry not saved");
    auto valid = savedRun.encode();
    ++log.convoys;
    loadCheckpoint();
    require(!hud.hasSave, "Accepted a checkpoint already superseded by a delivery");
    --log.convoys;
    auto unknown = valid;
    unknown.replace(0, 10, "SLIP-BKO 2");
    savedRun.run.offers[0] = Count;
    require(!savedRun.write(checkpointFile), "Accepted invalid save state");
    checkpoint::State rollback;
    require(rollback.read(checkpointFile) && rollback.encode() == valid,
            "Failed write damaged previous save");
    auto corrupt = valid;
    corrupt[13] = corrupt[13] == '9' ? '8' : '9';
    for (auto &data : {valid.substr(0, 20), unknown, corrupt, savedRun.encode(), std::string(2000, 'x')}) {
        std::ofstream(checkpointFile, std::ios::binary) << data;
        loadCheckpoint();
        require(!hud.hasSave, "Accepted invalid checkpoint");
    }
    std::filesystem::remove(checkpointFile);
    log = {};
    loadCheckpoint();
    verifyBank();
    std::filesystem::remove(checkpointFile);
    std::filesystem::remove(logPath);
    std::filesystem::remove(scorePath);
    std::filesystem::remove(dir);
    std::cout << "Checkpoint restart, shop, supplies, final outcomes and corruption checks passed\n";
}
