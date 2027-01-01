// Exercise the real SDL callback mixer offline. The optional argument
// captures five flybys as interleaved stereo f32le at 48 kHz.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    static void weapons() {
        for (int kind = Riveter; kind <= Flak; ++kind) {
            for (bool quick : {false, true}) {
                Game g;
                g.run.stage = 5;
                g.run.gun = kind;
                if (quick)
                    g.run.upgrades |= 1 << Overclock;
                g.syncHands();
                g.flags = Fire;
                g.shotFX = .16f;
                const float duration = g.primaryDuration(kind);
                const int frames = int(duration * rate);
                Sound::Mixer m;
                m.enabled = m.inGame = true;
                m.master = .83f;
                m.fire(g);
                assert(m.actions[0].count && !m.actions[1].count);
                if (kind == Shotgun) {
                    const float contacts[] = {0, 0, .09f, .191f, .206f, .493f, .608f, .688f};
                    assert(m.actions[0].count == int(std::size(contacts)));
                    assert(m.duck > 0 && m.actions[0].cuts[0].sample.clip == &moss);
                    assert(m.actions[0].cuts[7].sample.clip == &breech);
                    for (int i = 0; i < m.actions[0].count; ++i)
                        assert(abs(m.actions[0].cuts[i].sample.delay - duration * contacts[i] * rate) <= 1.f);
                }
                std::vector<float> out(2 * (frames + 32));
                m.render(out.data(), frames + 32);
                float peak = 0;
                double left = 0, right = 0;
                for (int i = 0; i < frames + 32; ++i) {
                    float l = out[2*i], r = out[2*i+1];
                    assert(std::isfinite(l) && std::isfinite(r));
                    peak = max({peak, abs(l), abs(r)});
                    if (i > frames * 2 / 3) {
                        left += l*l;
                        right += r*r;
                    }
                    if (i >= frames)
                        assert(!l && !r);
                }
                std::printf("Primary %d at %.3f s, peak %.3f, return RMS %.4f\n",
                            kind, duration, peak, sqrt(3 * left / frames));
                assert(peak > .08f && peak < .91f && left > 1.5 * right && left > .01);
                assert(!m.actions[0].count);
            }
        }
        // An older left flash must not be replayed by an alternate shot.
        Game g;
        g.run.stage = 5;
        g.run.gun = RailLance;
        g.run.second = Shotgun;
        g.run.handsOut = 3;
        g.syncHands();
        g.flags = Fire;
        g.shotFX = .15f;
        g.altShotFX = .16f;
        Sound::Mixer m;
        m.master = .83f;
        m.enabled = m.inGame = true;
        m.fire(g);
        assert(!m.actions[0].count && m.actions[1].count == 8);
        g.shotFX = .16f;
        m.fire(g);
        assert(m.actions[0].count == 5 && m.actions[1].count == 8);
        const int frames = int(max(g.primaryDuration(RailLance), g.primaryDuration(Shotgun)) * rate) + 32;
        std::vector<float> both(2 * frames);
        m.render(both.data(), frames);
        float peak = 0;
        for (float v : both)
            peak = max(peak, abs(v));
        assert(peak < .95f && !m.actions[0].count && !m.actions[1].count);
        g.run.handsOut = 2;
        g.syncHands();
        g.altShotFX = 0;
        m.fire(g);
        assert(!m.actions[0].count && m.actions[1].count == 8);
        assert(m.actions[1].cuts[0].sample.pan > 0);
        m.effectLevel = m.effectTarget = 0;
        m.render(both.data(), frames);
        for (float v : both)
            assert(v == 0);
        assert(!m.head);
    }

    static void impacts() {
        // Use the packed sounds and the real callback, independent of SDL devices.
        auto render = [](int lost, bool armor, float side, int flags, bool mute = false) {
            Sound::Mixer m;
            Game g;
            g.flags = flags;
            g.hitCue.direction = {side, 0, 0};
            g.hitCue.lost = lost;
            g.hitCue.armor = armor;
            m.enabled = m.inGame = true;
            m.master = .83f;
            if (mute)
                m.effectLevel = m.effectTarget = 0;
            m.damage.start(g);
            if (flags & Detonation)
                m.detonate();
            std::vector<float> result(rate);
            // The visual cue persists, but later contacts must not restart these sounds.
            m.render(result.data(), rate / 10);
            g.flags = Contact;
            m.damage.start(g);
            m.render(result.data() + 2 * (rate / 10), rate / 2 - rate / 10);
            return result;
        };
        auto energy = [](const auto &clip, int begin, int end, int channel) {
            double s = 0;
            for (int i = begin * 48; i < end * 48; ++i) {
                float v = clip[2 * i + channel];
                s += v * v;
            }
            return sqrt(s / ((end - begin) * 48));
        };
        double tails[3]{};
        for (int cue : {0, 1, 2}) {
            auto right = render(cue, !cue, 1, Impact), left = render(cue, !cue, -1, Impact);
            auto burst = render(cue, !cue, 1, Impact | Detonation | Blast);
            double peak = 0, underBlast = 0;
            for (size_t i = 0; i < right.size(); ++i) {
                assert(std::isfinite(right[i]) && std::isfinite(burst[i]));
                peak = std::max(peak, std::abs(double(right[i])));
                underBlast = std::max(underBlast, std::abs(double(burst[i])));
            }
            tails[cue] = energy(right, 190, 290, 1);
            assert(peak < .93 && underBlast < .95);
            std::printf("Damage %d RMS R/L %.4f/%.4f, late %.4f, peak %.3f, with blast %.3f\n", cue,
                        energy(right, 0, 120, 1), energy(right, 0, 120, 0), tails[cue], peak, underBlast);
            assert(energy(right, 0, 15, 1) > .05);
            assert(energy(right, 0, 50, 1) > 1.5 * energy(right, 0, 50, 0));
            assert(energy(left, 0, 50, 0) > 1.5 * energy(left, 0, 50, 1));
            assert(energy(burst, 0, 50, 1) > 1.4 * energy(burst, 0, 50, 0));
            assert(energy(right, 481, 500, 0) == 0);
        }
        // Shattering armour dissipates first, heavy damage has a second thump.
        assert(tails[0] < tails[1] * .45 && tails[2] > tails[1] * 1.12);
        for (float v : render(0, false, 1, Impact))
            assert(v == 0);
        for (float v : render(1, false, 1, Contact | Foot))
            assert(v == 0);
        for (float v : render(1, false, 1, Impact, true))
            assert(v == 0);
    }

    static void run(std::FILE *out) {
        weapons();
        impacts();
        std::vector<std::vector<float>> clips;
        for (int kind = Hornet; kind <= Gunship; ++kind) {
            Game game;
            auto &e = game.foes[0];
            e.kind = kind;
            e.hp = e.plating();
            Sound::Mixer m;
            m.enabled = m.inGame = true;
            auto &samples = clips.emplace_back();
            float peak = 0;
            double first[2]{}, last[2]{}, rms = 0;
            for (int block = 0; block < 360; ++block) {
                float t = block / 300.f;
                e.age = 2.f * t;
                e.locked = t > .40f;
                e.pos = {36.f * (2 * t - 1), 2.f, -8.f};
                if (block == 300)
                    e.hp = 0;
                m.track(game);
                float stereo[1600];
                m.render(stereo, 800);
                for (int i = 0; i < 1600; ++i) {
                    const float y = stereo[i];
                    assert(std::isfinite(y));
                    peak = std::max(peak, std::abs(y));
                    rms += y * y;
                    if (block < 100)
                        first[i % 2] += y * y;
                    if (block >= 200)
                        last[i % 2] += y * y;
                    if (block >= 330)
                        assert(std::abs(y) < .00004f);
                }
                samples.insert(samples.end(), stereo, stereo + 1600);
                if (out)
                    assert(std::fwrite(stereo, sizeof(float), 1600, out) == 1600);
            }
            rms = sqrt(rms / samples.size());
            std::printf("%s moving stereo RMS %.4f, peak %.4f\n", e.name(), rms, peak);
            assert(rms > .009 && peak < .99f);
            assert(first[0] > 2 * first[1] && last[1] > 2 * last[0]);
            for (auto &other : clips) {
                if (&other == &samples)
                    continue;
                double diff = 0;
                for (size_t j = 0; j < samples.size(); ++j)
                    diff += std::abs(samples[j] - other[j]);
                assert(diff / samples.size() > .009);
            }
            e.hp = 1;
            m.track(game);
            m.effectTarget = m.effectLevel = 0;
            float empty[1600];
            m.render(empty, 800);
            for (float v : empty)
                assert(v == 0);
        }
    }
};

int main(int argc, char **argv) {
    auto *out = argc > 1 ? std::fopen(argv[1], "wb") : nullptr;
    assert(argc == 1 || out);
    AudioTest::run(out);
    if (out)
        std::fclose(out);
}
