#include "rewind.hpp"
#include <cassert>
#include <cstdio>

namespace {
void cross(unsigned seed, int route) {
    Run run;
    run.begin(seed, {});
    run.stage = 27;
    Game g;
    g.stage(run, route);
    assert(g.weather == Weather::Storm && g.stormStrength() == 1 && g.dist > 0);
    // Compare a strike at its peak to the undamped wind and light.
    g.time = Game::stormPeriod + .065f - (g.seed % 31) * .1f;
    assert(abs(g.boltSide() - sinf(31 + .83f)) < .00001f);
    const float wind = g.gust();
    float previous = 1;
    auto at = [&](float fraction) { g.p.z = -cruise * g.time - fraction * g.dist; };
    for (int i = 0; i <= 100; ++i) {
        at(.01f * i);
        const float strength = g.stormStrength();
        assert(strength >= 0 && strength <= previous && previous - strength < .04f);
        assert(abs(g.lightning() - strength) < .00001f);
        assert(abs(g.gust() - strength * wind) < .00001f);
        if (i <= 41) assert(strength == 1);
        if (i == 61) assert(abs(strength - .5f) < .00001f);
        if (i > 80) assert(strength == 0);
        // A dive still feels crosswind, without sampling any other wakes.
        g.diving = true;
        g.velocity = {};
        g.airflow();
        assert(abs(g.velocity.x - g.gust() * timestep) < .00001f);
        previous = strength;
    }
    g.diving = false;
    for (bool *mode : {&g.linked, &g.racing, &g.convoy.active, &g.rules.peaceful, &g.run.fixedLoadout}) {
        *mode = true;
        assert(g.stormStrength() == 1);
        *mode = false;
    }
    for (int stage : {4,9,15,17,24}) {
        g.run.stage = stage;
        assert(Game::forecast(stage) == Weather::Storm && g.stormStrength() == 1);
        assert(g.gust() == wind);
    }
    g.run.stage = 27;
    g.weather = Weather::Sunrise;
    assert(!g.stormStrength() && !g.gust() && !g.lightning());
    g.weather = Weather::Storm;

    // Record a real deck inside the band and rewind back to it from clear air.
    for (int i = 0; i < int(g.fleet.size()); ++i) {
        auto &d = g.fleet[i];
        d.pose = d.at(g.time);
        g.floor = g.last = i;
        g.p = d.pose.world({0, roof(d.hull(), 0, 0), 0});
        if (g.stormStrength() > .2f && g.stormStrength() < .8f)
            break;
    }
    Rewind tape;
    const auto sample = [&] {
        return std::array{g.stormClock(), g.boltSide(), g.lightning(), g.stormStrength(), g.gust()};
    };
    const auto expected = sample();
    assert(g.stormStrength() > .2f && g.stormStrength() < .8f && Rewind::safe(g));
    g.run.lives = 2;
    tape.record(g);
    g.time += 3.f;
    at(.91f);
    assert(!g.stormStrength() && !g.gust());
    tape.start(g);
    tape.advance(g, 2.f);
    assert(!tape.active && sample() == expected);
}
} // namespace

int main() {
    for (unsigned seed : {1u, 57u, 9849u})
        for (int route = 0; route <= 2; ++route)
            cross(seed, route);
    std::puts("Flight 27 weather, gusts, lightning and rewind passed for nine formations");
}
