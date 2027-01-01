// The same window, prompt, editing keys and touch keyboard as Rookfall.
// Commands that alter a flight detach from all campaign and financial saves.
std::string storedLog, storedScores;
Logbook realBook;
decltype(scores) realScores;
void sandbox() {
    if (hud.console.practice)
        return;
    hud.console.practice = true;
    if (game.convoy.active) {
        game.convoy.ranked = false;
        distanceRun.finished = true;
    }
    telemetry.leave();
    realBook = log;
    realScores = scores;
    storedLog.swap(logPath);
    storedScores.swap(scorePath);
    checkpointFile.clear();
    savedRun = {};
    hud.hasSave = false;
}
void leaveSandbox() {
    if (!hud.console.practice)
        return;
    hud.console.practice = false;
    log = realBook;
    scores = realScores;
    logPath.swap(storedLog);
    scorePath.swap(storedScores);
    loadCheckpoint();
}
// Stage both entrances to the same manoeuvre. These exercises live in
// the console sandbox and never register a room, a win, or a score.
void crewDrill(int role) {
    sandbox();
    Run r;
    r.begin(1, {});
    r.stage = 12;
    game.rules = {};
    game.stage(r, 1);
    game.trigger = 99;
    game.linked = game.peerLive = game.team.dual = true;
    game.team.drill = role;
    game.started = true;
    if (role == Game::Team::Pilot) {
        game.p.y += 7;
        game.floor = -1;
        auto &e = *game.spawn(Gunship, 1, 4);
        e.encounter = 3;
        e.pos = game.p + vec3(0, 1.19f, -.82f);
        game.rideOn(int(&e - game.foes.data()));
        game.rideTime = .45f;
        game.pitch = -.06f;
    } else {
        game.team.other = {Game::Team::Pilot, 3, 1, Game::Team::fuelTime, vec3(0, 0, -12)};
        game.peerPos = game.p + vec3(3.f, 8.f, -11.f);
        game.pitch = .61f;
        game.yaw = -.21f;
    }
    game.run.lives = game.run.rewindLimit = 0;
    hud.cleanFlight = false;
    world.chase = false;
    rewind.reset();
    review.clear(hud.reel);
    setMode(Mode::Running);
}

void drillPartner() {
    auto &peer = online.peer.model;
    peer.team.seat = game.team.other;
    peer.team.mount = .4f;
    peer.p = game.peerPos;
    peer.floor = peer.section = -1;
    peer.velocity = peer.team.seat.v;
    peer.yaw = peer.onRail() ? .34f : 0.f;
    peer.roll = peer.team.seat.bank();
    peer.time = game.time;
    peer.spinning = peer.onRail() && game.team.otherShots > 0 && game.team.otherShots < 7;
    peer.shotFX = peer.spinning ? .05f : 0.f;
    peer.rotaryClock = game.team.otherShots * 8;
}

void terminalToggle() {
    auto &c = hud.console;
    c.open = !c.open;
    hud.pad.clear();
    c.edit.clear();
    c.pressed = -1;
    c.help = false;
    c.status = c.practice ? "PRACTICE    /    EXIT TO RETURN" : "TYPE HELP FOR COMMANDS";
    hud.command.clear();
    cancelReset();
    input = {};
    acc = 0;
}
void executeCommand() {
    auto &c = hud.console;
    auto cmd = c.edit;
    c.edit.clear();
    c.help = false;
    if (cmd == "help" || cmd == "help scenes" || cmd == "help run" || cmd.empty()) {
        c.help = true;
        c.status = "SLIPSTREAM    /    COMMANDS";
        return;
    }
    if (cmd == "exit" || cmd == "return to menu") {
        terminalToggle();
        act(Home);
        return;
    }
    if (cmd == "aurelia" || cmd == "theft") {
        terminalToggle();
        blackSun();
        if (cmd == "theft")
            skipOpening();
        return;
    }
    if (cmd == "soniic" || cmd == "falcon" || cmd == "sova") {
        selected = cmd == "soniic" ? Avatar::Sonic : cmd == "falcon" ? Avatar::Peregrine : Avatar::Sova;
        world.chase = false;
        terminalToggle();
        return;
    }
    if (cmd == "pilot" || cmd == "gunner") {
        terminalToggle();
        crewDrill(cmd == "pilot" ? Game::Team::Pilot : Game::Team::Gunner);
        return;
    }
    if (cmd == "heal" || cmd == "refill") {
        if ((mode != Mode::Running && !(mode == Mode::Paused && resume == Mode::Running)) || game.dead || rewind.active) {
            c.status = "USE DURING A FLIGHT";
            return;
        }
        sandbox();
        if (cmd == "heal")
            game.run.hearts = game.run.capacity;
        else {
            game.run.loaded = true;
            game.pulseCD = 0;
            game.yb = 1;
        }
        terminalToggle();
        return;
    }
    int stage = cmd=="floormart"?3:cmd=="missile"?5:cmd=="boss"?stages:cmd == "gunship" ? 12 : cmd == "ending" ? stages : cmd == "next" ? min(stages, game.run.stage + 1) : 0;
    if (cmd.starts_with("floor ") || cmd.starts_with("flight ")) {
        auto n = cmd.substr(cmd.find(' ') + 1);
        if (!n.empty() && n.size() <= 2 && n.find_first_not_of("0123456789") == std::string::npos)
            stage = std::stoi(n);
    }
    if (stage < 1 || stage > stages) {
        c.status = "UNKNOWN COMMAND    /    HELP";
        return;
    }
    terminalToggle();
    sandbox();
    Run r;
    r.begin(game.run.root, log);
    r.tender = game.run.tender;
    r.stage = stage;
    review.clear(hud.reel);
    rewind.reset();
    updateLoadout(r);
    game.stage(r, game.difficulty);
    setMode(Mode::Running);
    if(cmd=="floormart"){
        game.run.cash=55;
        game.run.restock();
        game.shop=true;
        setMode(Mode::Shop);
    }
    if(cmd=="missile"){
        r.begin(1,{});
        r.stage=5;
        updateLoadout(r);
        game.stage(r,0);
        game.run.scrap=3;
    }
    if(cmd=="boss"){
        game.run.capacity=game.run.hearts=6;
        game.run.unlock(RailLance);
        game.syncHands();
        game.started=true;
    }
    if (cmd == "gunship") {
        game.trigger = 99;
        game.spawn(Gunship, 1, 3, true);
        game.run.scrap = 3;
    }
    if (cmd == "ending") {
        game.floor = game.last = int(game.fleet.size()) - 1;
        game.won = game.started = true;
        game.p = game.fleet.back().pose.world({0, 0, 1});
        game.time = game.elapsed = 16;
        finish();
    }
}
bool consoleKey(SDL_Keycode k) {
    auto &c = hud.console;
    if (k == SDLK_BACKQUOTE) {
        terminalToggle();
        return true;
    }
    if (!c.open)
        return false;
    if (k == SDLK_ESCAPE)
        terminalToggle();
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
        executeCommand();
    else if (k == SDLK_BACKSPACE) {
        if (!c.edit.empty())
            c.edit.pop_back();
    } else if (c.edit.size() < 31 &&
               ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE))
        c.edit += char(k);
    return true;
}
