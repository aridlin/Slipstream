std::string checkpointFile;
checkpoint::State savedRun;
std::mt19937 replayCurrencies{0x534c4950u};

bool bookDirty = false;
void persistBook() {
    if (!bookDirty || logPath.empty())
        return;
    std::ostringstream out;
    out << log.parts << " " << log.convoys << " " << log.bestStage << "\n";
    if (out && savefile::write(logPath, out.str()))
        bookDirty = false;
    else
        std::cerr << "Could not save beacon progress\n";
}
void loadCheckpoint() {
    // Loads following a failed delivery, a practice run or a resume must
    // use the pinned slot, even if a second instance changed its preference.
    if (!campaigns.empty() && !hud.console.practice) {
        bindSlot(hud.slots.current,inspectSlot(hud.slots.current));
        return;
    }
    // A failed settlement may have advanced only the in-memory counters.
    // Reload the committed mirror before comparing it to the last good run.
    if (bookDirty && !logPath.empty()) {
        log = {};
        readProfile();
    }
    bookDirty = false;
    hud.hasSave = false;
    hud.saveFailed = false;
    account = {};
    savedRun = {};
    if (logPath.empty()) {
        checkpointFile.clear();
        return;
    }
    checkpointFile = savefile::utf8(savefile::path(logPath).parent_path() / "bko-v1.save");
    if (!savedRun.read(checkpointFile, hud.settings.rules.peaceful)) {
        std::error_code error;
        hud.saveFailed = std::filesystem::exists(savefile::path(checkpointFile), error) || bool(error);
        return;
    }
    account = savedRun.account;
    if (savedRun.unreadable) {
        hud.saveFailed = true;
        return;
    }
    if (!savedRun.active && !savedRun.closedBook)
        return;
    // A shutdown between the beacon and run commits can leave an older
    // launch on disk. A banked delivery must never be repeatable.
    const auto &book = savedRun.run.book;
    if (log.parts > book.parts || log.convoys > book.convoys || log.bestStage > book.bestStage)
        return;
    // A shutdown after the atomic run commit can leave the mirror behind.
    // Recover the exact ledger without paying contracts a second time.
    if (log.parts < book.parts || log.convoys < book.convoys || log.bestStage < book.bestStage) {
        log = book;
        bookDirty = true;
        persistBook();
    }
    if (!savedRun.active)
        return;
    hud.hasSave = true;
    hud.savedStage = savedRun.run.stage;
}
// Commit one immutable snapshot of the account and optional resumable run.
bool commitCheckpoint(checkpoint::State state) {
    state.revision = savedRun.revision;
    state.sourceBytes = savedRun.sourceBytes;
    if (checkpointFile.empty() || !state.write(checkpointFile)) {
        hud.saveFailed = true;
        return false;
    }
    hud.saveFailed = false;
    persistBook();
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
    if (!aboard && run.leg() == 1 && run.stage > 1 && run.lives == run.rewindLimit && !run.excessSpent) {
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
    if (hud.school.open || hud.room.active() || game.convoy.active) return;
    if (!checkpointFile.empty() && !writeCheckpoint(game.run, account)) {
        hud.saveFailed = true;
        std::cerr << "Could not save this run\n";
    }
}
bool spendLife() {
    if (checkpointFile.empty())
        return testing;
    auto state = savedRun;
    if (!state.active || state.aboard || state.run.root != game.run.root ||
        state.run.tender != game.run.tender || state.run.stage != game.run.stage || game.run.lives <= 0)
        return false;
    state.run.rewindLimit = game.run.rewindLimit;
    state.run.excessSpent = 0;
    state.run.lives = game.run.lives - 1;
    return commitCheckpoint(state);
}
bool restoreBeacon() {
    // Reaching a fifth flight protects its launch. A failed approach
    // must not erase that checkpoint or grant a free refill. Only the
    // delivery restores the selected charge limit and promotes the following launch.
    if (game.run.beacon() && savedRun.active && !savedRun.aboard &&
        savedRun.run.stage == game.run.stage && savedRun.run.root == game.run.root &&
        savedRun.run.tender == game.run.tender) {
        auto state = savedRun;
        state.run.rewindLimit = game.run.rewindLimit;
        state.run.excessSpent = game.run.excessSpent;
        state.run.lives = 0;
        ++state.attempt;
        if (!commitCheckpoint(state))
            loadCheckpoint();
        return true;
    }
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
    // Keep the last delivery recoverable even if the mirror write fails
    // immediately after a victory closes the active run.
    closed.closedBook = true;
    closed.run.book = log;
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
    game.rules = hud.settings.rules;
    updateLoadout(s.run);
    game.stage(s.run, s.difficulty);
    review.clear(hud.reel);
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
    if (game.rules.peaceful && s.run.stage % 2)
        for (int id : game.run.offers)
            if (id >= 0 && !game.run.canOrder(id)) {
                game.run.restock();
                break;
            }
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
    auto dir = savefile::path("work/checkpoint-Łódź-東京-" + std::to_string(savefile::processId()));
    require(std::filesystem::create_directories(dir), "Cannot create isolated checkpoint test directory");
    logPath = savefile::utf8(dir / "beacon.txt");
    scorePath = savefile::utf8(dir / "times.txt");
    loadCheckpoint();
    require(!hud.hasSave, "Unexpected existing checkpoint");
    require(savefile::path(checkpointFile) == dir / "bko-v1.save", "Profile path lost Unicode characters");
    {
        savefile::ProfileLock writer(checkpointFile);
        require(writer && !savedRun.write(checkpointFile) && !savedRun.revision,
                "Concurrent checkpoint writer acquired the profile lock");
    }
    // Real version 3/4 snapshots predate supply trials. A version 4 anchor
    // and its current launch must both migrate without inventing a reward.
    {
        const char *legacy3 =
            "SLIP-BKO 1 7 3275 0 3338801469\n"
            "SLIP-RUN 3 19 0 1 11 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 2 0 0 "
            "1234 4127967660\n";
        const char *legacy4 =
            "SLIP-BKO 1 7 3275 0 3338801469\n"
            "SLIP-RUN 4 19 0 1 12 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 1 1 0 0 0 0 0 0 0 0 0 0 0 0 0 2 0 0 "
            "1234 1 19 0 1 11 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 2 0 0 "
            "361462853\n";
        checkpoint::State state;
        require(savefile::write(checkpointFile, legacy3, false) && state.read(checkpointFile) &&
                    state.active && state.run.stage == 11 && state.run.tender == 1234 && !state.run.kit &&
                    !state.anchored && state.encode(3) == legacy3,
                "Version 3 migration changed a launch");
        require(savefile::write(checkpointFile, legacy4, false) && state.read(checkpointFile) &&
                    state.active && state.run.stage == 12 && state.anchored && state.anchor.stage == 11 &&
                    !state.run.kit && !state.anchor.kit && state.encode(4) == legacy4,
                "Version 4 migration changed a beacon");
        state.run.kit = Run::KitCount - 1;
        state.anchor.kit = Run::FirstTrial;
        require(state.write(checkpointFile), "Failed to migrate a beacon with a trial reward");
        checkpoint::State restored;
        require(restored.read(checkpointFile) && restored.active && restored.anchored &&
                    restored.encode() == state.encode() && restored.run.kit == Run::KitCount - 1 &&
                    restored.anchor.kit == Run::FirstTrial && restored.account.balance == 3275,
                "Trial rewards did not survive a checkpoint");
        restored.aboard = true;
        restored.run.offers.fill(-1);
        require(!restored.valid(), "A trial continued into the supply hold");
        restored.run.deliver(10, 10, 0);
        require(!restored.run.kit && restored.valid() && restored.anchor.kit == Run::FirstTrial,
                "Delivery removed the beacon trial or kept the active one");
        restored.anchor.kit = Run::KitCount;
        require(!restored.valid(), "Invalid trial in a beacon");
        state.run.kit = Run::BloodPrice;
        require(!state.valid(), "Immediate reward saved as a trial");
    }
    // Previous releases sold the shotgun at Lev's first stop.
    {
        checkpoint::State old, restored;
        old.revision = 8;
        old.active = old.aboard = true;
        old.run.begin(111, {});
        old.run.cash = 21;
        old.run.reshuffles = 1;
        old.run.offers = {Scatter, -1, Rail};
        require(savefile::write(checkpointFile, old.encode(), false) && restored.read(checkpointFile) &&
                restored.active && restored.run.offers[0] > Rail && restored.run.offers[1] == -1 &&
                restored.run.offers[2] == Rail && restored.run.cash == 21 && restored.run.reshuffles == 1 &&
                restored.write(checkpointFile), "Legacy shotgun offer was not migrated safely");
        old.run.offers = {-1, -1, Rail};
        old.run.unlock(Shotgun);
        require(savefile::write(checkpointFile, old.encode(6), false) && restored.read(checkpointFile) &&
                restored.active && restored.run.owns(Shotgun) && restored.run.owns(Riveter) &&
                restored.run.cash == 21, "Previously purchased shotgun lost");
    }
    // A paid order must survive an exit, automatic pickup, another sale
    // and a second order. The beacon should retain its earlier inventory.
    {
        checkpoint::State sale;
        auto &r=sale.run;
        r.begin(7321,{});
        r.stage=3;
        r.airburst=true;
        r.cash=80;
        r.restock();
        sale.active=sale.aboard=true;
        sale.revision=19;
        int price=r.cost(Scatter);
        require(r.buy(0) && r.pendingGun==Shotgun && !r.second && r.pickupStage==7 &&
                r.cash==80-price && sale.valid(),"Order did not reserve a slot");
        auto reload=[&](int version=checkpoint::State::format){
            checkpoint::State result;
            auto raw=sale.encode(version);
            require(savefile::write(checkpointFile,raw,false) && result.read(checkpointFile) &&
                    result.active && result.encode(version)==raw,"Order failed to round trip");
            sale=result;
        };
        reload();
        require(r.pendingGun==Shotgun && r.airburst,"Lost module or order");
        // Pre-counter saves were allowed to sell support gear here.
        r.offers = {Sails, Capacitor, LongReach};
        checkpoint::State restored;
        require(savefile::write(checkpointFile, sale.encode(), false) && restored.read(checkpointFile) &&
                restored.active && restored.run.pendingGun == Shotgun && restored.run.pickupStage == 7 &&
                restored.run.cash == 80 - price && !restored.run.buy(0) && !restored.run.buy(3) &&
                restored.run.offers == std::array<int, 3>{-1, -1, -1},
                "Old Floormart inventory replaced an order or sold support gear");
        sale = restored;
        r.stage=5;
        r.pickup();
        require(!r.second && r.pendingGun,"Early delivery");
        r.stage=7;
        r.deliver(10,12,0);
        require(r.gun==Shotgun && r.second==Riveter && !r.pendingGun && !r.canOrder(Coil),"Pickup failed");
        r.handsOut=3;
        reload();
        require(r.leftGun()==Shotgun && r.rightGun()==Riveter,"Hands lost at checkpoint");
        int cash=r.cash;
        require(r.sell(2) && !r.sell(1) && r.cash==cash+2 && r.buy(0) && r.pendingGun==ArcCaster,
                "Same-stop resale and reorder failed");
        reload();
        require(r.gun==Shotgun && !r.second && r.pickupStage==11,"Replacement order lost");
        r.stage=11;
        r.deliver(12,13,0);
        require(r.gun==ArcCaster && r.second==Shotgun && r.sell(1) && r.gun==Shotgun,"Wrong hand sold");
        reload(6);
        require(r.second==Riveter && !r.airburst && r.gun==Shotgun,"Version 6 loadout migration failed");
    }
    // Fixture produced by the version 2 writer. Continue it, then save in the
    // new format without changing the displayed currency or grosz balance.
    std::ofstream(savefile::path(checkpointFile), std::ios::binary)
        << "SLIP-BKO 1 87 418 0 4144515155\n"
           "SLIP-RUN 2 4081411448 2 1 3 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 0 1 0 0 0 0 0 0 0 13 0 0 0 0 0 2 7 0 "
           "1906692518\n";
    loadCheckpoint();
    act(ContinueRun);
    require(mode == Mode::Running && game.run.stage == 3 && game.run.root == 0xf3456578u &&
                game.run.tender == game.run.root && game.run.balance() == bank::price(game.run.root, 13, 7) &&
                game.run.walletPLN() == 13 * bank::groszPerDollar + 7 && account.balance == 418 &&
                !game.run.kit,
            "Older run changed currency or funds");
    auto stale = savedRun;
    saveCheckpoint();
    require(!stale.write(checkpointFile) && stale.revision == 87, "Stale profile replaced a newer revision");
    loadCheckpoint();
    require(hud.hasSave && savedRun.revision == 88 && savedRun.run.tender == game.run.tender,
            "Older checkpoint migration failed");
    act(Home);
    std::ofstream(savefile::path(scorePath)) << "27 16.25\n";
    readProfile();
    begin(0xf3456578u, 2);
    act(Play);
    auto original = game.run.money(1);
    auto route = game.seed;
    act(Retry);
    auto ticket = game.run.tender;
    require(game.seed != route && game.run.money(1) != original && savedRun.run.tender == ticket,
            "Full reset should roll a new seed and currency");
    const auto nextRoute = game.run.root;
    act(Home);
    const auto posted = game.run.root;
    keydown(SDLK_j);
    require(posted != nextRoute && game.run.root == posted && savedRun.run.root == posted,
            "New Run did not use the fresh route shown in the menu");
    ticket = game.run.tender;
    auto reload = [&](Mode expected, int stage) {
        act(Home);
        act(Next);
        log = {};
        scores.clear();
        readProfile();
        loadCheckpoint();
        require(hud.hasSave && hud.savedStage == stage, "Saved stage missing");
        act(ContinueRun);
        require(mode == expected && game.run.stage == stage && game.run.root == posted &&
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
    // A single N press during pause or either stop must not destroy a run.
    for (auto screen : {Mode::Paused, Mode::Shop, Mode::Supplies}) {
        auto before = savedRun.revision;
        setMode(screen);
        keydown(SDLK_n);
        require(mode == screen && before == savedRun.revision && game.run.root == posted,
                "Seed shortcut overwrote an active flight");
    }
    setMode(Mode::Running);
    {
        savefile::ProfileLock busy(checkpointFile);
        arrive();
        require(hud.saveFailed && bookDirty && hud.hasSave, "Failed delivery concealed prior launch");
    }
    act(Home);
    act(ContinueRun);
    require(mode == Mode::Running && !hud.saveFailed && !game.run.cash && game.run.root == posted &&
                game.run.stage == 1 && !log.parts, "Uncommitted delivery hid the previous save");
    arrive();
    auto earned = game.run.cash;
    auto clock = game.run.clock;
    reload(Mode::Shop, 1);
    require(game.won && game.elapsed == clock && game.run.cash == earned && log.parts == 3,
            "Delivery repeated on restore");
    act(BuyA);
    int balance = game.run.cash;
    reload(Mode::Shop, 1);
    require(game.run.gun == RailLance && game.run.offers[0] == -1 && game.run.cash == balance && balance < earned,
            "Purchase not saved");
    act(Shuffle);
    auto offers = game.run.offers;
    reload(Mode::Shop, 1);
    require(game.run.offers == offers && game.run.reshuffles == 1 && game.run.cash == balance - 2,
            "Reroll not saved");
    act(Depart);
    reload(Mode::Running, 2);
    require(game.weapon == RailLance && !game.run.completed && game.run.clock == clock, "Gear lost on restart");
    game.run.loaded = false;
    game.run.scrap = 1;
    arrive();
    reload(Mode::Supplies, 2);
    require(!game.run.loaded && game.run.scrap == 1, "Lost RPG state");
    Run expected = game.run;
    require(expected.takeSupply(1), "Second supply choice unavailable");
    act(Salvage);
    reload(Mode::Running, 3);
    require(game.run.loaded == expected.loaded && game.run.scrap == expected.scrap &&
                game.run.hearts == expected.hearts && game.run.shields == expected.shields &&
                game.run.saves == expected.saves && game.run.lives == expected.lives &&
                game.run.kit == expected.kit,
            "Supply duplicated or lost");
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
                int gear = game.run.upgrades, trial = game.run.kit;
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
                            game.run.upgrades == gear && game.run.kit == trial &&
                            game.run.walletPLN() == money - 101 && game.run.withdrawn == used + 100 &&
                            account.balance == total + 101,
                        "Anchor duplicated money or gear");
                game.run.lives = 0;
            }
        }
    }
    const auto victories = log.convoys;
    require(savefile::remove(logPath), "Cannot simulate interrupted final mirror write");
    log = {};
    loadCheckpoint();
    require(!hud.hasSave && mode == Mode::Finish && !savedRun.active && victories &&
                log.convoys == victories && log.bestStage == stages && !bookDirty,
            "Victory retained checkpoint or lost its final delivery");
    act(Retry);
    game.run.saves = 1;
    game.floor = -1;
    game.p.y -= 50;
    physics();
    require(!game.dead && (game.flags & Saved) && std::filesystem::exists(savefile::path(checkpointFile)),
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
    auto future = valid;
    future.replace(future.find("SLIP-RUN "), 10, "SLIP-RUN 999");
    for (auto &data : {future, valid.substr(0, valid.size() - 3)}) {
        require(savefile::write(checkpointFile, data, false), "Cannot stage unreadable run");
        loadCheckpoint();
        require(hud.saveFailed && !hud.hasSave && savedRun.unreadable &&
                savedRun.account.balance == rollback.account.balance && !rollback.write(checkpointFile),
                "Unreadable run could be replaced on automatic story entry");
    }
    auto corrupt = valid;
    corrupt[13] = corrupt[13] == '9' ? '8' : '9';
    for (auto &data : {valid.substr(0, 20), unknown, corrupt, savedRun.encode(), std::string(2000, 'x')}) {
        std::ofstream(savefile::path(checkpointFile), std::ios::binary) << data;
        loadCheckpoint();
        require(!hud.hasSave, "Accepted invalid checkpoint");
    }
    require(savefile::remove(checkpointFile), "Could not remove test save");
    log = {};
    loadCheckpoint();
    verifyBank();
    require(savefile::remove(checkpointFile), "Could not remove test save");
    require(savefile::remove(logPath) && savefile::remove(scorePath) && std::filesystem::remove(dir),
            "Profile writes left temporary files or locks");
    std::cout << "Checkpoint restart, shop, supplies, final outcomes and corruption checks passed\n";
}
