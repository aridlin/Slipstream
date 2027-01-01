// Two real S1 clients, no window, sound device, save or public room URL.
// Run using tooling/rooms/check_sections.py to launch a private PHP relay.
#include "online.hpp"
#include "rewind.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
static std::string endpoint;
#define SLIPSTREAM_ROOM_URL endpoint.c_str()
#include "room_http.hpp"

using namespace std::chrono_literals;
struct Client {
    Game g;
    flightroom::Match m;
    RoomView v;
    FlightHTTP transport;

    std::istringstream send(const std::string &packet) {
        transport.post(packet);
        int status = 0;
        std::string body;
        while (!transport.poll(status, body))
            std::this_thread::sleep_for(1ms);
        std::istringstream reply(body);
        std::string magic;
        assert(status == 200 && (reply >> magic) && magic == "S1");
        return reply;
    }
    void join(int code = 0) {
        auto in = send(code ? "S1 J " + std::to_string(code) : "S1 C C");
        char mode;
        assert(in >> v.code >> m.token >> v.seat >> mode >> m.seed);
        assert(mode == 'C');
        v.coop = true;
    }
    flightroom::Frame poll(char action = 'P') {
        std::string pose = m.phase == 'G' ? flightroom::pose(g) : "-";
        assert(pose.size() <= 380);
        std::ostringstream wire;
        wire << "S1 P " << v.code << ' ' << m.token << ' ' << ++m.seq << ' ' << max(1, m.round) << ' '
             << action << ' ' << g.run.scrap << ' ' << m.received << ' ' << pose;
        auto in = send(wire.str());
        flightroom::Frame frame{};
        assert(frame.parse(in, m.seq));
        if (m.round != frame.round)
            m.start(g, v, frame);
        m.phase = frame.phase;
        assert(m.peer.receive(frame.pose, g) == (frame.pose != "-"));
        if (frame.revivals[v.seat] > m.received) {
            m.received = frame.revivals[v.seat];
            g.run.hearts = max(1, g.run.hearts);
            g.rescue();
        }
        m.peer.blend(g, .08f);
        g.peerLive = m.peer.seen && !(frame.down & (1 << (1 - v.seat)));
        g.peerFloor = m.peer.model.floor;
        g.peerPos = m.peer.model.p;
        return frame;
    }
    void board() {
        for (auto &s : g.sections) {
            if (!s.landable() || s.owner != g.eventOwner())
                continue;
            float x = g.hasAirBattle() ? 5.22f : 1.13f;
            g.floor = -1;
            g.p = s.pose.world({x, -.04f, -.78f});
            g.contacts(s.old.world({x, .06f, -.78f}));
            assert(g.section >= 0);
            return;
        }
        assert(false);
    }
    void drop() {
        g.floor = -1;
        g.p.y = -100.f;
        g.step({});
        assert(g.dead);
        auto frame = poll('D');
        assert(frame.down & (1 << v.seat));
    }
};

static void registered(const Client &viewer) {
    auto &g = viewer.m.peer.model;
    assert(g.section >= 0 && g.floor == viewer.g.eventOwner());
    auto &s = g.sections[g.section];
    float x = g.hasAirBattle() ? 5.22f : 1.13f;
    if (g.hasAirBattle())
        assert(g.sorties == viewer.g.sorties && airbattle::ferry(s));
    assert(s.landable() && glm::distance(s.pose.local(g.p), vec3(x, 0, -.78f)) < .003f);
}

static bool sameClocks(const Game &a, const Game &b) {
    for (int i = 0; i < int(a.sorties.size()); ++i)
        if (airbattle::ticks(a.sorties[i]) != airbattle::ticks(b.sorties[i]))
            return false;
    return a.eventTicks == b.eventTicks;
}

static void crossing(Client &lead, Client &other, bool spectate) {
    for (int j = 0; j < 3; ++j) {
        lead.poll();
        other.poll();
    }
    auto &a = lead.g, &b = other.g;
    assert(a.team.sections && b.team.sections && !a.run.lives && !b.run.lives);
    Rewind history;
    history.record(a);
    assert(!history.count);
    int row = a.eventOwner() - 1;
    auto &deck = a.fleet[row];
    a.started = true;
    if (a.hasAirBattle())
        a.run.salvage(5);
    a.floor = a.last = row;
    a.p = deck.pose.world({0, roof(deck.hull(), 0, 0), 0});
    if (spectate)
        other.drop();

    // Miss the first 64 physics ticks, then sample at 12 Hz.
    int steps = a.run.stage == 5 ? 497 : 276;
    for (int n = 0; n < steps; ++n) {
        a.tick({});
        if (!b.dead)
            b.tick({});
        if (n >= 64 && n % 12 == 0) {
            lead.poll();
            other.poll();
        }
    }
    lead.board();
    lead.poll();
    other.poll();
    registered(other);
    assert(sameClocks(a, b));
    if (!spectate) {
        other.board();
        other.poll();
        lead.poll();
        registered(lead);
        other.drop();
    }
    for (int n = 0; n < 24; ++n) {
        a.tick({});
        if (n % 6 == 0) {
            lead.poll();
            other.poll();
            registered(other);
        }
    }
    assert(!a.dead && b.dead);
    assert(a.run.scrap >= 5);
    auto receipt = lead.poll('V');
    assert(receipt.spent[lead.v.seat] == 5);
    a.run.scrap -= 5;
    other.poll();
    assert(!b.dead && b.floor >= 0 && b.section < 0 && sameClocks(a, b));
    if (a.hasAirBattle()) {
        for (int pass = 2; pass < int(a.sorties.size()); ++pass) {
            a.section = -1;
            a.floor = a.last = airbattle::station(a, pass);
            auto &d = a.fleet[a.floor];
            a.p = d.pose.world({0, roof(d.hull(), 0, 0), 0});
            a.velocity = a.carry = {};
            for (int n = 0; n < 75; ++n) {
                a.tick({});
                b.tick({});
            }
            lead.poll();
            other.poll();
            assert(a.sorties[pass] > 0 && sameClocks(a, b) && other.m.peer.model.sorties == b.sorties);
            assert(a.fleet[5].wreck < 0 && b.fleet[5].wreck < 0);
        }
    }
    for (int n = 0; n < 180; ++n)
        b.tick({});
    assert(!b.dead && b.floor >= 0);
    std::printf("Flight %d lead seat %d, missed start, moving passenger, spectator and revive passed.\n",
                a.run.stage, lead.v.seat);
}

// Keep a local rider on a moving top when the other pilot arms it first,
// reports an older clock or repeats a pose after reconnecting.
static void delayed() {
    int passed = 0;
    for (int stage : {5, 10, 25}) {
        for (int delay : {0, 17, 64, 144, 288}) {
            for (int offset : {-24, 0, 24}) {
                Client a, b;
                Run r;
                r.begin(13, {});
                r.stage = stage;
                for (auto *c : {&a, &b}) {
                    c->g.stage(r, 1);
                    c->g.linked = true;
                }
                auto hear = [](Client &local, const std::string &word) {
                    assert(local.m.peer.receive(word, local.g));
                    local.m.peer.blend(local.g, .08f);
                    local.g.peerLive = true;
                    local.g.peerPos = local.m.peer.model.p;
                    local.g.peerFloor = local.m.peer.model.floor;
                };
                hear(a, flightroom::pose(b.g));
                hear(b, flightroom::pose(a.g));
                auto arrive = [](Game &g) {
                    g.started = true;
                    int id = g.eventOwner() - 1;
                    auto &d = g.fleet[id];
                    g.floor = g.last = id;
                    g.p = d.pose.world({0, roof(d.hull(), 0, 0), 0});
                };
                std::vector<std::string> frames;
                int length = stage == 5 ? 497 : 276;
                for (int t = -24; t < length; ++t) {
                    if (!t)
                        arrive(a.g);
                    if (t == offset)
                        arrive(b.g);
                    a.g.tick({});
                    b.g.tick({});
                    frames.push_back(flightroom::pose(a.g));
                    if (t + 24 >= delay && (t + 24 - delay) % 12 == 0)
                        hear(b, frames[t + 24 - delay]);
                }
                a.board();
                b.board();
                auto foot = b.g.p;
                int mounted = b.g.section;
                auto origin = b.g.sections[mounted].pose.p;
                for (int repeat = 0; repeat < 2; ++repeat) {
                    hear(b, frames[25]);
                    hear(b, flightroom::pose(a.g));
                    assert(b.g.section == mounted && b.g.p == foot && b.g.sections[mounted].pose.p == origin);
                    registered(b);
                }
                for (int t = 0; t < 16; ++t)
                    b.g.tick({});
                assert(!b.g.dead && b.g.section == mounted && !b.g.fallGrace);
                ++passed;
            }
        }
    }
    std::printf("PASS %d staggered arrivals, delayed updates and repeated poses.\n", passed);
}

int main(int argc, char **argv) {
    delayed();
    assert(argc == 2);
    int port = std::stoi(argv[1]);
    assert(port > 0 && port < 65536);
    endpoint = "http://127.0.0.1:" + std::to_string(port) + "/slipstream/rooms/";
    Client host, guest;
    host.join();
    guest.join(host.v.code);
    assert(host.m.seed == guest.m.seed);
    for (int stage = 1; stage <= 25; ++stage) {
        auto wait = host.poll();
        if (wait.phase == 'B')
            std::this_thread::sleep_for(std::chrono::milliseconds(wait.ms + 25));
        assert(host.poll().phase == 'G' && guest.poll().phase == 'G');
        assert(host.g.run.stage == stage && guest.g.run.stage == stage);
        if (stage == 5)
            crossing(host, guest, false);
        if (stage == 10)
            crossing(guest, host, true);
        if (stage == 25) {
            crossing(host, guest, false);
            break;
        }
        // Only exercise the three target flights. Advance this private fixture
        // through the relay's regular finish, ready and countdown states.
        assert(host.poll('F').phase == 'I');
        assert(guest.poll('A').phase == 'I');
        assert(host.poll('A').phase == 'B');
    }
    host.send("S1 L " + std::to_string(host.v.code) + " " + host.m.token);
}
