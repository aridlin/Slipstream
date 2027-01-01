// End-to-end test built separately from the shipping executable. Override
// SLIPSTREAM_ROOM_URL at compile time for a private development endpoint.
#ifndef SLIPSTREAM_ROOM_URL
#error Supply the local test room URL
#endif
#define main standaloneEntry
#include "../src/main.cpp"
#undef main
#include <cassert>
#include <thread>
using R = RoomView;

int main() {
    App a, b;
    a.init(1701, 0, true);
    b.testing = true;
    b.begin(1902, 2);
    a.hud.hasSave = true;
    a.savedRun.run.root = 8765;
    auto waitFor = [&](auto condition) {
        for (int n = 0; n < 1800 && !condition(); ++n) {
            for (auto *app : {&a, &b}) {
                if (app->hud.room.active()) app->pollRoom(.01f);
                if (app->hud.room.state == R::Error && !condition()) throw std::runtime_error(app->hud.room.message);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (!condition()) {
            for (auto *app : {&a, &b})
                std::cerr << "State " << app->hud.room.state << ", phase " << app->online.phase
                          << ", stage " << app->game.run.stage << ", mode " << int(app->mode) << "\n";
            throw std::runtime_error("Room timeout");
        }
    };
    auto flying = [&] {
        return a.mode == Mode::Running && b.mode == Mode::Running &&
               a.online.peer.seen && b.online.peer.seen;
    };
    auto start = [&](int action) {
        a.keydown(SDLK_p);
        assert(a.hud.room.state == R::Lobby);
        a.act(action);
        waitFor([&] { return a.hud.room.state == R::Waiting; });
        b.act(OpenMultiplayer);
        b.act(JoinRoom);
        for (char c : std::to_string(a.hud.room.code)) b.keydown(SDLK_0 + c - '0');
        b.keydown(SDLK_RETURN);
        waitFor(flying);
        assert(a.game.seed == b.game.seed && a.game.fleet.size() == b.game.fleet.size());
        assert(a.game.run.lives == 0 && b.game.run.lives == 0);
        a.keydown(SDLK_r);
        assert(!a.resetPressed);
    };
    auto fall = [](App &app) {
        app.game.floor = -1;
        app.game.p.y = -100.f;
        app.physics();
        assert(app.game.dead && app.hud.room.state == R::Down);
    };
    auto finish = [](App &app) {
        auto &g = app.game;
        g.started = true;
        g.floor = g.last = int(g.fleet.size()) - 1;
        g.p = g.fleet.back().pose.world({0,0,0});
        app.physics();
        assert(g.won);
    };
    auto next = [&] {
        for (auto *app : {&a, &b}) app->keydown(SDLK_RETURN);
        waitFor(flying);
        assert(a.online.round == b.online.round);
    };
    auto leave = [&] {
        a.act(RoomLeave);
        waitFor([&]{return b.hud.room.state == R::Error;});
        b.act(RoomLeave);
        assert(a.game.run.root == 1701 && b.game.run.root == 1902);
        assert(a.hud.hasSave && a.savedRun.run.root == 8765);
    };
    start(HostCoop);
    assert(a.game.run.scrap == 5 && b.game.run.scrap == 5);
    b.game.p.z -= 6;
    waitFor([&] { return glm::distance(a.online.peer.model.p, a.game.p) > 4; });
    waitFor([&] { return a.game.team.capable && b.game.team.capable && a.game.aimingAlly(24); });
    a.keydown(SDLK_b);
    a.keydown(SDLK_b);
    assert(a.game.run.scrap == 4);
    waitFor([&] { return b.game.team.receiveFX > 0 && a.game.team.ack == 1; });
    for (int n = 0; n < 80; ++n) {
        a.physics();
        b.physics();
    }
    assert(b.game.run.scrap == 6 && a.game.run.scrap == 4);
    a.game.run.unlock(Shotgun);
    a.game.syncHands();
    waitFor([&] { return a.game.aimingAlly(24) && a.canPassGun(); });
    a.keydown(SDLK_g);
    assert(!a.game.run.owns(Shotgun));
    waitFor([&] { return b.game.team.received == 2 && a.game.team.ack == 2; });
    for (int n = 0; n < 34; ++n) {
        a.physics();
        b.physics();
    }
    a.pollRoom(.01f);
    a.frame("work/room-throw.png");
    for (int n = 0; n < 50; ++n) {
        a.physics();
        b.physics();
    }
    assert(b.game.run.owns(Shotgun) && b.game.run.scrap == 6);
    // Reconnected snapshots repeat the same serial without reapplying a transfer.
    waitFor([&] { return a.online.peer.model.run.owns(Shotgun); });
    assert(b.game.team.receiveFX == 0);
    b.game.run.gun = Riveter;
    b.game.run.second = 0;
    b.game.syncHands();
    a.frame("work/room-flight.png");
    assert(glGetError() == GL_NO_ERROR);
    fall(a);
    waitFor([&] { return b.hud.room.peerDown; });
    a.frame("work/room-spectate.png");
    b.game.run.scrap = 4;
    b.keydown(SDLK_v);
    assert(!b.hud.room.pending && b.game.run.scrap == 4);
    b.game.run.scrap = 5;
    b.keydown(SDLK_v);
    b.keydown(SDLK_v);
    waitFor([&] {return flying() && !b.hud.room.pending;});
    assert(a.game.floor >= 0 && !a.game.dead && b.game.run.scrap == 0 && a.online.received == 1);
    assert(a.game.damage > 0 && b.online.paid == 5);
    finish(b);
    waitFor([&] { return a.mode == Mode::Shop && b.mode == Mode::Shop; });
    a.frame("work/room-shop.png");
    assert(b.hud.room.winner == 1 && a.hud.room.winner == 1);
    next();
    assert(a.game.run.stage == 2);
    fall(b);
    waitFor([&] { return a.hud.room.peerDown; });
    finish(a);
    waitFor([&] { return a.hud.room.state == R::Result && b.hud.room.state == R::Result; });
    assert(a.hud.room.message.starts_with("SUPPLIES SKIPPED"));
    a.frame("work/room-skip.png");
    next();
    assert(a.game.run.stage == 3 && !b.game.dead);
    // Two hits against one seeded wave, sent repeatedly. One missing packet
    // must not lose damage and repeated snapshots must not multiply it.
    auto &g = a.game;
    g.started = b.game.started = true;
    a.physics();
    b.physics();
    auto &target = g.foes[0];
    assert(target.encounter == 0 && target.hp == 2);
    g.primaryHit(target, 1);
    waitFor([&]{ return b.game.allyHits[0] == 1; });
    b.physics();
    b.physics();
    assert(b.game.foes[0].hp == 1);
    b.game.primaryHit(b.game.foes[0], 1);
    waitFor([&]{ return g.allyHits[0] == 2; });
    a.physics();
    assert(!target.hp && g.run.kills == 0 && b.game.run.kills == 1);
    // Give each seat an order due at this Floormart counter.
    for (auto *app : {&a, &b}) {
        app->game.run.pendingGun = Shotgun;
        app->game.run.pickupStage = 3;
    }
    fall(b);
    waitFor([&] { return a.hud.room.peerDown; });
    finish(a);
    waitFor([&] { return a.hud.room.state == R::Result && b.hud.room.state == R::Result; });
    for (auto *app : {&a, &b}) {
        assert(app->game.run.owns(Shotgun) && !app->game.run.pendingGun);
        assert(app->hud.room.message.ends_with("SHOTGUN COLLECTED"));
    }
    a.frame("work/room-floor.png");
    leave();
    std::cout << "Co-op, shared damage, five-scrap revive, supplies skip, Floormart and leave passed\n";
    start(HostRace);
    b.game.p.z -= 7;
    b.game.speed = 16;
    waitFor([&] { return a.game.peerSpeed > 15 && glm::distance(a.game.peerPos, a.game.p) > 5; });
    a.game.velocity = {0, 0, -13};
    a.physics();
    assert(a.game.current == Game::Draft && !a.game.linked);
    a.frame("work/room-draft.png");
    finish(a);
    waitFor([&] { return a.mode == Mode::Shop && b.mode == Mode::Shop; });
    assert(a.hud.room.score[0] == 1 && b.hud.room.score[0] == 1 && !b.hud.room.score[1]);
    next();
    fall(a);
    fall(b);
    waitFor([&] { return a.hud.room.state == R::Result && b.hud.room.state == R::Result; });
    assert(a.hud.room.winner == -1);
    next();
    assert(a.game.run.stage == 2 && b.game.run.stage == 2 && a.hud.room.score[0] == 1);
    finish(b);
    waitFor([&] { return a.mode == Mode::Supplies && b.mode == Mode::Supplies; });
    assert(a.hud.room.score[1] == 1 && b.hud.room.score[1] == 1);
    leave();
    std::cout << "Race points, retry, disconnect and solo isolation passed\n";
    for (auto *app : {&a, &b})
        app->game.endless(0, 1, {});
    auto exchange = [&](App &app, bool posting, int expected) {
        auto &g = app.game;
        app.distanceRun.query(g, posting);
        waitFor([&] {
            app.distanceRun.poll(g);
            return !app.distanceRun.connection.busy();
        });
        assert(g.convoy.world == expected);
    };
    exchange(a, false, 0);
    a.game.elapsed = 35;
    a.game.convoy.metres = 571;
    exchange(a, true, 571);
    exchange(b, false, 571);
    b.game.elapsed = 16;
    b.game.convoy.metres = 257;
    exchange(b, true, 571);
    std::cout << "Two seats exchanged scrap, a primary and a race draft. Distance record shared over HTTP.\n";
}
