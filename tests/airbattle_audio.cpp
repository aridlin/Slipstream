#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

int main(int argc, char **argv) {
    Game g;
    g.fleet.resize(16);
    g.fleet[6].base.x = -6.25f;
    g.run.stage = 25;
    BattleAudio sky;
    float peak = 0, left = 0, right = 0;
    unsigned volleys = 0;
    FILE *tape = argc > 1 ? std::fopen(argv[1], "wb") : nullptr;
    for (int pass = 0; pass < 5; ++pass) {
        g.sorties = {};
        // Track the formation at 60 Hz. The callback runs at 48 kHz.
        for (int frame = 0; frame < 5 * 60; ++frame) {
            g.p = wind * g.time;
            g.sorties[pass] = frame / 60.f;
            const auto prior = sky.head;
            sky.track(g);
            const auto after = sky.head;
            sky.track(g);
            assert(sky.head == after);
            volleys += after - prior;
            for (int j = 0; j < 800; ++j) {
                float l = 0, r = 0;
                sky.mix(l, r);
                assert(std::isfinite(l) && std::isfinite(r));
                peak = max(peak, max(abs(l), abs(r)));
                left += abs(l - r);
                right += abs(l + r);
                if (tape) {
                    const float pair[]{l, r};
                    std::fwrite(pair, sizeof(float), 2, tape);
                }
            }
            g.time += 1.f / 60.f;
        }
    }
    assert(peak > .01f && peak < .88f && left > .02f * right && volleys >= 26);
    g.rules = FlightRules::preset(FlightRules::Peaceful);
    sky.track(g);
    assert(!sky.live && !sky.head && !sky.jets[0].target && !sky.jets[1].target);
    if (tape)
        std::fclose(tape);
    printf("Flight 25 effects: %u shots and impact layers, peak %.3f, stereo difference %.3f.\n",
           volleys, peak, left / right);
}
