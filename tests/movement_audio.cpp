#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    static void run() {
        Sound s;
        s.mixer = new Sound::Mixer;
        auto &m = *s.mixer;
        m.master = .83f;
        m.enabled = m.inGame = true;
        m.scoreLevel = m.scoreTarget = 0;
        Game g;
        g.fleet.resize(2);
        g.floor = 0;
        g.mantle = -1;
        g.fleet[0].style = 0;
        g.fleet[1].style = 4;
        std::vector<float> out;
        auto render = [&](int ms) {
            const int frames = rate * ms / 1000;
            size_t current = out.size();
            out.resize(current + 2 * frames);
            m.render(out.data() + current, frames);
            s.nextStep = max(0.f, s.nextStep - ms * .001f);
            double sum = 0, l = 0, r = 0;
            float peak = 0;
            for (int i = 0; i < frames * 2; ++i) {
                float v = out[current + i];
                assert(std::isfinite(v));
                sum += v * v;
                peak = max(peak, abs(v));
                if (i % 2 == 0)
                    l += v * v;
                else
                    r += v * v;
            }
            double rms = std::sqrt(sum / (frames * 2));
            if (sum)
                printf("%.3f s  %3d ms rms %.4f  peak %.4f  L/R %.3f\n", current / (rate * 2.), ms, rms, peak,
                       l / r);
            assert(peak < .95f);
            return std::pair(rms, l / r);
        };
        auto &mv = m.movement;
        auto event = [&](int bits) {
            g.flags = bits;
            s.battle(g);
            if (bits & Foot)
                s.step();
            if (bits & Catch)
                s.grab();
        };
        g.speed = 5;
        for (int i = 0; i < 4; i++) {
            event(Foot);
            assert(mv.count == 1);
            assert(render(374).first > 0);
        }
        g.floor = 1;
        g.speed = 19;
        for (int i = 0; i < 8; i++) {
            event(Foot);
            assert(mv.count >= 3);
            assert(render(168).first > 0);
        }
        render(300);
        event(Slide);
        assert(mv.skid.clip);
        g.slideTime = .45f;
        s.enemies(g);
        render(400);
        assert(mv.skid.clip);
        g.floor = -1;
        g.takeoffFX = .24f;
        event(Leap);
        s.enemies(g);
        render(23);
        assert(!mv.skid.clip);
        render(415);
        g.floor = 0;
        g.takeoffFX = 0;
        event(Foot | Touch);
        assert(!mv.count);
        s.land(.20f);
        assert(mv.count == 2);
        double soft = render(500).first;
        event(Touch | Bump);
        s.land(.95f);
        assert(mv.count == 4);
        s.land(.9f);
        assert(mv.count == 4);
        double hard = render(500).first;
        assert(hard > soft * 1.35);
        g.floor = -1;
        g.mantle = 1;
        g.fleet[1].climb = 1;
        g.hands = 1;
        event(Catch);
        assert(render(376).second > 1.3);
        g.hands = 2;
        event(Catch);
        assert(render(376).second < .7);
        g.hands = 3;
        event(Catch);
        assert(mv.count == 4);
        render(500);
        g.floor = 1;
        g.mantle = -1;
        g.slideTime = .46f;
        event(Slide);
        s.enemies(g);
        render(95);
        g.slideTime = 0;
        g.floor = -1;
        s.enemies(g);
        render(26);
        assert(!mv.skid.clip);
        render(737);
        assert(!mv.count);
        m.effectLevel = m.effectTarget = 0;
        event(Catch);
        assert(render(560).first == 0);
        event(Bump);
        s.land(.9f);
        unsigned contactStride = mv.stride;
        for (int i = 0; i < 60; ++i) {
            render(10);
            event(Bump);
            s.land(.9f);
            assert(mv.stride == contactStride);
        }
        render(90);
        event(Bump);
        s.land(.9f);
        assert(mv.stride == contactStride + 1);
        const Clip *toe = nullptr, *heel = nullptr;
        for (int i = 0; i < 100; ++i) {
            mv.count = 0;
            mv.pace = 1;
            mv.step();
            assert(toe != mv.playing[0].clip && heel != mv.playing[1].clip);
            toe = mv.playing[0].clip;
            heel = mv.playing[1].clip;
        }
        printf("hard/soft RMS %.3f; movement tests passed\n", hard / soft);
    }
};
int main() { AudioTest::run(); }
