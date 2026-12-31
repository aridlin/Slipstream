#include "music.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

// Optional argv[1] captures interleaved little-endian 48 kHz stereo float.
int main(int argc, char **argv) {
    Music music;
    std::FILE *out = argc > 1 ? std::fopen(argv[1], "wb") : nullptr;
    if (argc > 1 && !out)
        return 2;
    auto passage = [&](int state, int seconds, float speed, int chain, bool muted = false) {
        float peak = 0;
        double power = 0, stereo = 0;
        for (int block = 0; block < seconds * 60; block++) {
            int flags = state == 3           ? (block % 329 == 147 ? 512 : 0)
                        : block % 198 == 117 ? 258
                        : block % 177 == 109 ? 128
                        : block % 241 == 9   ? 4
                        : block % 299 == 15  ? 1024
                        : block % 316 == 298 ? 8
                                             : 0;
            music.control(speed, chain, float(block) / (seconds * 60), flags, state, muted, 897);
            float output[1600] = {};
            for (int i = 0; i < 1600; i += 2) {
                float &l = output[i];
                float &r = output[i + 1];
                music.mix(l, r);
                assert(std::isfinite(l) && std::isfinite(r));
                peak = std::max({peak, std::abs(l), std::abs(r)});
                power += (l * l + r * r) * .5;
                stereo += (l - r) * (l - r);
                if ((muted || state == 2) && block > 15)
                    assert(!l && !r);
            }
            if (out && std::fwrite(output, sizeof(float), 1600, out) != 1600)
                return false;
        }
        const double rms = std::sqrt(power / (seconds * 48000));
        std::printf("state %d   RMS %.4f   peak %.4f\n", state, rms, peak);
        assert(peak < .85f);
        if (state != 2 && !muted)
            assert(stereo > .01 && rms > .003);
        return true;
    };
    bool pass = passage(0, 8, 0, 0) && passage(1, 6, 9, 0) && passage(1, 26, 24, 7) && passage(2, 1, 0, 0) &&
                passage(1, 3, 20, 3) && passage(5, 1, 0, 0) && passage(1, 4, 17, 1) && passage(3, 19, 0, 0) &&
                passage(4, 7, 0, 0) && passage(0, 1, 0, 0, true);
    if (out && std::fclose(out))
        return 3;
    return pass ? 0 : 1;
}
