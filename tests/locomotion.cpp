#include "sova_pose.hpp"
#include <cassert>
#include <cstdio>

namespace {
auto solve(const Game &g) {
    const float touch = sova::landing(g);
    const float wing = g.floor < 0 && g.mantle < 0 ? ease(g.wingPose) * (1 - touch) : 0;
    return sova::solve(g, mat3(Y(-g.yaw)), wing, g.slidePose, touch);
}
void checkLegs(const sova::Pose &p) {
    for (const auto *leg : {&p.left, &p.right}) {
        assert(abs(glm::length(leg->support) - 1.f) < .001f);
        assert(glm::distance(leg->hip, leg->ankle) <= .891f);
    }
}
void sections() {
    Game g;
    g.generate(1,1);
    g.section = 0;
    auto &s = g.sections.front();
    s.owner = g.floor;
    s.kind = Section::Wing;
    s.stall = 2.f;
    s.half = {3, .15f, 4};
    s.pose.p = g.p + vec3(26, -8, -15);
    s.pose.v = wind;
    g.p = s.pose.p;
    // At high bank the old per-boot height clamp left the downhill
    // sole floating. Verify both support points in the detached frame.
    for (float roll : {-.31f, -.15f, 0.f, .2f, .34f})
        for (float pitch : {-.14f, 0.f, .21f})
            for (int i = 0; i < 16; ++i) {
                g.yaw = sova::tau * i / 16.f;
                const mat3 turn(Y(g.yaw));
                s.pose.rot = mat3(Y(.2f) * X(pitch) * Z(roll));
                const auto p = solve(g);
                checkLegs(p);
                for (const auto *limb : {&p.left, &p.right}) {
                    assert(glm::distance(turn * limb->support, s.pose.rot[1]) < .001f);
                    vec3 foot = turn * (limb->ankle - .096f * limb->support);
                    assert(abs(glm::dot(foot, s.pose.rot[1])) < .001f);
                }
            }
    // A replay seeks past the moment of stall. Ignore expired pieces
    // and future intersections that fall outside the visible platform.
    g.floor = g.section = -1;
    g.velocity = {0,-6,0};
    g.p = s.pose.world({0,.255f,0});
    assert(sova::landing(g) > .72f);
    g.p = s.pose.world({-6,.255f,0});
    assert(!sova::landing(g));
    g.p = s.pose.world({0,.255f,0});
    s.age = s.stall - .01f;
    assert(!sova::landing(g));
    s.age = 0;
    s.pose.v = wind - vec3(0,10,0);
    assert(!sova::landing(g));
}
void supportingSkin() {
    Game g;
    g.generate(1,1);
    const auto &d = g.fleet[0];
    const mat3 inverse = glm::transpose(d.pose.rot);
    g.p = d.pose.world({1.71f, roof(d.hull(),1.71f,0), 0});
    auto ground = sova::footprint(g, inverse, vec3(-.157f,.096f,0));
    // The wing overlaps the fuselage here. The exposed surface is
    // the crown, even if the buried wing skin is closer to the hips.
    assert(ground.found && ground.normal.x > .74f);
    assert(abs(ground.point.y - (roof(d.hull(),1.553f,0)-roof(d.hull(),1.71f,0))) < .001f);
    g.p = d.pose.world({6,roof(d.hull(),6,0),0});
    for (float speed : {1.5f, 4.f, 8.f, 12.f, 16.f}) {
        g.speed = speed;
        g.yaw = d.pose.yaw;
        const mat3 turn(Y(g.yaw));
        g.velocity = speed * turn * sova::forward;
        g.gait = 0;
        const vec3 start = g.p + turn * solve(g).right.ankle;
        g.gait = .115f;
        const vec3 original = g.p;
        vec3 foot = d.pose.local(original + turn * sova::forward * g.gait);
        foot.y = roof(d.hull(), foot.x, foot.z);
        g.p = d.pose.world(foot);
        const vec3 end = g.p + turn * solve(g).right.ankle;
        assert(glm::distance(start, end) < .001f);
        g.p = original;
    }
    g.velocity = {0,0,-16};
    g.speed = 16;
    g.yaw = d.pose.yaw;
    for (int frame = 0; frame < 144; ++frame) {
        g.gait = frame * 5.9f / 144;
        auto p = solve(g);
        checkLegs(p);
        for (auto *limb : {&p.left, &p.right}) {
            vec3 q = d.pose.local(g.p + mat3(Y(g.yaw)) * limb->ankle);
            assert(q.y >= roof(d.hull(),q.x,q.z) + sova::soleHeight(limb->pitch) - .005f);
        }
    }
}
void climb() {
    // Approach the lowest cargo bar with the actual step solver. Let
    // both shoulders settle, then alternate to each successive rung.
    Run run;
    run.begin(73, {});
    Game g;
    g.stage(run, 1);
    const auto &load = g.fleet[3];
    g.last = 2;
    g.floor = -1;
    g.airborne = 1;
    g.started = true;
    g.yaw = load.pose.yaw;
    g.p = load.pose.world({0, Craft::rungY(3) - 1.54f, 6.06f});
    g.carry = load.pose.v - wind;
    g.velocity = {0, -1, -3};
    Input hand;
    hand.grab = true;
    g.step(hand);
    auto previous = solve(g);
    for (int rung = 3; rung >= 0; --rung) {
        if (rung < 3) {
            hand.fire = hand.grab = true;
            g.step(hand);
            hand.fire = g.stepHand == 1;
            hand.grab = g.stepHand == 2;
        }
        assert(g.rung == rung && g.mantle == 3);
        for (int tick = 0; tick < (rung ? 48 : 55); ++tick) {
            auto now = solve(g);
            checkLegs(now);
            if (rung != 3 || tick > 0) {
                for (auto [a,b] : {std::pair{now.left, previous.left}, std::pair{now.right, previous.right}}) {
                    assert(glm::distance(a.shoulder, b.shoulder) < .05f);
                    assert(glm::distance(a.ankle, b.ankle) < (tick ? .115f : .03f));
                }
            }
            previous = now;
            g.step(hand);
        }
        if (rung == 1 || rung == 2) {
            auto pose = solve(g);
            auto &braced = g.stepHand == 1 ? pose.right : pose.left;
            const auto toe = braced.ankle + mat3(Y(braced.toeYaw)) * vec3(0, -.091f, -.16f);
            const auto q = load.pose.local(g.p + mat3(Y(g.yaw)) * toe);
            assert(abs(q.y - Craft::rungY(rung + 1) - .077f) < .018f);
            assert(abs(q.z - 4.02f) < .018f);
        }
    }
    assert(g.floor == 3 && g.mantle < 0);
}
void crew() {
    Game g;
    g.floor = -1;
    g.team.seat = {Game::Team::Pilot,1,1,6.f,{12,5,-12}};
    g.team.mount = .4f;
    g.airborne = 1;
    auto original = solve(g);
    for (float yaw : {-1.46f, -.73f, .24f, 1.46f}) {
        g.yaw = yaw;
        const mat3 turn(Y(yaw));
        auto p = solve(g);
        checkLegs(p);
        assert(glm::distance(turn * p.left.wrist, original.left.wrist) < .001f);
        assert(glm::distance(turn * p.right.wrist, original.right.wrist) < .001f);
        assert(glm::distance(p.left.shoulder, p.left.wrist) < .638f);
        assert(glm::distance(p.right.shoulder, p.right.wrist) < .638f);
        g.team.seat.role = Game::Team::Gunner;
        auto gunner = solve(g);
        checkLegs(gunner);
        assert(glm::distance(turn * gunner.left.support, g.team.seat.rotation()[1]) < .001f);
        g.team.seat.role = Game::Team::Pilot;
    }
}
} // namespace
int main() {
    sections();
    supportingSkin();
    climb();
    crew();
    puts("Passed moving wing, broken-section contact, jogs, crown, touchdown, alternating rails and crew poses");
}
