// Real stock, deliveries, weapons and 144 Hz movement. No renderer or user profile.
#include "checkpoint.hpp"
#include "online.hpp"
#include <cassert>
#include <cstdio>

namespace {
Run viaLev(int rig, unsigned seed = 73) {
    Run r;
    r.begin(seed, {});
    for (r.stage = 1; r.stage <= 5; ++r.stage) {
        r.newLeg();
        r.deliver(10, 20, 2);
        if (!(r.stage % 2)) {
            assert(r.takeSupply(r.suggestSupply()));
            continue;
        }
        if (r.stage < 5) {
            for (int id : r.offers) assert(id < FirstRig);
            continue;
        }
        if (!rig) break;
        for (int n = 0; r.offers[2] != rig && n < 2; ++n)
            assert(r.buy(3));
        assert(r.offers[2] == rig);
        const int bill = r.cash, owned = r.upgrades;
        assert(r.buy(2) && !r.buy(2));
        assert(r.cash == bill - stock[rig].price && r.upgrades == owned);
        assert(r.has(rig) && r.rig == rig && r.rank(rig) == 1);
    }
    r.stage = 6;
    r.newLeg();
    return r;
}

Game pilot(int rig) {
    Game g;
    g.stage(viaLev(rig), 1);
    g.trigger = 99;
    return g;
}

void shops() {
    for (int seed = 0; seed < 48; ++seed) {
        for (int id = FirstRig; id < Count; ++id) {
            auto r = viaLev(id, seed);
            for (int stop : {9, 13, 17, 21, 25}) {
                r.stage = stop;
                r.deliver(10, 20, 3);
                assert(r.rig == id && r.rigShop() && !r.canOrder(id));
                int alt = r.offers[2];
                assert(alt >= FirstRig && alt != id);
                auto poor = r;
                poor.cash = poor.cost(alt) - 1;
                assert(!poor.buy(2) && poor.rig == id);
                assert(r.buy(3) && r.offers[2] != id && r.offers[2] != alt);
                auto swap = r;
                assert(swap.buy(2) && !swap.has(id) && swap.has(swap.rig));
            }
            r.begin(11, {});
            assert(!r.rig);
        }
    }
    std::puts("PASS three optional rigs across 48 routes, six eligible stops, swap, price and reset.");
}

void coil() {
    Game g = pilot(SlipCoil);
    g.floor = -1;
    g.charged = g.extra = false;
    g.gliding = true;
    g.p = g.fleet[0].at(-.32f).world({13.97f, -.918f, 3.2f}) - vec3(0, .84f, 0);
    g.velocity = {0, -3, -12};
    for (int n = 0; n < 28; ++n) g.airflow();
    assert(g.current == Game::Wake && !g.extra);
    auto before = g;
    g.airflow();
    assert(g.extra && (g.flags & Boost) && g.reserves == before.reserves + 1);
    g.step({.dash = true});
    assert(!g.extra && (g.flags & Burst) && g.dashLeft > 0);
    for (int n = 0; n < 60; ++n) g.airflow();
    assert(!g.extra);
    g.land(1, g.p.y);
    g.floor = -1;
    g.extra = false;
    g.dashLeft = 0;
    g.velocity = {0, 0, -12};
    g.p = g.fleet[0].pose.world({5.28f, -2.64f, 16}) - vec3(0, .84f, 0);
    auto stock = g;
    stock.run.rig = 0;
    for (Game *p : {&g, &stock}) {
        for (int n = 0; n < 36; ++n)
            p->step({});
        assert(!p->dead && p->floor < 0 && p->velocity.z < -24);
    }
    assert(g.current == Game::Exhaust && g.extra && !stock.extra);
    assert(g.run.hearts + g.run.shields + 1 == stock.run.hearts + stock.run.shields && g.last >= 1);
    std::puts("PASS wake charge, spare burst spent in flight, row lockout, exhaust recharge and overheating.");
}

void deadeye() {
    auto g = pilot(Deadeye);
    g.floor = -1;
    g.run.kit = Run::SplitTip;
    auto &near = *g.spawn(Gunship, 1, 3);
    auto &far = *g.spawn(Gunship, -1, 3);
    const auto eye = g.p + vec3(0, g.eyeHeight(), 0);
    near.pos = eye + 10.f * g.sight();
    far.pos = eye + 21.f * g.sight();
    g.timeStep(timestep, true);
    const float energy = g.yb;
    g.primaryFire(RailLance, false, false);
    assert(g.slowed && g.yb == energy - .125f);
    assert(near.hp == 5 && far.hp == 5); // 8 core + 1 Split tips + 2 rig
    g.yaw += 1.5f;
    g.primaryFire(Riveter, true, true);
    assert(g.yb == energy - .25f && near.hp == 5);
    g.yaw -= 1.5f;
    g.yb = .02f;
    g.primaryFire(Riveter, false, false);
    assert(g.yb == 0 && near.hp == 1);
    g.primaryFire(Riveter, true, true);
    assert(near.hp == 0 && far.hp == 5 && g.run.kills == 1 && g.yb == 0);
    g = pilot(Deadeye);
    g.floor = -1;
    g.timeStep(timestep, true);
    g.yb = .01f;
    g.primaryFire(Flak, false, false);
    assert(!g.yb);
    g.timeStep(timestep, false);
    auto &late = *g.spawn(Gunship, 1, 3);
    late.pos = g.flakPoint;
    g.flakTick();
    g.flakTick();
    assert(late.hp == 10); // delayed core hit, never paid or damaged twice
    g.primaryFire(Flak, false, false);
    late.pos = g.flakPoint;
    g.flakTick();
    assert(late.hp == 6);
    std::puts("PASS one debit per trigger, piercing rail, stacked supplies, misses, last fraction and delayed flak.");
}

void flywheel() {
    auto g = pilot(Flywheel);
    g.yb = 0;
    g.pulseCD = 4;
    g.floor = -1;
    g.velocity.y = -7;
    g.speed = 8;
    auto stock = g;
    stock.run.rig = 0;
    stock.land(1, stock.p.y);
    g.land(1, g.p.y);
    assert(!g.yb && g.pulseCD == 4 && stock.yb == .25f);
    g.floor = -1;
    g.speed = 19;
    g.velocity.y = -7;
    g.land(2, g.p.y);
    assert((g.flags & Perfect) && g.yb == 1 && g.pulseCD == 0);
    g.combat({.pulse = true});
    assert((g.flags & Pulse) && g.pulseCD > 0);
    g.yb = 0;
    g.floor = -1;
    g.land(2, g.p.y);
    assert(!g.yb && g.pulseCD > 0);
    std::puts("PASS ordinary landing penalty, perfect with empty bar, recovered pulse and no same-deck farming.");
}

void profiles() {
    using checkpoint::State;
    auto folder = std::filesystem::path("work") / ("rig-test-" + std::to_string(savefile::processId()));
    assert(std::filesystem::create_directories(folder));
    const auto path = savefile::utf8(folder / "run");
    State s, loaded;
    s.active = s.anchored = true;
    s.revision = 9;
    s.anchor = viaLev(SlipCoil);
    s.run = viaLev(Deadeye);
    s.run.stage = 10;
    s.run.kit = Run::Cryostat;
    auto roundTrip = [&](int version, bool valid) {
        auto body = s.encode(version);
        assert(savefile::write(path, body));
        assert(loaded.read(path) && loaded.unreadable != valid);
        if (valid) assert(loaded.active && loaded.encode(version) == body);
    };
    roundTrip(State::format, true);
    assert(loaded.run.rig == Deadeye && loaded.anchor.rig == SlipCoil && loaded.run.kit == Run::Cryostat);
    s.anchor.rig = Count;
    roundTrip(State::format, false);
    s.anchor.rig = SlipCoil;
    s.run.rig = GuardLining;
    roundTrip(State::format, false);
    s.anchored = false;
    s.run = viaLev(SlipCoil);
    s.run.stage = 5;
    roundTrip(State::format, false);  // on launch, Lev has not offered any rigs yet
    s.aboard = true;
    roundTrip(State::format, true);
    s.aboard = false;
    s.anchored = true;
    s.run.stage = 10;
    s.anchor.rig = s.run.rig = 0;
    s.run.offers = {GuardLining, -1, Rail};
    s.anchor.offers = {-1, -1, -1};
    roundTrip(8, true);
    assert(!loaded.run.rig && !loaded.anchor.rig && loaded.run.offers == s.run.offers);
    s.run.offers[0] = FirstRig;
    roundTrip(8, false);
    // Peaceful has ordinary support shops even on gun-counter flights.
    // Bought slots must remain sold and the final two items must survive Continue.
    for (int stage : {3, 7, 11, 15, 19, 23, 27, 29}) {
        s = {};
        s.active = s.aboard = true;
        s.revision = 9;
        s.run.begin(111, {});
        s.run.stage = stage;
        s.run.peaceful = true;
        s.run.cash = 100;
        s.run.restock();
        assert(s.run.buy(0) && s.run.offers[1] >= 0 && s.run.offers[2] >= 0 && s.valid());
        auto body = s.encode();
        assert(savefile::write(path, body) && loaded.read(path, true) && loaded.active);
        assert(loaded.run.offers == s.run.offers && loaded.encode() == body);
        assert(!loaded.run.buy(0) && loaded.run.buy(1));
        assert(loaded.read(path) && loaded.active);
        for (int offer : loaded.run.offers)
            assert(offer == -1 || Run::model(offer) > 0);
    }
    std::puts("PASS eight Peaceful support shops preserve purchased slots and convert to combat stock.");
    assert(savefile::remove(path));
    assert(std::filesystem::remove(folder));
    std::puts("PASS v8 migration, v9 distinct beacon and launch inventories, rejected malformed fields.");
}

void modes() {
    auto g = pilot(Flywheel);
    g.rules = FlightRules::preset(FlightRules::Peaceful);
    g.stage(g.run, 1);
    assert(!g.rigActive(Flywheel) && g.run.rig == Flywheel);
    g.run.stage = 9;
    g.run.restock();
    for (int id : g.run.offers) assert(id < FirstRig);
    for (int day : {0, 20270101}) {
        g.endless(day, 1, {});
        g.run.stage = 9;
        assert(!g.run.rigShop() && !g.rigActive(Flywheel));
    }
    for (bool coop : {true, false}) {
        flightroom::Match m;
        RoomView room;
        room.coop = coop;
        flightroom::Frame f{};
        f.round = 1;
        m.start(g, room, f);
        f.round = 2;
        f.stage = 5;
        m.start(g, room, f);
        assert(m.stop(g, room, f));
        assert(!g.run.rigShop() && !g.run.canOrder(Deadeye));
        for (int id : g.run.offers) assert(id < FirstRig);
    }
    std::puts("PASS Peaceful, Daily, Endless, co-op and race isolation.");
}
}
int main() {
    shops();
    coil();
    deadeye();
    flywheel();
    profiles();
    modes();
}
