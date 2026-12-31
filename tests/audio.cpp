// Exercise the real SDL callback mixer offline. The optional argument
// captures five flybys as interleaved stereo f32le at 48 kHz.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    static void run(std::FILE *out) {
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
