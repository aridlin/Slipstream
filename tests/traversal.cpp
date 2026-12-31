#include "flight.hpp"
#include "sova_pose.hpp"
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

void traversalRules() {
    Input jump;
    jump.jump = true;
    auto leap = [&](int milliseconds, int delay) {
        Game g;
        g.rules.coyoteMs = milliseconds;
        g.generate(1, 0);
        g.step({});
        assert(g.floor == 0 && g.hang == milliseconds / 1000.f);
        if (delay) {
            g.floor = -1;
            g.p.x += 24.f;
            for (int j = 1; j < delay; ++j)
                g.step({});
        }
        g.step(jump);
        return (g.flags & Leap) != 0;
    };
    // Zero disables late jumps without disabling ordinary grounded jumps.
    assert(leap(0, 0) && !leap(0, 1));
    assert(leap(105, 15) && !leap(105, 16));
    assert(leap(180, 25) && !leap(180, 26));

    // Queue a jump just before touchdown. Early presses expire even
    // with an active coyote setting. A fresh press always works.
    for (int ms : {0, 145, 300}) {
        Game g;
        g.generate(1, 0);
        g.rules.bufferMs = ms;
        g.floor = -1;
        g.p.y += 15;
        g.step(jump);
        assert(g.buffer == ms / 1000.f && !(g.flags & Leap));
        for (int i = 0; i < 24; ++i)
            g.step({});
        g.floor = 0;
        g.p = g.fleet[0].pose.world({0, 0, 2});
        g.velocity = {};
        g.step({});
        assert(bool(g.flags & Leap) == (ms == 300));
        if (ms == 0) {
            g.step(jump);
            assert(g.flags & Leap);
        }
    }

    auto steer = [](int percent, bool air) {
        Game g;
        g.generate(1, 0);
        g.rules.airControlPct = percent;
        if (air) {
            g.p.y += 3;
            g.floor = -1;
        }
        Input strafe;
        strafe.x = 1;
        g.step(strafe);
        return g.velocity;
    };
    auto slow = steer(50, true), fast = steer(200, true);
    assert(slow.x > 0 && fast.x == 4 * slow.x && slow.y == fast.y);
    assert(steer(50, false) == steer(200, false));

    Input grab;
    grab.grab = true;
    auto edge = approach(3, 3.6f);
    assert(!edge.nextHold().ready);
    edge.rules = FlightRules::preset(FlightRules::Assist);
    assert(edge.nextHold().ready);
    edge.step(grab);
    assert(edge.mantle == cargo && (edge.flags & Catch));
    auto close = approach(3, 2.f, true);
    assert(close.nextHold().ready);
    close.rules = FlightRules::preset(FlightRules::Expert);
    assert(!close.nextHold().ready);
    close.step(grab);
    assert(close.mantle < 0 && !(close.flags & Catch));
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

void armed(int start, bool rightGun = false, bool click = false) {
    Game g = approach(start, 2.f, true);
    if (rightGun) {
        g.run.gun = Riveter;
        g.run.second = Shotgun;
        g.run.handsOut = 2;
        g.syncHands();
    }
    const int holding = rightGun ? 1 : 2;
    Input hand;
    g.handInput(hand, rightGun, !rightGun);
    assert(hand.grab && !hand.fire && g.grabHands(hand) == holding);
    g.step(hand);
    waitForHand(g, hand);
    assert(g.weapon && g.hands == holding && g.rung == start);
    // Look away from the hull and actually hit a target with the free hand.
    g.yaw += 1.57f;
    g.pitch = 0;
    auto &target = g.foes[0];
    target.kind = Hornet;
    target.hp = 2;
    target.pos = g.p + vec3(0, 1.59f, 0) + g.sight() * 12.f;
    g.handInput(hand, true, true);
    g.step(hand);
    assert((g.flags & Fire) && (g.flags & Kill) && !target.hp && g.run.kills == 1);
    waitForHand(g, hand);
    assert(g.rung == start && g.hands == holding);
    hand.fire = false;
    for (int rung = start - 1; rung >= 0; --rung) {
        if (click) {
            // Release, then press the free hand again without losing grip.
            for (int j = 0; j < 11; ++j) g.step({});
            assert(g.mantle == cargo && !g.pulling);
            (rightGun ? hand.leftPress : hand.rightPress) = true;
        } else
            hand.jump = true;
        g.step(hand);
        hand.leftPress = hand.rightPress = hand.jump = false;
        assert(g.rung == rung && g.hands == holding);
        if (rung) {
            waitForHand(g, hand);
            assert(g.rung == rung);
        } else
            finish(g, hand);
    }
}

// The camera consumes fixed-step snapshots, including snapshots restored
// during a rewind. Check the visible pose separately from movement rules.
void playerPose() {
    Game g;
    g.speed = 16;
    auto solve = [&]() {
        float touch = sova::landing(g);
        float wing = g.floor < 0 ? ease(g.wingPose) * (1 - touch) : 0;
        return sova::solve(g, mat3(Y(-g.yaw)), wing, g.slidePose, touch);
    };
    // The boot must roll off without a speed discontinuity.
    for (vec2 curve : {vec2(.024f, .197f), vec2(.053f, .465f)}) {
        float plant = curve.x, extension = curve.y;
        float before = sova::step(plant - .0001f, plant, extension);
        float after = sova::step(plant + .0001f, plant, extension);
        assert(abs((after - before) / .0002f + 5.9f) < .03f);
    }
    for (int d = 0; d < 16; ++d) {
        vec3 travel = mat3(Y(d * sova::tau / 16.f)) * sova::forward;
        g.velocity = 16.f * travel;
        g.lean = .67f * travel.x;
        g.gait = 0;
        auto start = solve();
        g.gait = .1f;
        auto step = solve();
        // Both components of travel are cancelled during support.
        assert(glm::distance(start.right.ankle, step.right.ankle + .1f * travel) < .001f);
        for (int k = 1; k <= 160; ++k) {
            g.gait = k * 5.9f / 160;
            const auto pose = solve();
            assert(glm::distance(pose.left.ankle, pose.right.ankle) > .21f);
            for (const auto *limb : {&pose.left, &pose.right}) {
                assert(glm::distance(limb->hip, limb->ankle) < .91f);
                assert(glm::distance(limb->shoulder, limb->wrist) < .64f);
                assert(limb->ankle.y >= .095f);
            }
        }
        auto end = solve();
        assert(glm::distance(start.left.ankle, end.left.ankle) < .001f);
        assert(glm::distance(start.right.wrist, end.right.wrist) < .001f);
    }

    g.floor = -1;
    g.tuck = g.airborne = 1;
    g.gait = .5f;
    g.velocity = {0, 10, -16};
    auto jump = solve();
    assert(abs(jump.left.ankle.y - jump.right.ankle.y) > .15f);
    g.velocity.y = -14;
    g.tuck = 0;
    auto fall = solve();
    assert(max(fall.left.ankle.y, fall.right.ankle.y) < .24f);

    // Simulate the last metre of glide above the actual moving deck.
    g.generate(1, 1);
    g.started = g.gliding = true;
    g.airborne = g.wingPose = 1;
    g.floor = -1;
    g.p.y += 1.02f;
    g.velocity = {0, -5.45f, -12};
    g.speed = 12;
    auto glide = solve();
    assert(glm::distance(glide.left.wingTip, glide.right.wingTip) > 1.59f);
    Input glideInput;
    glideInput.hold = true;
    glideInput.f = 1;
    float previous = 0;
    for (int n = 0; n < 50 && g.floor < 0; ++n) {
        float touch = sova::landing(g);
        assert(touch >= previous);
        previous = touch;
        g.step(glideInput);
    }
    assert(g.floor == 0 && previous > .96f);
    auto landing = solve();
    assert(max(landing.left.ankle.y, landing.right.ankle.y) < .101f);

    // Orbit a hanging player. Looking aside must not move the shoulder
    // anchoring the gripping arm away from the rung.
    g = approach();
    Input grab;
    grab.grab = true;
    g.step(grab);
    waitForHand(g, grab);
    auto before = solve();
    vec3 shoulder = mat3(Y(g.yaw)) * before.right.shoulder;
    g.yaw += 1.57f;
    assert(glm::distance(shoulder, mat3(Y(g.yaw)) * solve().right.shoulder) < .001f);
}
} // namespace

int main() {
    traversalRules();
    playerPose();
    sliding();
    previewAndDrop();
    alternate(1);
    alternate(2);
    armed(3);
    armed(0);
    armed(3, true);
    armed(0, true);
    for (bool right : {true, false}) {
        armed(3, right, true);
        armed(0, right, true);
    }
    puts("Traversal passed: player poses, slide, jump, dive landing, manual reach, alternating grip, release, armed climb "
         "and hanging fire");
}
