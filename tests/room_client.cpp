// Private loopback integration driver. One real App, HTTP worker and pilot
// per process. The controller passes only a local port, never a service URL.
#include <string>
static std::string endpoint;
#define SLIPSTREAM_ROOM_URL endpoint.c_str()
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
    endpoint = "http://127.0.0.1:" + std::to_string(port) + "/slipstream/rooms/";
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
        if (command == "host" || command == "race") {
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
            Game plan = g;
            assert(planStage(plan, route));
            tick = 0;
            running = true;
        } else if (command == "poll") {
            float delta;
            std::cin >> delta;
            if (v.active()) app.pollRoom(delta);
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
