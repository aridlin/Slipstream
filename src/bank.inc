bko::Bank account;

// The ATM validates PLIK before submitting a withdrawal. The bank rechecks
// the account and run limits, then commits the wallet and account together.
bool transact(bko::Action action, int value) {
    if (mode != Mode::Shop && mode != Mode::Supplies)
        return false;
    bko::Bank next = account;
    auto r = game.run;
    switch (action) {
    case bko::Deposit:
        if (value <= 0 || value > r.walletPLN() || value > std::numeric_limits<int>::max() - next.balance)
            return false;
        next.balance += value;
        r.setWalletPLN(r.walletPLN() - value);
        break;
    case bko::Withdraw:
        if (value <= 0 || value > next.balance || value > bko::limit - r.withdrawn)
            return false;
        next.balance -= value;
        r.setWalletPLN(r.walletPLN() + value);
        r.withdrawn += value;
        break;
    case bko::Buy:
        if (value < 0 || value >= int(bko::perks.size()) || next.has(value) ||
            next.balance < bko::perks[value].price)
            return false;
        next.balance -= bko::perks[value].price;
        next.upgrades |= 1 << value;
        r.perks = next.upgrades;
        break;
    default:
        return false;
    }
    if (hud.console.practice)
        account = next; // Temporary copy. leaveSandbox reloads the untouched profile.
    else if (!writeCheckpoint(r, next))
        return false;
    game.run = r;
    return true;
}

void verifyBank() {
    auto require = [](bool pass, const char *reason) {
        if (!pass)
            throw std::runtime_error(reason);
    };
    require(testing, "Bank test requires offscreen mode");
    // A one-grosz difference must survive conversion in every denomination.
    for (unsigned seed = 0; seed < 8192; ++seed) {
        Run r;
        r.begin(seed, {});
        r.cash = 9;
        auto price = r.money(9);
        r.setWalletPLN(9 * bank::groszPerDollar - 1);
        require(!r.canPay(9) && r.balance() != price, "Underfunded wallet displays full price");
        r.setWalletPLN(r.walletPLN() + 1);
        require(r.canPay(9) && r.balance() == price, "Round trip changed a wallet");
        if (price.ends_with(" zł"))
            require(price == bko::pln(r.walletPLN()), "PLN conversion mismatch");
    }
    begin(1, 1);
    setMode(Mode::Menu);
    act(Play);
    require(!transact(bko::Deposit, 1) && !transact(bko::Withdraw, 1), "ATM in flight");
    game.time = game.elapsed = 10;
    game.won = true;
    game.run.settle(Run::Power);
    finish();
    int total = game.run.walletPLN();
    require(total > bko::limit && !transact(bko::Deposit, total + 1) && !transact(bko::Deposit, 0) &&
                !transact(bko::Withdraw, 1) && !transact(bko::Buy, 0),
            "Invalid ATM transfer");
    auto stale = savedRun;
    require(transact(bko::Deposit, 1) && account.balance == 1 && game.run.walletPLN() == total - 1 &&
                !game.run.canPay(total / bank::groszPerDollar),
            "Grosz accounting");
    require(!stale.write(checkpointFile), "Stale copy replaced account");
    require(transact(bko::Deposit, game.run.walletPLN()) && account.balance == total &&
                game.run.walletPLN() == 0,
            "Deposit all");
    require(transact(bko::Withdraw, 1) && !transact(bko::Withdraw, bko::limit) &&
                transact(bko::Withdraw, bko::limit - 1) && !transact(bko::Withdraw, 1),
            "PLIK run limit");
    act(Home);
    loadCheckpoint();
    act(ContinueRun);
    require(mode == Mode::Shop && game.run.withdrawn == bko::limit && !transact(bko::Withdraw, 1) &&
                account.balance + game.run.walletPLN() == total,
            "Transfer repeated after reload");
    act(Depart);
    game.won = true;
    game.time = game.elapsed = 10;
    finish();
    require(mode == Mode::Supplies && !transact(bko::Withdraw, 1) && transact(bko::Deposit, 1),
            "Supplies bypassed run limit");
    // Fund the permanent-shop fixture. The next transaction writes the lot.
    account.balance = 30000;
    require(transact(bko::Buy, 0) && !transact(bko::Buy, 0) && transact(bko::Buy, 1) &&
                transact(bko::Buy, 2) && account.balance == 8000,
            "Permanent perk settlement");
    act(Heal);
    require(spendLife() && game.run.lives == 2 && savedRun.run.lives == 1, "Lost life did not persist");
    act(Home);
    act(ContinueRun);
    require(game.run.lives == 1 && game.run.withdrawn == bko::limit, "Life or limit restored twice");
    game.run.lives = 0;
    game.floor = -1;
    game.p.y -= 50;
    physics();
    loadCheckpoint();
    require(game.dead && !hud.hasSave && account.balance == 8000 && account.upgrades == 7,
            "Bank did not survive defeat");
    act(Retry);
    require(game.run.lives == 2 && game.run.withdrawn == 0 && game.run.rerollLimit() == 3 &&
                game.run.rerollCost() == 0,
            "Permanent shop upgrades did not carry over");
    auto stockTest = game.run;
    stockTest.cash = 2;
    require(stockTest.buy(3) && stockTest.cash == 2 && stockTest.rerollCost() == 1 && stockTest.buy(3) &&
                stockTest.buy(3) && !stockTest.buy(3) && stockTest.cash == 0,
            "Incorrect upgraded restock cost");
    // Enter an actual shop so its saved inventory and launch kit are valid.
    game.won = true;
    game.time = game.elapsed = 10;
    finish();
    require(mode == Mode::Shop, "No shop after retry");
    auto file = checkpointFile;
    checkpointFile = savefile::utf8(savefile::path(file) / "missing");
    require(!transact(bko::Withdraw, 10) && account.balance == 8000 && !game.run.withdrawn,
            "Failed bank commit changed balances");
    checkpointFile = file;
    account.balance = 80000;
    int remaining = account.balance;
    for (int id = bko::Stash; id < int(bko::perks.size()); ++id) {
        remaining -= bko::perks[id].price;
        require(transact(bko::Buy, id) && !transact(bko::Buy, id) && account.balance == remaining,
                "Repeated permanent purchase");
    }
    clearCheckpoint();
    account = {};
    loadCheckpoint();
    require(account.upgrades == (1 << bko::perks.size()) - 1 && account.balance == remaining,
            "Extended BKO balance or perk lost on reload");
    begin(41, 0);
    Run base;
    base.begin(41, log);
    require(game.run.shields == 1 && game.run.scrap == base.scrap + 3 &&
            game.scrapReach() == game.radius(1.5f) * 1.25f, "Starting gear or glove lost");
    auto assault = game.run;
    assault.stage = 5; // EMP is locked on the introductory flights.
    game.stage(assault, 0);
    Input emp;
    emp.pulse = true;
    game.step(emp);
    require(abs(game.pulseCD - 4.8f) < .001f, "Pulse relay did not shorten recharge");
    auto stop = game.run;
    stop.stage = 5;
    --stop.hearts;
    stop.scrap = 0;
    stop.loaded = false;
    stop.deliver(10, 20, 1);
    require(stop.hearts == stop.capacity && stop.loaded && stop.scrap == 0, "Beacon perk missing");
    stop.stage = 6;
    --stop.hearts;
    stop.deliver(10, 20, 1);
    require(stop.hearts == stop.capacity - 1 && !stop.scrap, "Beacon reward on ordinary leg");
    std::cout << "BKO transfers, run limit, persistence, restocks and rollback passed\n";
}
