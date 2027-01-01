// Offline test of the embedded effects and the game's stereo audio callback.
// Build like tests/audio.cpp. Optional path writes a 48 kHz stereo float tape.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    static void spatial() {
        Flypast pass;
        assert(pass.follow(0, 40, 0) == 1);
        assert(pass.follow(.1f, 27, 0) > 1.15f);
        assert(pass.follow(.2f, 38, 0) < .9f);
        assert(pass.follow(.2f, 38, 0) < .9f); // same render tick
        assert(pass.follow(.3f, 41, 1) == 1);  // new slot owner
        assert(pass.follow(.4f, 100, 1) == 1); // teleport
        assert(pass.follow(.1f, 3, 1) == 1);   // rewind
        Game g;
        auto &d = g.fleet.emplace_back();
        AirAudio split;
        d.pose.v = wind;
        split.track(g);
        assert(abs(split.jetPanGoal) < .001f);
        d.mounting = 1;
        d.stress = .82f;
        split.track(g);
        assert(split.jetPanGoal < -.38f);
        d.stress = 0;
        d.mounting = 0;
        d.sheared = -1;
        split.track(g);
        assert(split.jetPanGoal > .38f);
        d.sheared = 0;
        d.pose.p = {13, 0, 0};
        d.pose.v = wind;
        AirAudio air;
        air.track(g);
        assert(air.jetPanGoal > .45f && air.jetRateGoal == 1);
        g.yaw = 3.14159265f;
        air.track(g);
        assert(air.jetPanGoal < -.45f && air.jetRateGoal == 1);
        g.velocity.x = 24;
        air.track(g);
        assert(air.jetRateGoal > 1.04f);
        g.velocity.x = -24;
        air.track(g);
        assert(air.jetRateGoal < .96f);
        d.wreck = .3f;
        air.track(g);
        assert(!air.roar.target && !air.jetMixGoal && !air.rotorMixGoal);
        d.wreck = -1;
        d.style = -1;
        air.track(g);
        assert(air.rotorPanGoal < -.32f && air.vanes.target > 0);
        d.style = 6;
        air.track(g);
        assert(air.turbine.target > 0 && !air.vanes.target && air.jetMixGoal < .3f);
        auto &courier = g.sections[0];
        g.crossingStarted = true;
        courier.owner = 3;
        courier.kind = Section::Courier;
        courier.pose.p = {18, 0, 0};
        courier.pose.v = wind + vec3(-23, 0, 0);
        g.velocity = {};
        air.track(g);
        auto &rotor = air.couriers[0];
        assert(rotor.target > 0 && rotor.side < -.62f && !air.couriers[1].target);
        float closing = rotor.speed;
        courier.pose.p.x = -18;
        air.track(g);
        assert(rotor.side > .62f && rotor.speed < closing);
        courier.owner = -1;
        air.track(g);
        assert(!rotor.target);
        ThreatVoice enemy;
        auto &e = g.foes[0];
        e.flyTime = 1;
        e.fighter = {32, 0, 0};
        enemy.track(g, 0);
        const float neutral = enemy.layer.speed;
        g.time += .1f;
        e.fighter.x = 16;
        enemy.track(g, 0);
        assert(enemy.layer.speed > neutral && enemy.layer.side < -.5f && enemy.layer.target > 0);
        g.time += .2f;
        e.fighter.x = -20;
        enemy.track(g, 0);
        assert(enemy.layer.speed < neutral && enemy.layer.side > .5f);
        e.flyTime = 0;
        enemy.track(g, 0);
        assert(!enemy.layer.target);
        g.speed = 21;
        g.ride = -1;
        air.track(g);
        float free = air.buffeting.target;
        g.ride = 0;
        g.foes[0].kind = Gunship;
        air.track(g);
        assert(air.buffeting.target < .25f * free && air.shieldGoal < .25f);
        g.fleet.clear();
        air.track(g);
        assert(!air.buffeting.target && !air.turbine.target);
    }

    static void storm(FILE *out) {
        Game g;
        g.fleet.emplace_back();
        g.floor = -1;
        g.seed = 0;
        g.weather = Weather::Storm;
        StormAudio rumble;
        auto at = [&](float t) {
            g.time = t;
            rumble.step(g);
        };
        at(Game::stormPeriod - timestep);
        assert(!rumble.roll.clip);
        at(Game::stormPeriod + timestep);
        const int delay = rumble.roll.delay;
        assert(rumble.roll.clip == &thunder && delay > int(.84f * rate) && delay < rate);
        float l = 0, r = 0;
        rumble.mix(l, r, false);
        assert(l == 0 && r == 0);
        at(g.time);
        assert(rumble.roll.delay == delay - 1);
        at(1.f); // rewind before the flash
        rumble.mix(l, r, false);
        assert(!rumble.roll.clip);
        Sound::Mixer m;
        m.master = .83f;
        m.inGame = m.enabled = true;
        m.scoreLevel = m.scoreTarget = 0;
        double side[2][2]{};
        float peak = 0;
        for (int pass = 0; pass < 2; ++pass) {
            g.yaw = pass ? -1.26f : 1.26f;
            // Let the previous recording finish before measuring the opposite bearing.
            for (int n = -1; n < 792; ++n) {
                g.time = Game::stormPeriod + n * timestep;
                m.storm.step(g);
                const int frames = n % 3 == 0 ? 334 : 333;
                float audio[334 * 2];
                m.render(audio, frames);
                for (int j = 0; j < 2 * frames; ++j) {
                    const float x = audio[j];
                    assert(std::isfinite(x));
                    if (n < 110)
                        assert(x == 0);
                    side[pass][j % 2] += x * x;
                    peak = max(peak, abs(x));
                }
                if (out)
                    std::fwrite(audio, sizeof(float), frames * 2, out);
            }
        }
        assert(!m.storm.roll.clip);
        assert(side[0][1] > 4 * side[0][0] && side[1][0] > 4 * side[1][1]);
        assert(peak > .01f && peak < .65f);
        std::printf(
            "Thunder delay %.3fs, peak %.4f, turn ratios %.2f and %.2f. Rewind cancels pending thunder.\n",
            double(delay) / rate, peak, side[0][1] / side[0][0], side[1][0] / side[1][1]);
    }

    static void stream(std::FILE *out) {
        Game g;
        g.floor = -1;
        g.fleet.emplace_back();
        g.fleet[0].pose.p = {0, 0, 100};
        g.fleet[0].pose.v = wind;
        Sound::Mixer m;
        m.master = .83f;
        m.enabled = m.inGame = true;
        m.scoreLevel = m.scoreTarget = 0;
        constexpr int frames = rate / 60;
        float block[frames * 2];
        float previous = 0, delta = 0, peak = 0;
        double levels[8]{}, side[2][2]{};
        for (int part = 0; part < 8; ++part) {
            g.current = Game::Still;
            g.currentFX = g.heat = g.draft = 0;
            g.speed = 24;
            g.gliding = part <= 1;
            g.diving = part == 5;
            g.velocity = {0, g.diving ? -25.f : 0.f, -g.speed};
            g.fleet[0].style = 0;
            switch (part) {
            case 1:
                g.current = Game::Wake;
                break;
            case 2:
                g.current = Game::Wash;
                break;
            case 3:
                g.current = Game::Exhaust;
                g.heat = .8f;
                break;
            case 4:
                g.current = Game::Draft;
                g.draft = 1;
                break;
            case 7:
                g.fleet[0].style = -1;
                break;
            }
            if (g.current != Game::Still)
                g.currentFX = .32f;
            m.windGoal = .4f;
            for (int i = 0; i < 180; ++i) {
                if (part > 5) {
                    g.velocity = {};
                    g.speed = 0;
                    m.windGoal = .11f;
                    g.fleet[0].pose.p = {i * .27f - 24.f, 0, 0};
                    g.fleet[0].pose.v = wind + vec3(16.2f, 0, 0);
                    m.rotorGoal = part == 7 ? .26f : 0;
                    m.jetGoal = part == 6 ? .24f : 0;
                }
                g.time += frames / float(rate);
                m.track(g);
                m.render(block, frames);
                for (int j = 0; j < frames * 2; ++j) {
                    float v = block[j];
                    assert(std::isfinite(v) && abs(v) < 1.f);
                    peak = max(peak, abs(v));
                    if (!(j % 2)) {
                        delta = max(delta, abs(v - previous));
                        previous = v;
                    }
                    if (i >= 30)
                        levels[part] += v * v;
                    if (part > 5 && i > 18 && i < 60)
                        side[0][j % 2] += v * v;
                    if (part > 5 && i > 120 && i < 162)
                        side[1][j % 2] += v * v;
                }
                if (out && std::fwrite(block, sizeof(float), frames * 2, out) != frames * 2)
                    std::abort();
            }
            levels[part] = std::sqrt(levels[part] / (150 * frames * 2));
            std::printf("Air section %d, RMS %0.4f\n", part, levels[part]);
        }
        assert(levels[1] > levels[0] * 1.1 && levels[2] > levels[0] && levels[3] > levels[0]);
        assert(levels[4] < levels[0] * .8 && levels[5] > levels[0]);
        assert(side[0][0] > 3 * side[0][1] && side[1][1] > 3 * side[1][0]);
        assert(peak < .8f && delta < .22f);
        m.effectLevel = m.effectTarget = 0;
        m.render(block, frames);
        for (float v : block)
            assert(v == 0);
        std::printf("Air peak %.4f, max sample step %.4f, side ratios %.2f and %.2f. Muted cleanly.\n", peak,
                    delta, side[0][0] / side[0][1], side[1][1] / side[1][0]);
    }
};
int main(int argc, char **argv) {
    auto *out = argc > 1 ? std::fopen(argv[1], "wb") : nullptr;
    assert(argc == 1 || out);
    AudioTest::spatial();
    auto *storm = argc > 2 ? std::fopen(argv[2], "wb") : nullptr;
    assert(argc <= 2 || storm);
    AudioTest::storm(storm);
    if (storm) std::fclose(storm);
    AudioTest::stream(out);
    if (out)
        std::fclose(out);
}
