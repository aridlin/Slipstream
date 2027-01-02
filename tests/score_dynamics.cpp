// Existing instrumental bank only. Exercise the live score without a device.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

namespace {
struct Meter {
    double power = 0, width = 0;
    float peak = 0;
    int count = 0;
    void read(float l, float r) {
        assert(std::isfinite(l) && std::isfinite(r));
        power += (l * l + r * r) * .5;
        width += (l - r) * (l - r);
        peak = std::max({peak, std::abs(l), std::abs(r)});
        ++count;
    }
    double rms() const { return std::sqrt(power / count); }
};

using Passage = std::array<Meter, 18>;
Passage passage(int hz) {
    // Change on whole seconds so both control clocks sample the same events.
    // 0..2 straight, 2..6 sustained style, 6..9 style decay, 9..12 attacked,
    // 12..15 threat clear, then three seconds without any movement.
    Music music;
    Passage result;
    for (int sec = 0; sec < int(result.size()); ++sec) {
        const ScoreFlight f{sec >= 2 && sec < 9 ? 910 : 0, sec >= 9 && sec < 12};
        for (int b = 0; b < hz; ++b) {
            music.control(sec >= 15 ? 0 : 19, 0, .35f, 0, 1, false, 813, f);
            for (int i = b * rate / hz; i < (b + 1) * rate / hz; ++i) {
                float l = 0, r = 0;
                music.mix(l, r);
                result[sec].read(l, r);
            }
        }
    }
    return result;
}

void pacing() {
    auto slow = passage(30), fast = passage(144);
    for (size_t n = 0; n < slow.size(); ++n) {
        assert(slow[n].power == fast[n].power && slow[n].width == fast[n].width);
        printf("%2zu s RMS %.4f, width %.4f, peak %.4f\n", n, slow[n].rms(),
               std::sqrt(slow[n].width / rate), slow[n].peak);
        assert(slow[n].peak < .81f);
    }
    // Both movement and rest keep the band playing. Combat still resolves.
    assert(slow[5].rms() > .045);
    assert(slow[8].rms() > slow[5].rms() * .65);
    assert(slow[10].rms() > .045);
    assert(slow[13].rms() > slow[14].rms() * .55);
    assert(slow[17].rms() > slow[1].rms() * .45);
    assert(slow[5].width > slow[1].width);
}

void continuity() {
    // At constant speed a pause and same-stage retry must be sample-exact.
    for (bool classic : {false, true}) {
        Music direct, interrupted;
        for (int state : {1, 2, 5, 1}) {
            direct.control(18, 3, .4f, 0, 1, false, 408, {}, classic);
            interrupted.control(18, 3, .4f, 0, state, false, 408, {}, classic);
            Meter heard;
            for (int i = 0; i < rate * 2; ++i) {
                float l = 0, r = 0, a = 0, b = 0;
                interrupted.mix(l,r);
                direct.mix(a,b);
                assert(l == a && r == b);
                if (i >= rate) heard.read(l,r);
            }
            assert(heard.rms() > .005);
        }
        // Switching while paused changes what we hear immediately.
        interrupted.control(18, 3, .4f, 0, 2, false, 408, {}, !classic);
        Meter changed, difference;
        for (int i = 0; i < rate; ++i) {
            float l = 0, r = 0, a = 0, b = 0;
            interrupted.mix(l,r);
            direct.mix(a,b);
            changed.read(l,r);
            difference.read(l-a,r-b);
        }
        assert(changed.rms() > .005 && difference.rms() > .005);
    }
}

void stress() {
    Music music;
    Meter meter;
    for (int tick = 0; tick < 300 * 144; ++tick) {
        const int phase = tick / 144 % 30;
        const int state = phase == 15 ? 2 : phase == 27 ? 5 : 1;
        const bool quiet = phase == 22;
        const ScoreFlight f{tick % 4260, tick % 715 < 228};
        // Drive every event on every tick, including transitions into
        // silence, pause and retry with a new seed.
        music.control(32, 21, .981f, Perfect | Touch | Kill | Catch | Burst, state,
                      quiet, 105 + tick / (30 * 144), f);
        const int frames = (tick + 1) * rate / 144 - tick * rate / 144;
        for (int i = 0; i < frames; ++i) {
            float l = 0, r = 0;
            music.mix(l, r);
            meter.read(l, r);
            if (quiet && tick % 144 > 36) assert(!l && !r);
        }
    }
    printf("Five-minute event stress, %d frames, RMS %.4f peak %.4f\n",
           meter.count, meter.rms(), meter.peak);
    assert(meter.count == 300 * rate && meter.rms() > .03 && meter.peak < .81f);
}
} // namespace

struct AudioTest {
    static void jumpContinuity() {
        // Compare equal inputs to the score across repeated one-second jumps,
        // a long glide, a threat clearing mid-jump, and a stationary interval.
        Sound deck, jumps;
        deck.mixer = new Sound::Mixer;
        jumps.mixer = new Sound::Mixer;
        deck.mixer->enabled = jumps.mixer->enabled = true;
        Game g;
        g.endless(20819, 0, FlightRules::preset(FlightRules::Peaceful));
        for (int tick = 0; tick < 24 * 60; ++tick) {
            const bool flying = tick < 600 ? tick % 60 < 48 : tick % 240 < 207;
            const int flags = tick == 750 ? NearMiss : 0;
            const float speed = tick < 1080 ? 18.f : 0.f;
            g.floor = 0;
            deck.enemies(g);
            g.floor = flying ? -1 : 0;
            jumps.enemies(g);
            for (auto *s : {&deck, &jumps})
                s->score(speed, 3, .46f, flags, 1, false, g.seed);
            for (int i = 0; i < rate / 60; ++i) {
                float dl = 0, dr = 0, jl = 0, jr = 0;
                deck.mixer->music.mix(dl, dr);
                jumps.mixer->music.mix(jl, jr);
                assert(dl == jl && dr == jr);
            }
        }
    }

    static void startup() {
        for (bool masterOff : {true, false}) {
            Sound s;
            s.mixer = new Sound::Mixer;
            auto &m = *s.mixer;
            m.enabled = true;
            s.volumes(masterOff ? 0.f : 1.f, masterOff ? 1.f : 0.f, masterOff ? 1.f : 0.f);
            s.score(15, 3, .7f, 0, 1, false, 408);
            s.update(timestep, 23, true, .75f, true);
            s.step();
            for (int i = 0; i < 8; ++i) {
                float samples[1024]{};
                m.render(samples, 512);
                for (float sample : samples) assert(!sample);
            }
            s.volumes(1, 1, 1);
            assert(!m.scoreLevel && !m.effectLevel); // Subsequent changes still ramp.
        }
    }

    static void controls() {
        Sound s;
        s.mixer = new Sound::Mixer;
        auto &m = *s.mixer;
        m.enabled = true;
        Game g;
        Run run;
        run.begin(1, {});
        g.stage(run, 0);
        g.style.points = 915;
        g.style.remaining = Game::Style::window;
        g.floor = -1;
        s.enemies(g);
        assert(m.scoreFlight.style == 915 && !m.scoreFlight.danger);
        m.incoming.slots[0].active = true;
        s.enemies(g);
        assert(m.scoreFlight.danger);
        g.rules.peaceful = true;
        s.enemies(g);
        assert(!m.scoreFlight.danger);
        auto level = [&](float master, float score, bool muted, bool quiet) {
            s.volumes(master, score, 0);
            s.mute(muted);
            g.floor = 0;
            s.enemies(g);
            s.score(15, 3, .7f, 0, 1, quiet, 408);
            Meter meter;
            for (int i = 0; i < 80; ++i) {
                float buffer[1024]{};
                m.render(buffer, 512);
                if (i > 28)
                    for (int j = 0; j < 1024; j += 2)
                        meter.read(buffer[j], buffer[j + 1]);
            }
            return meter.peak;
        };
        assert(level(1, 1, false, false) > .02f);
        assert(level(0, 1, false, false) < 1e-6f);
        assert(level(1, 0, false, false) < 1e-6f);
        assert(level(1, 1, true, false) < 1e-6f);
        assert(level(1, 1, false, true) < 1e-6f);
        assert(level(1, 1, false, false) > .02f);
    }
};

int main() {
    AudioTest::jumpContinuity();
    pacing();
    continuity();
    AudioTest::startup();
    AudioTest::controls();
    stress();
}
