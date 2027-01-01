// Included in App. A room never replaces the local campaign or bank.
FlightHTTP http;
flightroom::Match online;
Game titleGame;

void leaveRoom(RoomView::State next = RoomView::Off, const std::string &message = {}) {
    auto &v = hud.room;
    http.cancel();
    if (!online.token.empty())
        http.post("S1 L " + std::to_string(v.code) + " " + online.token);
    world.partner = nullptr;
    setMode(Mode::Menu);
    if (online.round) game = std::move(titleGame);
    online = {};
    v = {};
    v.state = next;
    v.message = message;
    notes = 0;
    review.clear(hud.reel);
    rewind.reset();
}
void readyRoom() {
    auto &v = hud.room;
    if ((online.phase != 'I' && !v.rematch()) || online.ready) return;
    online.ready = v.pending = true;
    online.after = 0;
    if (!v.rematch()) v.state = RoomView::Result;
    setMode(Mode::Paused);
}
void roomAction(int id) {
    using R = RoomView;
    auto &v = hud.room;
    if (id == OpenMultiplayer && mode == Mode::Menu && !v.active()) {
#ifdef SLIPSTREAM_PLAYTEST
        if (playtest::relay().empty()) {
            terminalToggle();
            hud.console.edit = "flight ";
            hud.console.status = "CHOOSE 1-30   /   5   10   15   20   25   30";
            hud.hot = None;
            return;
        }
#endif
        v.state = R::Lobby;
        hud.hot = None;
        return;
    }
    if (!v.active()) return;
    if (id == RoomBack || id == RoomLeave) {
        leaveRoom(id == RoomLeave || v.state == R::Lobby ? R::Off : R::Lobby);
    } else if (v.state == R::Lobby && id == JoinRoom) {
        v.state = R::Join;
        v.digits.clear();
    } else if ((v.state == R::Lobby && (id == HostRace || id == HostCoop || id == HostSprint)) ||
               (v.state == R::Join && id == RoomConfirm && v.digits.size() == 6)) {
        http.cancel();
        online = {};
        v.state = R::Connecting;
        v.message.clear();
        v.sprint = id == HostSprint;
        http.post(id == RoomConfirm ? "S1 J " + v.digits + " S" :
                  id == HostSprint ? "S1 C S" : id == HostRace ? "S1 C R" : "S1 C C");
    } else if (v.state == R::Join) {
        if (id == RoomErase && !v.digits.empty()) v.digits.pop_back();
        if (id >= RoomDigit0 && id <= RoomDigit9 && v.digits.size() < 6)
            v.digits += char('0' + id - RoomDigit0);
    } else if (id == RoomReady && (v.state == R::Result || v.rematch())) {
        readyRoom();
    } else if (id == RoomRevive && mode == Mode::Running && v.state == R::Flying &&
               v.coop && v.peerDown && !v.pending && !v.reconnecting &&
               game.run.scrap >= 5 && !game.dead && !game.won) {
        // Reserve the cost now. An automatic reload while awaiting the
        // reply cannot spend this scrap too. Only a confirmed V consumes it.
        game.run.scrap -= 5;
        online.reserved = 5;
        online.revive = v.pending = true;
        online.after = 0;
    }
}
bool canPassGun() const {
    int w = game.giftGun();
    auto &r = online.peer.model.run;
    return online.peer.seen && w && !r.owns(w) && !r.second;
}
void passItem(bool gun) {
    if ((!gun || canPassGun()) && game.teamSend(gun ? Game::Team::Gun : Game::Team::Scrap)) {
        online.after = 0;
        notes |= Snap;
    }
}
bool roomKey(SDL_Keycode k) {
    using R = RoomView;
    auto &v = hud.room;
    if (!v.active()) {
        if (mode != Mode::Menu || k != SDLK_p || hud.settings.open || hud.console.open ||
            !hud.command.empty()) return false;
        roomAction(OpenMultiplayer);
        return true;
    }
    if (!v.overlay()) {
        if (mode == Mode::Running && !v.peerDown && v.coop && (k == SDLK_g || k == SDLK_b) &&
            hud.settings.match(k) < 0) {
            passItem(k == SDLK_g);
            return true;
        }
        if (k == SDLK_v && mode == Mode::Running && v.coop && v.peerDown) {
            roomAction(RoomRevive);
            return true;
        }
        return false;
    }
    if (v.state == R::Lobby && k == SDLK_s)
        roomAction(HostSprint);
    else if (k == SDLK_ESCAPE || k == SDLK_AC_BACK)
        roomAction(v.state == R::Down || v.state == R::End || v.state == R::Result ||
                   v.state == R::Countdown ? RoomLeave : RoomBack);
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
        roomAction(v.state == R::Result || v.rematch() ? RoomReady : v.state == R::End ? RoomLeave : RoomConfirm);
    else if (v.state == R::Join) {
        if (k >= SDLK_0 && k <= SDLK_9) roomAction(RoomDigit0 + k - SDLK_0);
        if (k >= SDLK_KP_1 && k <= SDLK_KP_9) roomAction(RoomDigit1 + k - SDLK_KP_1);
        if (k == SDLK_KP_0) roomAction(RoomDigit0);
        if (k == SDLK_BACKSPACE) roomAction(RoomErase);
    }
    return true;
}

void receiveRoom(const flightroom::Frame &f) {
    using R = RoomView;
    auto &v = hud.room;
    auto &m = online;
    // A rival may leave immediately after scoring. Preserve the final
    // tally even if this pilot missed the first results packet.
    const bool finalExit = f.phase == 'X' && v.sprint && f.scores[0] + f.scores[1] == 3;
    if (finalExit) v.rivalLeft = true;
    if (f.phase == 'X' && !finalExit) {
        leaveRoom(R::Error, "Other pilot disconnected.");
        return;
    }
    if (f.phase == 'W') return;
    if (f.round != m.round) {
        if (!m.round) titleGame = game;
        setMode(Mode::Paused);
        m.start(game, v, f);
        review.clear(hud.reel);
        rewind.reset();
        entryWipe = 0;
        world.opening = world.ending = -1;
        v.state = R::Countdown;
    }
    m.peerSuit = f.peerSuit;
    m.peerAge = .001f * f.peerAgeMs;
    const int me = v.seat;
    v.score[0] = f.scores[0]; v.score[1] = f.scores[1];
    v.peerDown = (f.down & (1 << (1 - me))) != 0;
    v.peerReady = (f.ready & (1 << (1 - me))) != 0;
    v.peerScrap = f.scrap;
    v.winner = f.winner;
    if (v.sprint && f.winner >= 0 && v.heat() >= 1 && v.heat() <= 3)
        v.outcomes[v.heat() - 1] = f.winner;
    if (m.peer.receive(f.pose, game)) v.peerDeck = m.peer.model.floor + 1;
    else if (f.pose == "-") v.peerDeck = 0;
    if (m.reserved && (m.sent == 'V' || f.phase != 'G' || !v.peerDown || game.dead || game.won)) {
        if (f.spent[me] <= m.paid) game.run.scrap += m.reserved;
        else notes |= Purchase;
        m.paid = f.spent[me];
        m.reserved = 0;
        m.revive = v.pending = false;
    }
    if (f.revivals[me] > m.received) {
        m.received = f.revivals[me];
        game.run.hearts = max(1, game.run.hearts);
        game.rescue();
        m.reported = false;
        notes |= Saved;
        v.state = R::Flying;
        setMode(Mode::Running);
    }
    bool changed = f.phase != m.phase;
    m.phase = f.phase;
    if (f.phase == 'B') {
        v.countdown = .001f * f.ms;
    } else if (f.phase == 'G') {
        if (changed) {
            v.state = R::Flying;
            setMode(Mode::Running);
        }
        if (f.down & (1 << me)) m.reported = true;
    } else if (f.phase == 'I' || f.phase == 'E' || finalExit) {
        if (changed) {
            world.partner = nullptr;
            bool visit = m.stop(game, v, f);
            if (visit && f.phase == 'I') {
                v.state = R::Flying;
                setMode(f.stage % 2 ? Mode::Shop : Mode::Supplies);
            } else {
                v.state = f.phase == 'I' ? R::Result : R::End;
                setMode(Mode::Paused);
            }
        }
        v.ready = (f.ready & (1 << me)) != 0;
        v.pending = m.ready && !v.ready;
    }
}

void pollRoom(float delta) {
    auto &m = online;
    auto &v = hud.room;
    using R = RoomView;
    if (v.state == R::Lobby || v.state == R::Join || v.state == R::Error ||
        (v.state == R::End && !v.rematch())) return;
    m.after -= delta;
    m.peerAge += delta;
    v.countdown = max(0.f, v.countdown - delta);
    if (v.reconnecting) m.outage += delta;
    int status;
    std::string body;
    if (http.poll(status, body)) {
        if ((status == 0 || status == 429 || status >= 500) && !m.token.empty() && m.outage < 16) {
            v.reconnecting = true;
            m.after = min(2.f, .28f + m.outage * .3f);
        } else if (status == 400 && v.state == R::Connecting && v.digits.size() == 6 && !m.legacyJoin) {
            // Older relays reject the capability suffix before reserving a seat.
            m.legacyJoin = true;
            http.post("S1 J " + v.digits);
            return;
        } else if (status == 400 && v.state == R::Connecting && v.sprint) {
            leaveRoom(R::Error, "Sprint unavailable. Try a full race.");
            return;
        } else if (status != 200) {
            leaveRoom(R::Error, status == 409 ? "Room full. Try another code." :
                      status == 404 || status == 403 ? "Room closed. Check the code." :
                      status == 429 ? "Please wait before trying again." : "Check your connection and try again.");
            return;
        } else {
            v.reconnecting = false;
            m.outage = 0;
            m.packet.clear();
            std::istringstream wire(body);
            std::string magic;
            wire >> magic;
            if (v.state == R::Connecting) {
                char kind;
                std::string token;
                if (magic != "S1" || !(wire >> v.code >> token >> v.seat >> kind >> m.seed) ||
                    token.size() != 32 || token.find_first_not_of("0123456789abcdef") != std::string::npos ||
                    v.seat < 0 || v.seat > 1 || v.code < 100000 || v.code > 999999 ||
                    (kind != 'C' && kind != 'R' && kind != 'S')) {
                    leaveRoom(R::Error, "Unable to open room. Try again.");
                    return;
                }
                m.token = token;
                v.coop = kind == 'C';
                v.sprint = kind == 'S';
                v.state = R::Waiting;
                m.after = 0;
            } else {
                flightroom::Frame reply{};
                if (magic != "S1" || !reply.parse(wire, m.seq) || reply.round < m.round) {
                    leaveRoom(R::Error, "Incompatible room. Check for an update.");
                    return;
                }
                receiveRoom(reply);
                if (v.state == R::Error || (v.state == R::End && !v.rematch())) return;
            }
        }
    }
    if (m.peer.seen && m.phase == 'G') m.peer.blend(game, delta);
    // A disconnected pilot must not keep supplying draft, steering or
    // reach targets while the relay waits for their heartbeat to resume.
    const bool recent = m.peer.seen && m.phase == 'G' && !v.peerDown && m.peerAge < flightroom::Match::stale;
    game.peerLive = recent && !v.reconnecting;
    // Keep an existing seat through an isolated failed HTTP request.
    // No new throws, catches, steering or boarding until a reply arrives.
    game.team.bridge = recent && v.reconnecting && game.aboard();
    if (game.peerLive || game.team.bridge) {
        const auto &other = m.peer.model;
        game.peerPos = other.p;
        game.peerFloor = other.floor;
        game.peerDir = mat3(Y(other.yaw)) * vec3(0, 0, -1);
        game.peerSpeed = other.speed;
    }
    if (http.busy() || m.after > 0 || m.token.empty()) return;
    if (m.packet.empty()) {
        // A retry reuses this exact sequence number, including for revives.
        m.sent = (m.phase == 'I' || v.rematch()) && m.ready ? 'A' :
                 m.phase != 'G' ? 'P' : game.dead && !m.reported ? 'D' :
                 game.won ? 'F' : m.revive ? 'V' : 'P';
        std::ostringstream wire;
        wire << "S1 P " << v.code << ' ' << m.token << ' ' << ++m.seq << ' ' << max(1, m.round)
             << ' ' << m.sent << ' ' << (m.round ? game.run.scrap + m.reserved : 0)
             << ' ' << m.received << ' ' << (m.phase == 'G' ? flightroom::pose(game) : "-");
        // Keep the entire earlier packet intact when talking to a relay
        // without the suit extension. The appearance has no gameplay role.
        if (m.peerSuit >= 0 && world.suitDesign != 0 && m.phase == 'G')
            wire << ' ' << world.suitDesign;
        if (m.phase == 'G' && game.team.sent > m.posted) {
            m.posted = game.team.sent;
            m.firstPost = m.seq;
        }
        m.packet = wire.str();
    }
    http.post(m.packet);
    m.after = m.phase == 'B' ? .06f : m.phase == 'G' ? .08f : .28f;
}
