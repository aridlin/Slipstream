#include "online.hpp"
#include <cassert>
#include <cstdio>

namespace {
Game flight() {
    Game g;
    Run r;
    r.begin(1, {});
    r.stage = 12;
    g.stage(r, 0);
    g.linked = g.peerLive = true;
    g.trigger = 99;
    return g;
}

void exchange(Game &g, const Game &sender, flightroom::Wingman &view, bool first = false) {
    auto packet = flightroom::pose(sender);
    assert(packet.size() <= 380 && view.receive(packet, g));
    view.blend(g, first ? .8f : .092f);
    g.peerPos = view.model.p;
    g.peerFloor = view.model.floor;
}

void board(Game &g, float side) {
    auto &e = *g.spawn(Gunship, side, 4);
    e.encounter = 3;
    g.p.y += 7;
    g.floor = -1;
    g.started = true;
    e.pos = g.p + vec3(1.7f * side, 1.52f, -3.6f);
    g.step({.grab = true});
    assert(g.inCabin() && e.boarded);
    for (int k = 0; k < 69; ++k)
        g.step({});
    for (int k = 0; k < 59 && e.pilot; ++k)
        g.step({.fire = true});
    assert(e.pilot == 0 && e.fall > 0);
}
void capture(Game &g) {
    assert(g.captureReady());
    for (int k = 0; k < 35; ++k)
        g.step({.board = true});
    assert(g.flyingLift() && !g.inCabin() && !g.run.rotary && !g.dead);
    assert(g.inflicted[3] == 16 && !g.run.kills && !g.run.scrap && !g.foes[0].hp);
}

void fly(float side) {
    Game a = flight(), b = flight();
    flightroom::Wingman toA, toB;
    b.team.guest = true;
    exchange(a, b, toA);
    exchange(b, a, toB);
    assert(a.team.dual && b.team.dual);
    board(a, side);
    capture(a);
    auto &duplicate = *b.spawn(Gunship, side, 4);
    duplicate.encounter = 3;
    exchange(b, a, toB, true);
    b.step({});
    assert(!duplicate.hp && !b.run.kills && b.nextPart == 0);
    assert(b.canJoinLift());
    auto at = a.p - wind * a.time;
    b.step({.board = true});
    assert(b.aboard() && !b.onRail());
    auto pair = [&](int n, Input pilot, Input gunner) {
        for (int j = 0; j < n; ++j) {
            a.step(pilot);
            if (gunner.fire && b.foes[0].hp) {
                vec3 aim = b.foes[0].pos - b.p - vec3(0,b.eyeHeight(),0);
                b.yaw = atan2f(-aim.x, -aim.z);
                b.pitch = atan2f(aim.y, glm::length(vec2(aim.x, aim.z)));
            }
            b.step(gunner);
            if (j % 14 == 0) {
                exchange(b, a, toB);
                exchange(a, b, toA);
            }
            assert(a.flyingLift() && b.aboard() && !a.dead && !b.dead);
        }
    };
    a.pitch = .33f;
    pair(165, {.x = .5f, .f = 1}, {});
    vec3 travel = a.p - wind * a.time - at;
    assert(travel.x > 4 && travel.z < -15 && travel.y > 3 && b.onRail());
    assert(glm::distance(b.peerPos + b.team.seat.rail(), b.p) < 1.f);
    auto drop = b;
    drop.peerLive = false;
    drop.step({});
    assert(!drop.aboard() && drop.velocity.y > 0 && !drop.spinning);
    auto revived = b;
    revived.dead = true;
    revived.rescue();
    assert(!revived.aboard() && !revived.dead && revived.floor >= 0);
    b.yaw = 0;
    b.pitch = 0;
    b.run.scrap = 5;
    Enemy &target = *b.spawn(Hornet, side, 3);
    target.encounter = 6;
    target.pos = b.p + vec3(0, 1.59f, -20);
    target.stagger = 1;
    pair(34, {.f = -1}, {.fire = true});
    std::printf("side %+.0f hp %d hits %d kills %d yaw %.3f pitch %.3f firing %d\n",
                side, target.hp, a.allyHits[6], b.run.kills, b.yaw, b.pitch, b.spinning);
    assert(b.spinning && !target.hp && b.run.kills == 1 && a.allyHits[6] > 0);
    assert(b.run.scrap == 5 && b.run.belt == 0 && !b.run.rotary);
    assert(a.team.otherShots > 0 && a.team.otherShots <= b.team.shots);
    // Keep both guns idle for the first pass on the port side. On the
    // other side, break formation after lock to test an actual evasion.
    a.pitch = 0;
    const float reserve = a.team.seat.fuel;
    bool lock = false;
    for (int k = 0; k < 420; ++k) {
        for (auto &e : a.foes)
            lock |= e.hp && e.pattern == Enemy::Pursuer && e.locked;
        pair(1, {.x = lock && side < 0 ? 1.f : 0.f}, {});
    }
    const float loss = reserve - 420 * timestep - a.team.seat.fuel;
    assert(lock && fabsf(loss - (side > 0 ? .9f : 0.f)) < .01f);
    pair(258, {}, {.fire = true});
    assert(a.allyHits[51] == 2 && b.run.kills == 2 && b.inflicted[51] == 2);
    std::printf("PASS first pass fuel loss %.2f s, second intercepted, replicated %d shots\n", loss, a.team.otherShots);
    Game bailout = b;
    bailout.step({.jump = true});
    assert(!bailout.aboard() && !bailout.spinning && bailout.velocity.y > 0);
    auto spoof = flightroom::pose(a);
    assert(!toB.receive(spoof + ":42", b) && !toB.receive(spoof.substr(0, spoof.find('.')) + ".1:3:0:1:0:0:0", b));
    Game twin = a;
    twin.team.guest = true;
    exchange(twin, a, toB);
    twin.step({});
    assert(!twin.aboard());
    for (int j = 0; j < 1200 && a.aboard(); ++j)
        a.step({});
    assert(!a.aboard() && !a.dead && a.velocity.y > 0);
    exchange(b, a, toB);
    b.step({});
    assert(!b.aboard() && !b.spinning && b.velocity.y > 0);
    std::printf("PASS side %+.0f, %.1f m climb, %.1f m forward, mounted kill, fuel and emergency exit\n",
                side, travel.y, -travel.z);
}

void rescue() {
    Game a = flight(), b = flight();
    flightroom::Wingman toA, toB;
    exchange(a, b, toA);
    exchange(b, a, toB);
    a.p = a.fleet[0].pose.world({0, 0, -8});
    b.floor = -1;
    b.p = a.p + vec3(0, -3.6f, -5.7f);
    b.velocity.y = -10;
    exchange(a, b, toA, true);
    assert(!a.catchReady());
    b.step({.grab = true});
    exchange(a, b, toA);
    assert(a.team.help && a.catchReady());
    a.step({.grab = true});
    exchange(b, a, toB, true);
    assert(b.team.pull > 0);
    for (int j = 0; j < 250; ++j) {
        a.step({});
        if (j % 12 == 0) exchange(b, a, toB);
        b.step({});
    }
    assert(!b.dead && b.floor == 0 && !b.team.pull);
    std::puts("PASS two-handed reach beyond 4.8 m to a clean deck landing");
}
}
int main() {
    Game old = flight();
    board(old, 1);
    assert(!old.captureReady());
    for (int j = 0; j < 64; ++j) old.step({.board = true});
    assert(!old.aboard() && old.run.rotary && old.inCabin());
    std::puts("PASS original gun theft when a peer lacks support");
    fly(1); fly(-1);
    rescue();
}
