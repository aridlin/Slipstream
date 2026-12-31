#include "flight.hpp"
#include <cassert>
#include <cstdio>

namespace {
constexpr int cargo = 3;

// Start just before a catch on the real moving, banked sling. All subsequent
// motion and combat go through the same fixed-step path as a live run.
Game approach(int rung = 3, float distance = 2.f, bool armed = false) {
    Run run;
    run.begin(73, {});
    if (armed)
        run.gun = 2;
    Game g;
    g.stage(run, 1);
    const auto &load = g.fleet[cargo];
    assert(load.heli() && load.climb == 3);
    g.last = cargo - 1;
    g.floor = -1;
    g.started = true;
    g.yaw = load.pose.yaw;
    g.p = load.pose.world({0, Craft::rungY(rung) - 1.54f, (rung ? 4.06f : 3.74f) + distance});
    g.carry = load.pose.v - wind;
    g.velocity = {0, -1, -3};
    return g;
}

void waitForHand(Game &g, Input held) {
    for (int tick = 0; tick < (Game::handTime + .12f) / timestep; ++tick)
        g.step(held);
    assert(!g.dead && !g.pulling && g.floor < 0 && g.mantle == cargo);
    assert(!g.shiftTime);
    auto local = g.fleet[cargo].pose.local(g.p);
    assert(abs(local.y - (Craft::rungY(g.rung) - 1.54f)) < .002f);
}
void finish(Game &g, Input held) {
    assert(!g.rung && g.pulling && !g.climbed);
    for (int i = 0; i < 100 && g.floor < 0; i++)
        g.step(held);
    assert(g.floor == cargo && g.last == cargo && g.mantle < 0 && !g.hands);
    assert(g.grabs == 1 && g.climbed == 1 && !g.dead);
    assert(abs(g.fleet[cargo].pose.local(g.p).y - Craft::rungY(0)) < .002f);
}

void sliding() {
    Run run;
    run.begin(73, {});
    Game runner;
    runner.stage(run, 1);
    Input sprint;
    sprint.f = 1;
    for (int i = 0; i < 26; ++i)
        runner.step(sprint);
    assert(runner.floor == 0 && runner.speed >= 9);
    Input crouch = sprint;
    crouch.dive = true;
    Game g = runner;
    g.step(crouch);
    assert(g.sliding() && (g.flags & Slide) && !g.diving && g.speed > runner.speed + 4);
    for (int i = 0; i < 21; ++i) {
        g.step(crouch);
        assert(g.sliding() && !(g.flags & (Slide | Foot)));
    }
    assert(g.slidePose > .8f && g.eyeHeight() < 1.05f);
    // A hard turn has limited authority and doesn't kill forward momentum.
    Game turn = g;
    Input right = crouch;
    right.x = 1;
    right.f = 0;
    for (int i = 0; i < 16; ++i)
        turn.step(right);
    assert(turn.sliding() && turn.velocity.x > 1 && turn.velocity.z < -.9f * turn.speed);
    Game cooldown = g;
    cooldown.step(sprint);
    assert(!cooldown.sliding() && cooldown.slideCooldown > 0);
    cooldown.step(crouch);
    assert(!cooldown.sliding() && !(cooldown.flags & Slide));
    Game coast = g;
    // Recenter the runner on the same moving deck to keep the feet on it
    // longer than the cooldown, without constraining horizontal velocity.
    for (int i = 0; i < 154; ++i) {
        coast.p = coast.fleet.front().pose.world({0, 0, 2});
        coast.step(crouch);
        assert(coast.floor == 0 && !(coast.flags & Slide));
    }
    assert(!coast.sliding() && !coast.slideCooldown && !coast.slidePose);
    coast.step(sprint);
    coast.step(crouch);
    assert(coast.sliding() && (coast.flags & Slide));
    // Jump out at slide speed, glide with Ctrl still down, then release
    // and press Ctrl again to ask for a deliberate dive.
    const float takeoff = g.speed;
    Input leap = crouch;
    leap.jump = leap.hold = true;
    g.step(leap);
    assert(!g.sliding() && g.floor < 0 && (g.flags & Leap));
    assert(g.velocity.y > 8 && !g.diving && g.speed > takeoff - .2f);
    leap.jump = false;
    for (int i = 0; i < 85 && !g.gliding; ++i) {
        g.step(leap);
        assert(!g.diving);
    }
    assert(g.gliding && !g.slidePose);
    leap.dive = false;
    g.step(leap);
    leap.dive = true;
    g.step(leap);
    assert(g.diving && !g.gliding);
    // A dive held through touchdown enters the slide. Releasing at the
    // exact landing keeps a normal stride for precision jumps.
    Game drop = runner;
    drop.floor = -1;
    drop.p.y += .8f;
    drop.velocity.y = -8;
    for (int i = 0; i < 28 && drop.floor < 0; ++i)
        drop.step(crouch);
    assert(drop.floor == 0 && !drop.diving);
    Game precise = drop;
    precise.step(sprint);
    assert(!precise.sliding());
    drop.step(crouch);
    assert(drop.sliding() && (drop.flags & Slide) && drop.speed > precise.speed);
    Game idle;
    idle.stage(run, 1);
    Input still;
    still.dive = true;
    idle.step(still);
    assert(!idle.sliding() && !idle.diving && !idle.started);
}

void previewAndDrop() {
    Input right;
    right.grab = true;
    Game extended=approach(3,2.4f);
    assert(extended.nextHold().ready);
    extended.run.stage=3;
    extended.syncHands();
    assert(!extended.nextHold().ready);
    extended.run.unlock(Shotgun);
    extended.run.handsOut=3;
    extended.syncHands();
    assert(!extended.canClimb() && extended.nextHold().craft<0);
    Game far = approach(3, 3.6f);
    auto preview = far.nextHold();
    assert(preview.craft == cargo && preview.rung == 3 && !preview.ready);
    far.step(right);
    assert(far.mantle < 0 && !far.grabs && !far.readyHand);
    Game g = approach();
    auto near = g.nextHold();
    assert(near.ready && near.craft == cargo && near.rung == 3);
    g.step({});
    assert(g.readyHand > 0 && g.mantle < 0 && !g.grabs);
    g.step(right);
    assert(g.mantle == near.craft && g.rung == near.rung && (g.flags & Catch));
    waitForHand(g, right);
    for (int i = 0; i < 26; i++)
        g.step({});
    assert(g.mantle < 0 && g.floor < 0 && !g.rung && !g.hands && !g.climbed);
    assert(g.velocity.y < 0 && g.fleet[cargo].pose.local(g.p).y < Craft::rungY(3) - 1.54f);
}

void alternate(int first) {
    Game g = approach();
    Input hold;
    hold.fire = first == 1;
    hold.grab = first == 2;
    g.step(hold);
    assert(g.mantle == cargo && g.hands == first && g.rung == 3);
    waitForHand(g, hold);
    assert(g.rung == 3 && g.stepHand == first);
    for (int rung = 2; rung >= 0; --rung) {
        const int next = 3 - g.stepHand;
        hold.fire = hold.grab = true;
        g.step(hold);
        assert((g.flags & Catch) && g.rung == rung && g.hands == next);
        if (!rung) {
            finish(g, hold);
            return;
        }
        // A held pair never chains into another step. Release the trailing
        // hand before reaching with it again.
        waitForHand(g, hold);
        assert(g.rung == rung && g.stepHand == next);
        hold.fire = next == 1;
        hold.grab = next == 2;
        g.step(hold);
        assert(g.rung == rung && !(g.flags & Catch));
    }
}

void armed(int start) {
    Game g = approach(start, 2.f, true);
    Input hand;
    hand.grab = true;
    g.step(hand);
    waitForHand(g, hand);
    assert(g.weapon && g.hands == 2 && g.rung == start);
    // Look away from the hull and actually hit a target with the free hand.
    g.yaw += 1.57f;
    g.pitch = 0;
    auto &target = g.foes[0];
    target.kind = Hornet;
    target.hp = 2;
    target.pos = g.p + vec3(0, 1.59f, 0) + g.sight() * 12.f;
    hand.fire = true;
    g.step(hand);
    assert((g.flags & Fire) && (g.flags & Kill) && !target.hp && g.run.kills == 1);
    waitForHand(g, hand);
    assert(g.rung == start && g.hands == 2);
    hand.fire = false;
    for (int rung = start - 1; rung >= 0; --rung) {
        hand.jump = true; // Space is an edge, unlike a held mouse button.
        g.step(hand);
        hand.jump = false;
        assert(g.rung == rung && g.hands == 2);
        if (rung) {
            waitForHand(g, hand);
            assert(g.rung == rung);
        } else
            finish(g, hand);
    }
}
} // namespace

int main() {
    sliding();
    previewAndDrop();
    alternate(1);
    alternate(2);
    armed(3);
    armed(0);
    puts("Traversal passed: slide, jump, dive landing, manual reach, alternating grip, release, armed climb "
         "and hanging fire");
}
