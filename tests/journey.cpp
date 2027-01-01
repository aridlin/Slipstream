#include "online.hpp"
#include "threats.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game stage(int n, int route = 1, FlightRules rules = {}) {
    Game g;
    Run r;
    r.begin(73, {});
    r.stage = n;
    g.rules = rules;
    g.stage(r, route);
    return g;
}

void enemyTests() {
    // All the new attacks are opt-in. Even on Redline, Assist wins.
    for (int route = 0; route < 3; ++route) {
        for (auto preset : {FlightRules::Standard, FlightRules::Assist, FlightRules::Expert}) {
            Game g = stage(12, route, FlightRules::preset(preset));
            bool hard = preset == FlightRules::Expert || (preset == FlightRules::Standard && route == 2);
            assert(g.aggressive() == hard);
            Enemy blade;
            blade.side = 1;
            blade.kind = Scythe;
            blade.pos = g.p + vec3(19, 5, -12);
            blade.age = 2.7f;
            g.specialistTick(blade);
            assert(blade.secondPass == hard);
            if (hard)
                assert(blade.side == -1 && !blade.locked && blade.age == 0);
            Enemy marksman;
            marksman.side = 1;
            marksman.kind = Harrier;
            marksman.age = 1.61f;
            g.velocity = {0, 0, -15};
            g.specialistTick(marksman);
            marksman.age = 1.63f;
            g.specialistTick(marksman);
            assert(marksman.locked && (marksman.aim.z < g.p.z - 7) == hard);
            float lock = marksman.aim.z;
            g.velocity = {0, 0, 15};
            g.specialistTick(marksman);
            assert(marksman.aim.z == lock);
        }
    }
    Game mild = stage(12, 1), intense = stage(12, 2);
    for (Game *g : {&mild, &intense}) {
        g->wave = 4;
        g->started = true;
        g->step({});
    }
    auto enemies = [](Game &g) {
        int n = 0;
        for (auto &e : g.foes)
            if (e.hp > 0)
                ++n;
        return n;
    };
    assert(enemies(mild) == 1 && enemies(intense) == 2);
    std::puts(
        "PASS Expert and Redline intercepts, return sweeps and staggered waves. Assist stays forgiving.");
}

void windTests() {
    Game g = stage(1);
    auto &d = g.fleet[0];
    vec3 feet(0, .84f, 0);
    g.p = d.pose.world({5.28f, -2.64f, 12}) - feet;
    g.velocity = {0, 0, -9};
    g.floor = -1;
    g.airflow();
    assert(g.current == Game::Exhaust && g.velocity.z < -9 && g.heat > 0);
    int hearts = g.run.hearts;
    for (int i = 0; i < 70; ++i) {
        g.airflow();
        g.hazards();
    }
    assert(g.run.hearts == hearts - 1 && g.velocity.z >= -43.01f);
    g = stage(1);
    g.p = g.fleet[3].pose.world({6, 0, 0}) - feet;
    g.velocity.y = -5;
    g.airflow();
    assert(g.current == Game::Wash && g.velocity.y > 11);
    g.velocity.y = -1;
    g.airflow();
    assert(g.velocity.y == -1);
    g = stage(1);
    g.p = g.fleet[0].at(-.32f).world({13.97f, -.918f, 3.2f}) - feet;
    g.velocity = {0, -3, -12};
    g.airflow();
    assert(g.current == Game::Still);
    g.gliding = true;
    g.airflow();
    assert(g.current == Game::Wake && g.velocity.z < -12 && g.velocity.y > -3);
    g = stage(1);
    auto &e = g.foes[0];
    e.side = 1;
    e.flyTime = 1.3f;
    e.source = {200, 0, 0};
    g.p = vec3(interceptor(e, .102f) * glm::vec4(6.9f, .05f, 4.2f, 1)) - feet;
    e.fighter = vec3(interceptor(e)[3]);
    g.gliding = true;
    g.velocity = {0, -4, -15};
    g.airflow();
    assert(g.current == Game::Wake && g.velocity.z < -15 && g.velocity.y > -4);
    g = stage(1);
    Enemy helicopter{};
    helicopter.kind = Gunship;
    helicopter.hp = 3;
    helicopter.pos = g.p + vec3(6, 2, 0);
    g.foes[0] = helicopter;
    g.airflow();
    assert(g.current == Game::Wash && g.velocity.y > 10);
    g.velocity.y = -2;
    g.airflow();
    assert(g.velocity.y == -2);
    g = stage(1);
    g.racing = g.peerLive = true;
    g.peerPos = g.p + vec3(0, 0, -11);
    g.peerSpeed = 16;
    g.peerDir = {0, 0, -1};
    g.velocity = {0, 0, -12};
    g.floor = -1;
    g.raceDraft();
    assert(g.draft > 0 && g.current == Game::Draft && g.velocity.z < -12);
    g.draft = 0;
    g.peerPos.x += 10;
    g.raceDraft();
    assert(g.draft == 0);
    g.peerPos = g.p + vec3(0, 0, 11);
    g.raceDraft();
    assert(g.draft == 0);
    std::puts("PASS jet heat and acceleration, lift, fighter and convoy wakes, trailing-only draft.");
}

void environments() {
    Game g = stage(3);
    assert(g.weather == Weather::Valley);
    g.floor = -1;
    g.p.y = g.terrain(g.p.x, g.p.z) + .1f;
    g.hazards();
    assert(!g.dead);
    g.p.y -= .2f;
    g.hazards();
    assert(g.dead);
    g = stage(4);
    assert(g.weather == Weather::Storm);
    bool left = false, right = false, lit = false;
    for (int t = 0; t < 1440; ++t) {
        g.time = t * timestep;
        g.velocity = {};
        g.airflow();
        left |= g.velocity.x < -.01f;
        right |= g.velocity.x > .01f;
        lit |= g.lightning() > .8f;
    }
    assert(left && right && lit);
    g = stage(14);
    assert(g.weather == Weather::Front);
    g.flakClock = 0;
    g.hazards();
    auto hit = g.impact;
    assert(g.battery.y < g.p.y - 30 && g.shellLeft > 1);
    int hearts = g.run.hearts;
    g.p = hit + vec3(9, -.84f, 0);
    for (int j = 0; j < 230; ++j)
        g.hazards();
    assert(!g.shellLeft && g.run.hearts == hearts);
    g.flakClock = 0;
    g.hazards();
    g.p = g.impact - vec3(0, .84f, 0);
    for (int j = 0; j < 230; ++j)
        g.hazards();
    assert(g.run.hearts < hearts);
    for (int n : {21, 29}) {
        g = stage(n);
        assert(g.weather == Weather::Sunrise && g.run.landingMission());
        g.started = true;
        for (int i = 0; i < 540; ++i)
            g.step({});
        assert(g.wave == 0 && !g.shellLeft && !g.dead);
        g.run.checkContracts(g.run.objective());
        assert(g.run.completed & Run::Mission);
    }
    std::puts("PASS terrain clearance, gusts, lightning, evasive flak and sunrise contracts.");
}
void endless() {
    Game g, other;
    g.endless(8765, 1, {});
    other.endless(8765, 1, {});
    auto &c = g.convoy;
    assert(c.active && c.ranked && !g.run.lives && g.boxCraft < 0);
    for (size_t j = 0; j < g.fleet.size(); ++j)
        assert(g.fleet[j].base == other.fleet[j].base && g.fleet[j].style == other.fleet[j].style);
    other.endless(8766, 1, FlightRules::preset(FlightRules::Assist));
    assert(g.seed != other.seed && other.convoy.ranked && g.fleet[1].base != other.fleet[1].base);
    FlightRules custom;
    custom.enemiesPct = 0;
    other.endless(8765, 1, custom);
    assert(!other.convoy.ranked);
    int distance = 0;
    for (int j = 1; j <= 560; ++j) {
        ++g.last;
        g.floor = g.last;
        auto d = g.fleet[g.floor];
        assert(d.style != 5 && bool(d.supply) == (j % 7 == 0));
        g.p = d.pose.world({0, 0, 0});
        int scrap = g.run.scrap;
        float progress = g.progressZ();
        g.convoyTick();
        assert(abs(g.progressZ() - progress) < .01f);
        assert(c.metres > distance && c.passed + g.last == j && g.floor == g.last);
        assert(g.fleet.size() <= 36 && c.passed + int(g.fleet.size()) == c.generated);
        assert(c.pickups == j / 7 && g.run.scrap == scrap + (j % 7 == 0 ? 3 : 0));
        g.convoyTick();
        assert(c.pickups == j / 7 && !g.won && !g.shop && g.run.stage < stages);
        distance = c.metres;
    }
    assert(c.offset > 10000 && c.tier == 80 && g.run.stage == 28);
    // Verify that the time and spatial resets also move active effects
    // and that a pilot riding a wing never gains distance from cruise.
    g.time = 96.5f;
    for (auto &d : g.fleet)
        d.update(g.time);
    g.p = g.fleet[g.floor].pose.p;
    g.rocket.pos = g.p + vec3(3, 4, -40);
    g.foes[0].pos = g.p - vec3(3, 4, -40);
    float progress = g.progressZ();
    float timestamp = g.weatherClock(), level = g.terrain(g.p.x, g.p.z);
    g.convoyTick();
    assert(g.weatherClock() == timestamp && abs(g.terrain(g.p.x, g.p.z) - level) < .01f);
    assert(g.time < 40 && abs(g.progressZ() - progress) < .01f);
    assert(glm::distance(g.fleet[g.floor].at(g.time).p, g.p) < .01f);
    assert(glm::distance(g.rocket.pos, g.p + vec3(3, 4, -40)) < .01f);
    assert(glm::distance(g.foes[0].pos, g.p - vec3(3, 4, -40)) < .01f);
    g.endless(0, 0, {});
    for (int j = 0; j < 144 * 100; ++j)
        g.step({});
    assert(!g.dead && !g.started && g.convoy.metres <= 1);
    g.floor = -1;
    for (int j = 0; j < 600; ++j) {
        g.p.z -= 17;
        g.convoyTick();
        assert(g.fleet.size() < 40);
    }
    assert(g.convoy.tier > 30);
    std::puts("PASS 560 aircraft, 80 unique resupplies, bounded windows, daily seeds and floating origins.");
}

void peaceful() {
    constexpr auto rules = FlightRules::preset(FlightRules::Peaceful);
    static_assert(rules.mode() == FlightRules::Peaceful && rules.enemiesPct == 0);
    FlightRules empty;
    empty.enemiesPct = 0;
    assert(empty.mode() == FlightRules::Custom && !empty.peaceful && stage(stages, 1, empty).lockout());
    for (int n = 1; n <= stages; ++n) {
        auto g = stage(n, 2, rules);
        auto &r = g.run;
        assert(r.peaceful && !g.weapon && !r.leftGun() && !r.rightGun() && r.landingMission());
        assert(!g.toggleHand(1) && !g.toggleHand(2) && !g.lockout() && !r.floormart());
        r.restock();
        for (int item : r.offers)
            assert(Run::model(item) < 0);
        g.started = true;
        g.flakClock = 0;
        for (int i = 0; i < 144 * Game::scrapSeconds - 1; ++i) {
            Input input{};
            input.fire = input.pulse = true;
            g.step(input);
        }
        assert(!r.scrap && !g.pulseFX && !g.shotFX && !g.shellLeft && !g.flagship && !g.wave);
        assert(std::none_of(g.foes.begin(), g.foes.end(), [](const Enemy &e) { return e.hp; }));
        g.step({});
        assert(r.scrap == 1 && !r.buyModule(Run::Minigun) && !r.buyModule(Run::Airburst));
    }
    Game g;
    g.endless(0, 2, rules);
    assert(!g.convoy.ranked && !g.run.lives && g.run.loaded && !g.run.rotary && !g.run.airburst);
    // Clear the launch deck so the test stays aboard for the whole reload.
    g.pitch = .65f;
    g.step({.rocket = true});
    for (int i = 0; i < 100; ++i)
        g.step({});
    assert(!g.run.loaded && !g.run.scrap);
    for (int i = 101; i < 144 * Game::scrapSeconds * 3; ++i)
        g.step({});
    assert(g.run.loaded && !g.run.scrap && g.reloadFX > 0);
    g.fleet[0].supply = Shotgun;
    g.step({});
    assert(!g.run.second && !g.convoy.gift && g.run.scrap == 3 && !g.weapon);
    assert(g.run.buyModule(Run::Airburst) && !g.run.scrap && !g.run.buyModule(Run::Airburst));
    g.step({.rocket = true});
    g.step({.rocket = true});
    for (int i = 0; i < 10; ++i)
        g.step({});
    assert(!g.rocket.active && g.airburstFX > 0);
    g.run.salvage(9);
    assert(g.run.buyModule(Run::Minigun) && !g.run.buyModule(Run::Minigun) && g.run.scrap == 1);
    for (int i = 0; i < 90; ++i)
        g.step({});
    g.step({.board = true});
    assert(g.spinning && !g.run.scrap && g.run.belt == 143);
    Run paid;
    paid.peaceful = true;
    paid.stage = paid.pickupStage = 7;
    paid.pendingGun = Shotgun;
    paid.pickup();
    assert(paid.second == Shotgun && !paid.pendingGun && !paid.rightGun() && !paid.leftGun());
    std::puts("PASS 30 Peaceful stages, RPG reload, airburst, rotary belt and supply restrictions.");
}

void crew() {
    Game a = stage(1), b = a;
    a.linked = b.linked = true;
    a.peerLive = b.peerLive = true;
    b.team.guest = true;
    flightroom::Wingman ally, friendView;
    auto sync = [](Game &local, Game &remote, flightroom::Wingman &view) {
        std::string wire = flightroom::pose(remote);
        assert(wire.size() <= 380 && view.receive(wire, local));
        view.blend(local, .035f);
        local.peerPos = view.model.p;
        local.peerFloor = view.model.floor;
    };
    sync(a, b, ally);
    sync(b, a, friendView);
    assert(a.team.capable && b.team.capable);
    a.p = a.fleet[0].pose.world({0, 0, -5});
    assert(a.pilotSeat());
    a.pitch = .45f;
    for (int j = 0; j < 125; ++j) {
        a.step({.x = 1, .f = 1, .board = true});
        if (j % 5 == 0)
            sync(b, a, friendView);
        b.step({});
    }
    assert(a.team.pilot == 0 && b.team.remote == 0 && a.floor == 0 && b.floor == 0);
    assert(a.fleet[0].helm.x > 8 && a.fleet[0].helm.z < -3 && a.fleet[0].helm.y > 3);
    assert(glm::distance(a.fleet[0].pose.p, b.fleet[0].pose.p) < 1.f);
    a.step({});
    sync(b, a, friendView);
    assert(a.team.pilot < 0 && b.team.remote < 0);
    a = stage(1);
    b = a;
    a.linked = b.linked = a.peerLive = b.peerLive = a.team.capable = b.team.capable = true;
    a.p = a.fleet[0].pose.world({0, 0, -8});
    b.floor = -1;
    b.p = a.p + vec3(0, -2, -4);
    b.velocity.y = -12;
    a.peerPos = b.p;
    a.peerFloor = -1;
    Game below = a;
    below.peerPos = a.p - vec3(0, 3.8f, 0);
    assert(!below.teamSend(Game::Team::Hand));
    a.step({.grab = true});
    assert(a.team.sent == 1 && a.team.kind == Game::Team::Hand);
    ally = {};
    friendView = {};
    sync(b, a, friendView);
    assert(b.team.pull > 0);
    for (int k = 0; k < 200; ++k) {
        a.step({});
        if (k % 7 == 0)
            sync(b, a, friendView);
        b.step({});
    }
    assert(!b.dead && b.floor == 0 && b.team.pull == 0);
    sync(a, b, ally);
    assert(!a.team.busy());
    a.run.unlock(Harpoon);
    a.syncHands();
    b.p = a.p + vec3(0, -4, -27);
    b.floor = -1;
    a.peerPos = b.p;
    a.peerFloor = -1;
    a.pitch = -.17f;
    assert(a.aimingAlly(46));
    // The next aircraft is in the line of fire. Its hull must block a tow.
    Game blocked = a;
    blocked.step({.fire = true});
    assert(blocked.shotFX > 0 && blocked.team.sent == 1);
    // Off the other side of the nose the cable is clear for a long pull.
    b.p = a.p + vec3(27, -4, 0);
    a.yaw = -1.570796f;
    a.peerPos = b.p;
    a.step({.fire = true});
    assert(a.team.sent == 2 && a.team.kind == Game::Team::Hook);
    sync(b, a, friendView);
    assert(b.team.pull > 1);
    for (int k = 0; k < 260; ++k) {
        a.step({});
        if (k % 7 == 0)
            sync(b, a, friendView);
        b.step({});
    }
    assert(b.floor == 0 && !b.dead);
    b.floor = -1;
    b.team.pull = 1;
    b.step({.dash = true});
    assert(b.team.pull == 0);
    std::puts("PASS shared helm and deck motion, edge catch, long harpoon rescue, breakaway.");
}
} // namespace
int main() {
    enemyTests();
    windTests();
    environments();
    endless();
    peaceful();
    crew();
}
