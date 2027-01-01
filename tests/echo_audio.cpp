// Offline effects-only checks. Optional argument saves a 3 s, 48 kHz
// stereo f32le listening example using the same tape and contacts as play.
#include "../src/sound.cpp"
#include "../src/rewind.hpp"
#include <cassert>
#include <cstdio>

struct Meter {
    double l = 0, r = 0;
    float peak = 0;
    void read(float a, float b) {
        assert(std::isfinite(a) && std::isfinite(b));
        peak = max(peak, max(std::abs(a), std::abs(b)));
        l += a * a;
        r += b * b;
    }
    double energy() const { return l + r; }
};

static Meter cue(int kind, float offset, float warning = 0, bool radio = false) {
    Game g;
    EchoAudio a;
    g.echo.active = true;
    g.echo.p = {offset, 0, -1};
    g.echo.age = kind ? .7f : 0;
    g.echo.fired = kind == 1;
    g.echo.stepped = kind == 2;
    g.echo.stepFX = kind == 2 ? .32f : 0;
    if (kind == 3) {
        g.echo.p.z = offset == 0 ? -6.f : -1.f; // closest valid centre
        g.echo.active = false;
        g.echo.pulsed = true;
        g.echo.remaining = Game::Echo::pulseLife;
        g.flags = Pulse;
    }
    a.step(g);
    Meter m;
    for (int i = 0; i < (kind == 3 ? rate : rate / 2); ++i) {
        if (kind == 3 && i == rate / 7) {
            double progress = a.discharge.front.pos;
            a.step(g);
            assert(a.discharge.front.pos == progress); // no duplicate trigger
        }
        float l = 0, r = 0;
        a.mix(l, r, warning, radio);
        m.read(l, r);
    }
    assert(!a.sounding);
    return m;
}

static void spatial() {
    for (int i = 0; i < 4; ++i) {
        auto left = cue(i, -4), right = cue(i, 4), far = cue(i, 38), centre = cue(i, 0);
        auto lock = cue(i, -4, 1), speech = cue(i, -4, 0, true);
        printf("Cue %d: peak %.3f, side %.1f dB, distance %.1f dB, lock %.1f dB, voice %.1f dB\n", i,
               centre.peak, 10 * log10(left.l / left.r), 10 * log10(far.energy() / left.energy()),
               10 * log10(lock.energy() / left.energy()), 10 * log10(speech.energy() / left.energy()));
        assert(left.l > 8 * left.r && right.r > 8 * right.l && centre.peak > .026f && centre.peak < .45f);
        assert(far.energy() < .08 * left.energy() && far.energy() > 0);
        assert(lock.energy() < .35 * left.energy() && speech.energy() < .45 * left.energy());
        assert(cue(i, 64).energy() == 0);
    }
    Game g;
    EchoAudio audio;
    g.echo.active = true;
    g.echo.p.x = -6;
    audio.step(g);
    assert(audio.arrival.pan < -.5f);
    g.echo.age += timestep;
    g.yaw = 3.14159265f;
    audio.step(g);
    assert(audio.arrival.side > .5f);
}

static void gates() {
    Game g;
    EchoAudio a;
    g.echo.active = g.echo.fired = true;
    for (bool *blocked :
         {&g.rules.peaceful, &g.linked, &g.racing, &g.shop, &g.won, &g.convoy.active, &g.dead}) {
        *blocked = true;
        a.step(g);
        assert(!a.sounding);
        *blocked = false;
    }
    g.time = 8;
    a.step(g);
    assert(a.count == 1 && a.arrival.playing());
    g.time -= 1;
    a.clock(g);
    for (int i = 0; i < rate / 6; ++i) {
        float l = 0, r = 0;
        a.mix(l, r, 0, false);
    }
    assert(!a.sounding);
    a.step(g);
    assert(a.count == 1 && a.arrival.playing());
    float peak = 0;
    for (int i = 0; i < 144; ++i) {
        g.time += timestep;
        g.echo.age += timestep;
        a.step(g);
        for (int n = 0; n < rate / 144; ++n) {
            float l = 0, r = 0;
            a.mix(l, r, 0, false);
            peak = max(peak, std::abs(l));
        }
    }
    printf("Continuous trigger: %u reports, peak %.3f\n", a.count, peak);
    assert(a.count <= 16 && a.count >= 12 && peak < .45f);
}

static float scoreDip(bool shot, float x, float warning = 0, bool voice = false) {
    Game g;
    EchoAudio a;
    g.echo.active = true;
    g.echo.age = shot ? 1.f : 0.f;
    g.echo.p = {x, 0, -1};
    g.echo.fired = shot;
    a.step(g);
    float previous = 0, peak = 0;
    for (int n = 0; n < rate; ++n) {
        float l = 0, r = 0;
        const float dip = a.mix(l, r, warning, voice);
        assert(dip >= 0 && dip < .24f && std::abs(dip - previous) < .001f);
        peak = max(peak, dip);
        previous = dip;
    }
    assert(previous == 0);
    return peak;
}

static void priority() {
    for (bool shot : {true, false}) {
        assert(scoreDip(shot, 0) > (shot ? .18f : .22f));
        assert(!scoreDip(shot, 64));
        assert(!scoreDip(shot, 0, 1));
        assert(!scoreDip(shot, 0, 0, true));
    }
    Game g;
    EchoAudio a;
    g.echo.active = g.echo.fired = true;
    g.echo.age = 1;
    g.echo.p = {0, 0, -2};
    for (int tick = 0; tick < 144; ++tick) {
        a.step(g);
        for (int n = 0; n < rate / 144; ++n) {
            float l = 0, r = 0;
            const float dip = a.mix(l, r, 0, false);
            if (tick >= 90) assert(!dip); // No pumping under a sustained burst.
        }
        g.echo.age += timestep;
    }
    assert(a.count > 10);
}

struct AudioTest {
    // Compare the same live pulse at the player, then relay it via a
    // runner to either side. Use the actual mixer at full SFX level.
    static void ignition(FILE *out) {
        for (int side : {0, -1, 1}) {
            Sound sound;
            auto &m = *(sound.mixer = new Sound::Mixer);
            m.enabled = m.inGame = true;
            m.master = 1.f;
            m.scoreLevel = m.scoreTarget = 0;
            Run run;
            run.begin(1, {});
            run.stage = 6;
            Game g;
            g.stage(run, 0);
            g.echo.active = true;
            g.echo.p = g.p + vec3(12 * side, 0, -6);
            g.echo.age = .63f;
            g.echo.remaining = .8f;
            Meter all;
            int played = 0;
            for (int tick = 0; tick < 180; ++tick) {
                g.step({.pulse = tick == 16, .ignite = side != 0});
                sound.battle(g);
                if (tick == 16)
                    assert(bool(g.flags & Pulse) && m.echo.discharge.playing() == (side != 0));
                float block[670]{};
                const int next = (rate * (tick + 1) + 72) / 144;
                m.render(block, next - played);
                for (int i = 0; i < next - played; ++i)
                    all.read(block[i * 2], block[i * 2 + 1]);
                if (out) {
                    auto n = std::fwrite(block, sizeof(float) * 2, next - played, out);
                    assert(n == size_t(next - played));
                }
                played = next;
            }
            printf("EMP side %d: peak %.3f, balance %.2f dB\n", side, all.peak, 10 * log10(all.r / all.l));
            assert(all.peak < .98f && all.peak > .08f && !m.echo.sounding);
            if (side) assert((all.r - all.l) * side > 0);
        }
    }

    static void listen(FILE *out) {
        Sound sound;
        auto &m = *(sound.mixer = new Sound::Mixer);
        m.enabled = m.inGame = true;
        m.master = .83f;
        m.scoreLevel = m.scoreTarget = 0;
        Rewind rewind;
        Game g;
        g.floor = -1;
        g.echo.active = true;
        Game past;
        for (int tick = 0; tick < 3 * 144; ++tick) {
            past.p.x = clamp((tick - 166) * .075f, -4.f, 4.f);
            past.echoRange = tick == 83 || tick == 253 || tick == 269 || tick == 370 ? 14.f : 0.f;
            rewind.take.emplace_back(past);
        }
        Meter all;
        int played = 0;
        for (int tick = 0; tick < 3 * 144; ++tick) {
            g.flags = 0;
            g.time += timestep;
            rewind.play(g);
            Input input{};
            if (tick == 166) {
                g.p.y = 1.65f;
                input.hold = true;
            }
            g.echoTick(g.p, input);
            if (tick == 370) {
                auto &e = g.foes[0];
                e.hp = 1;
                e.pos = {-6, 2, -3};
                e.kind = Hornet;
                e.locked = true;
            }
            sound.battle(g);
            if (tick == 166)
                assert(m.echo.spring.playing() && g.echo.stepped);
            if (tick == 231)
                assert(!m.echo.spring.playing() && m.echo.spent);
            if (tick == 253) {
                sound.battle(g);
                assert(m.echo.count == 2 && !m.head);
            }
            float block[670]{};
            const int next = (rate * (tick + 1) + 72) / 144;
            m.render(block, next - played);
            for (int i = 0; i < next - played; ++i)
                all.read(block[i * 2], block[i * 2 + 1]);
            if (out) {
                size_t written = std::fwrite(block, sizeof(float) * 2, next - played, out);
                assert(written == size_t(next - played));
            }
            played = next;
        }
        assert(m.echo.count == 4 && m.incoming.count == 1 && !m.head);
        assert(all.peak < .8f && all.peak > .05f && all.energy() > 1);
        printf("Tape: %u reports, 1 spring, %u warning, %.3f peak\n", m.echo.count, m.incoming.count,
               all.peak);
        g.echo.age += timestep;
        g.echo.fired = true;
        sound.battle(g);
        assert(m.echo.sounding);
        // Slow motion shares the reversed-wind control with a rewind.
        // Only a jump back in game time should cancel an active echo.
        sound.volumes(1.f, 0.f, 1.f, .44f);
        assert(!m.echo.fading);
        m.voice.send({2, 0, .4f});
        float speech[1024]{};
        m.render(speech, 512);
        assert(m.echo.level < .61f && m.voice.sound.length > 0);
        g.time -= 1.f;
        sound.enemies(g);
        assert(m.echo.fading);
        sound.quietRoom();
        assert(!m.echo.sounding);
    }
};

int main(int argc, char **argv) {
    // A second output adds an isolated stock / left / right EMP comparison.
    auto *pulse = argc == 3 ? std::fopen(argv[2], "wb") : nullptr;
    assert(pulse || argc < 3);
    AudioTest::ignition(pulse);
    if (pulse)
        std::fclose(pulse);
    auto *file = argc >= 2 ? std::fopen(argv[1], "wb") : nullptr;
    assert(file || argc == 1);
    priority();
    spatial();
    gates();
    AudioTest::listen(file);
    if (file)
        std::fclose(file);
}
