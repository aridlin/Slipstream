#include "flight.hpp"
#include "rewind.hpp"
#include <cassert>
#include <cstdio>

static Game approach(unsigned seed, int route, bool peaceful = true) {
    Game g;
    Run run;
    run.begin(seed, {});
    run.stage = 15;
    if (peaceful)
        g.rules = FlightRules::preset(FlightRules::Peaceful);
    g.stage(run, route);
    assert(g.hasTanker());
    g.floor = g.last = 4;
    g.started = g.charged = true;
    g.time = 3.75f + .175f * (seed % 47);
    for (auto &d : g.fleet)
        d.old = d.pose = d.at(g.time);
    g.p = g.fleet[4].pose.world({6.85f * g.tankerSide(), -.49f, .8f});
    vec3 dir = g.hose(0) - g.p;
    g.yaw = atan2f(-dir.x, -dir.z);
    g.velocity = vec3(-sinf(g.yaw), 0, -cosf(g.yaw)) * 17.f;
    return g;
}

static int travel(Game &g, int burst, int bail = 0, bool held = false) {
    bool latched = false, launched = false;
    for (int n = 0; n < 490 && !g.dead; ++n) {
        Input i;
        i.jump = n == 0 || (bail == 1 && g.reel.latched && g.reel.age > .31f);
        i.dive = bail == 2 && g.reel.latched && g.reel.age > .31f;
        i.f = !latched;
        i.dash = n == burst;
        i.hold = held;
        g.step(i);
        if (g.flags & Couple) {
            assert(!latched && !g.charged);
            latched = true;
        }
        if (g.reel.latched && g.reel.age > .15f)
            assert(glm::distance(g.p + vec3(0, 1.91f, 0), g.hose(g.reel.u)) < .001f);
        if (g.flags & Uncouple) {
            assert(g.charged && latched);
            if (bail) {
                assert(bail == 1 ? g.velocity.y > 8 : g.velocity.y < -6);
                return 3;
            }
            launched = true;
        }
        if (g.floor >= 0 && n > 3)
            break;
    }
    return launched ? (g.floor == 7 ? 2 : 1) : 0;
}
int main() {
    int valid = 0, caught = 0, landed = 0;
    for (bool glide : {false, true})
        for (unsigned seed = 1; seed <= 60; ++seed)
            for (int route = 0; route < 3; route++) {
                auto g = approach(seed, route);
                bool joined = false, success = false;
                for (int n = 35; n <= 86; n += 4) {
                    auto trial = g;
                    int score = travel(trial, n, 0, glide);
                    joined |= score > 0;
                    success |= score == 2;
                    if (score == 2) {
                        if (seed == 1)
                            printf("Tanker route %d catches at tick %d\n", route, n);
                        assert(travel(g, n, 1, glide) == 3);
                        auto dive = approach(seed, route);
                        assert(travel(dive, n, 2, glide) == 3);
                        break;
                    }
                }
                if (!success)
                    printf("seed %u/%d caught %d deck %d roll %.2f drift %.2f long %.2f\n", seed, route,
                           int(joined), g.fleet[7].style, g.fleet[4].pose.roll * g.tankerSide(),
                           (g.hose(0) - g.p).x * g.tankerSide(), (g.hose(0) - g.p).y);
                ++valid;
                caught += joined;
                landed += success;
            }
    auto untouched = approach(5, 1);
    assert(travel(untouched, -1) == 0);
    auto check = approach(9, 1);
    check.convoy.active = true;
    assert(!check.hasTanker());
    check.convoy.active = false;
    check.run.stage = 14;
    assert(!check.hasTanker());
    assert(valid == landed);
    printf("Tanker %d approaches, %d catches, %d landed\n", valid, caught, landed);
}
