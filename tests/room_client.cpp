// Private loopback integration driver. One real App, HTTP worker and pilot
// per process. The controller passes only a local port, never a service URL.
#include <string>
#ifndef SLIPSTREAM_PLAYTEST
static std::string endpoint;
#define SLIPSTREAM_ROOM_URL endpoint.c_str()
#endif
#define main unusedRoomEntry
#include "../src/main.cpp"
#undef main
#define main unusedFlightPilot
#include "campaign.cpp"
#undef main
#include <cassert>

int main(int argc, char **argv) {
    assert(argc == 2);
    int port = std::stoi(argv[1]);
    assert(port > 0 && port <= 65535);
#ifdef SLIPSTREAM_PLAYTEST
    for (auto bad : {"", "0.0.0.0:8000", "1.1.1.1:8000", "localhost:38000",
                     "172.32.0.1:9210", "192.168.3.8:70000", "10.0.0.1:8000/path"})
        assert(playtest::roomURL(bad).empty());
    for (auto ok : {"10.24.0.1:1234", "172.31.0.1:9210", "192.168.3.8:65535"})
        assert(!playtest::roomURL(ok).empty());
    assert(playtest::relay() == "http://127.0.0.1:" + std::to_string(port) + "/slipstream/rooms/");
#else
    endpoint = "http://127.0.0.1:" + std::to_string(port) + "/slipstream/rooms/";
#endif
    App app;
    auto &g = app.game;
    auto &v = app.hud.room;
    auto &m = app.online;
    app.testing = true;
    app.begin(1902, 1);
    app.hud.hasSave = true;
    app.savedRun.run.root = 8765;
    Leg route;
    std::size_t tick = 0;
    bool running = false;
    float debt = 0;
    for (std::string command; std::cin >> command;) {
        if (command == "quit") break;
        if (command == "desktop" || command == "portrait") {
            app.portraitCheck = true;
            auto out = std::cout.rdbuf(std::cerr.rdbuf());
            app.init(1902, 1, true);
            std::cout.rdbuf(out);
            app.hud.hasSave = true;
            app.savedRun.run.root = 8765;
            if (command == "portrait") {
                app.keydown(SDLK_F9);
                app.hud.pad.enabled = true;
            }
        } else if (command == "suit") {
            int id;
            std::cin >> id;
            assert(id>=0 && id<Wardrobe::count);
            app.log.bestStage=stages;
            app.act(SuitOpen);
            app.act(SuitFirst+id);
            app.act(SuitEquip);
            app.act(SuitBack);
            assert(app.world.suitDesign==id);
        } else if (command == "snap") {
            std::string name;
            std::cin >> name;
            assert(name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos);
            app.frame(name + ".png");
            assert(glGetError() == GL_NO_ERROR);
        } else if (command == "tap") {
            float y;
            std::cin >> y;
            int w, h;
            SDL_GetWindowSize(app.window, &w, &h);
            auto view = app.hud.layout(w, h, app.mode);
            SDL_Event e{};
            e.tfinger.fingerId = 99;
            e.tfinger.x = .5f;
            e.tfinger.y = (view.extra + y) / (810 + 2 * view.extra);
            for (auto t : {SDL_FINGERDOWN, SDL_FINGERUP}) {
                e.type = t;
                app.touchEvent(e);
            }
        } else if (command == "lift") {
#include "lift_client.inc"
        } else if (command == "crew") {
            std::string action;
            std::cin >> action;
            if (action == "state") {
                std::cout << g.team.pilot << ' ' << g.team.remote << ' ' << std::lround(1000 * g.fleet[0].helm.x)
                          << ' ' << g.floor << ' ' << m.reserved << ' ' << v.pending << ' ' << g.run.cash
                          << ' ' << (g.run.pendingGun == ArcCaster) << ' ' << g.run.pickupStage << ' '
                          << g.run.owns(ArcCaster) << ' ' << v.message.ends_with("COLLECTED") << ' '
                          << (app.mode == Mode::Supplies) << ' ' << g.seed << ' ' << (g.damage > 0) << std::endl;
                continue;
            } else if (action == "order") {
                assert(app.mode == Mode::Shop && g.run.stage == 3 && g.run.marketGun(1) == ArcCaster);
                int price = g.run.cost(g.run.offers[1]), balance = g.run.cash;
                app.keydown(SDLK_2);
                assert(g.run.pendingGun == ArcCaster && g.run.cash == balance - price);
            } else if (action == "cargo") {
                // Suggested cargo can include an automatic Drop Line.
                // Choose another offered kit to preserve the fall fixture.
                assert(app.mode == Mode::Supplies);
                auto choices = g.run.supplyChoices();
                auto it = std::find_if(choices.begin(), choices.end(), [](int id) { return id >= Run::FirstTrial; });
                assert(it != choices.end());
                app.keydown(SDLK_1 + int(it - choices.begin()));
                assert(!g.run.saves);
            } else if (action == "steer") {
                assert(g.floor == 0 && g.peerLive && g.team.capable);
                g.p = g.fleet.front().pose.world({0, 0, -5});
                for (int j = 0; j < 72; ++j) {
                    app.input = {.x = 1, .board = true};
                    app.physics();
                }
                app.input = {};
                assert(g.team.pilot == 0);
            } else {
                assert(false);
            }
        } else if (command == "series") {
            std::cout << v.sprint << ' ' << v.ready << ' ' << v.peerReady << ' ' << v.rematch() << ' '
                      << v.rivalLeft << ' ' << g.seed << ' ' << g.run.stage << ' ' << g.crossingStarted
                      << ' ' << v.outcomes[0] << ' ' << v.outcomes[1] << ' ' << v.outcomes[2] << std::endl;
            continue;
        } else if (command == "lobby") {
            app.act(OpenMultiplayer);
        } else if (command == "sprint") {
            if (v.state != RoomView::Lobby) app.act(OpenMultiplayer);
            app.keydown(SDLK_s);
        } else if (command == "host" || command == "race") {
            app.act(OpenMultiplayer);
            app.act(command == "host" ? HostCoop : HostRace);
        } else if (command == "join") {
            std::string code;
            std::cin >> code;
            app.act(OpenMultiplayer);
            app.act(JoinRoom);
            for (char c : code) app.keydown(SDLK_0 + c - '0');
            app.keydown(SDLK_RETURN);
        } else if (command == "fly") {
            // Search only on copies. The actual pilot uses the game's
            // original physics, hit detection, fixed step and room callbacks.
            route = {};
            debt = 0;
            for (int wait : {0, 43, 108, 187, 252, 310, 385, 550, 645}) {
                Game plan = g;
                route.ticksIdle = wait;
                route.tape.clear();
                if (planStage(plan, route)) break;
                route.tape.clear();
            }
            assert(!route.tape.empty());
            tick = 0;
            running = true;
        } else if (command == "poll") {
            float delta;
            std::cin >> delta;
            if (v.active()) app.pollRoom(delta);
            if (m.phase != 'G') running = false;
            if (running) {
                debt += delta;
                while (debt >= timestep && tick < route.tape.size() && m.phase == 'G') {
                    const auto &f = route.tape[tick++];
                    g.yaw = f.yaw;
                    g.pitch = f.pitch;
                    app.input = f.input;
                    app.physics();
                    debt -= timestep;
                }
                if (tick == route.tape.size()) {
                    assert(g.won);
                    running = false;
                }
            }
        } else if (command == "offset") {
            g.p.z -= 6;
        } else if (command == "grant") {
            g.run.unlock(Shotgun);
            g.syncHands();
        } else if (command == "gun" || command == "scrap") {
            app.passItem(command == "gun");
        } else if (command == "settle") {
            for (int n = 0; n < 82; ++n) app.physics();
        } else if (command == "fall") {
            g.floor = -1;
            g.p.y = -100.f;
            app.physics();
            assert(g.dead);
        } else if (command == "finish") {
            // Deterministic last-tick fixture for precise packet races.
            g.started = true;
            g.floor = g.last = int(g.fleet.size()) - 1;
            g.p = g.fleet.back().pose.world({0, 0, 0});
            app.physics();
            assert(g.won);
        } else if (command == "revive") {
            app.keydown(SDLK_v);
            app.keydown(SDLK_v);
        } else if (command == "ready") {
            app.keydown(SDLK_RETURN);
        } else if (command == "leave") {
            app.act(RoomLeave);
        } else {
            assert(false);
        }
        // Only local gameplay observations. No private HTTP data on stdout.
        std::cout << v.code << ' ' << v.seat << ' ' << m.round << ' ' << v.stage << ' ' << m.phase
                  << ' ' << (v.state == RoomView::Error) << ' ' << v.reconnecting << ' ' << g.peerLive
                  << ' ' << v.peerDown << ' ' << g.dead << ' ' << g.run.scrap << ' ' << g.run.owns(Shotgun)
                  << ' ' << g.team.sent << ' ' << g.team.received << ' ' << g.team.ack
                  << ' ' << g.aimingAlly(24) << ' ' << m.paid << ' ' << m.received
                  << ' ' << v.score[0] << ' ' << v.score[1] << ' ' << v.winner << ' ' << tick
                  << ' ' << (app.mode == Mode::Shop) << ' ' << (v.state == RoomView::Result)
                  << ' ' << (g.run.root == 1902 && app.savedRun.run.root == 8765 && app.hud.hasSave)
                  << std::endl;
    }
}
