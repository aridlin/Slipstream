// Deterministic viewer/device clock. Optional argument saves the transport
// exercise as 48 kHz interleaved stereo f32. No live speaker or display.
#include "../src/sound.cpp"
#include "render.hpp"
#include "reel.hpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    ReplaySession session;
    ReelPanel v;
    Sound live;
    std::vector<float> capture;
    int launch = -1, blast = -1;

    void init() {
        live.mixer = new Sound::Mixer;
        live.mixer->enabled = true;
    }
    void record(bool cut) {
        session.clear(v);
        Run run;
        run.begin(1, {});
        run.stage = 15;
        Game g;
        g.stage(run, 0);
        // Follow the gunship, fire one RPG and keep its impact in the tape.
        for (int tick = 0; tick < 576; ++tick) {
            Input input{};
            input.f = tick < 12;
            const auto &e = g.foes[0];
            if (e.hp) {
                vec3 d = e.pos - g.p - vec3(0, g.eyeHeight(), 0);
                g.yaw += clamp(std::remainder(atan2f(-d.x, -d.z) - g.yaw, 6.283185f), -.045f, .045f);
                g.pitch += clamp(atan2f(d.y, glm::length(vec2(d.x, d.z))) - g.pitch, -.045f, .045f);
            }
            input.rocket = tick == 238;
            if (cut && tick == 340) session.tape.cut();
            session.record(g, input, v);
            if (launch < 0 && g.rocket.active) launch = tick;
            if (blast < 0 && launch >= 0 && !g.rocket.active) blast = tick;
            assert(!g.dead && !g.won);
        }
        session.open(v, false, 70);
        assert(launch == 298 && blast == 333 && v.last == 575);
        assert(session.tape.cutBefore(340) == cut);
    }

    void sync() {
        live.preview(session.tape, session.position, v.speeds[v.rate],
                     v.playing && !v.exporting, 1, 1);
    }
    void render(int frames) {
        size_t at = capture.size();
        capture.resize(at + 2 * frames);
        while (frames) {
            const int n = min(512, frames);
            live.mixer->render(capture.data() + at, n);
            at += n * 2;
            frames -= n;
        }
    }
    void play(int speed, int frames) {
        v.rate = speed;
        v.playing = true;
        while (frames) {
            int n = min(800, frames);
            if (v.playing) sync(); // Drain the final queued tick at natural end.
            assert(live.mixer->preview->end - live.mixer->preview->read >= n);
            render(n);
            session.play(v, n / float(rate));
            frames -= n;
        }
    }
    void parity(int speed) {
        live.endPreview();
        capture.clear();
        play(speed, (4 * rate) << speed);
        // The entire stream, including every ring wrap, must match a
        // standalone bounce except for the initial de-click ramp.
        std::unique_ptr<Sound> reference;
        ReplayTape::Cursor cursor;
        int made = 0;
        for (int tick = 0; tick <= v.last; ++tick) {
            if (!tick || session.tape.cutBefore(tick)) {
                reference = std::make_unique<Sound>();
                assert(reference->openBounce());
            }
            assert(session.tape.seek(tick, cursor));
            const int end = int(std::lround((tick + 1) * 48000. / (144 * v.speeds[speed])));
            float block[2 * ReplayAudio::maxBlock]{};
            reference->bounce(cursor.game(), block, end - made);
            for (int i = max(made, ReplayAudio::ramp); i < end; ++i)
                for (int c = 0; c < 2; ++c)
                    assert(capture[2 * i + c] == block[2 * (i - made) + c]);
            made = end;
        }
        assert(made == ((4 * rate) << speed));
        printf("Matched %d stereo frames after entry ramp, cut %d\n",
               made - ReplayAudio::ramp, session.tape.cutBefore(340));
    }
    void exercise(const char *file) {
        live.endPreview();
        capture.clear();
        session.seek(v, 0);
        play(0, 84000); // 0..1.750 s, ticks 0..252
        play(1, 72000); // 1.750..3.250 s, launch 2.389, impact 2.875
        v.playing = false;
        for (int tick : {31, 538, 290}) {
            session.seek(v, tick);
            sync();
            render(6000);
        }
        // While dragging, never emit intermediate shots.
        for (size_t i = 2 * (156000 + ReplayAudio::ramp); i < capture.size(); ++i)
            assert(capture[i] == 0);
        play(2, 72000); // 3.625..5.125 s, launch 3.847, impact 4.819
        play(3, 24000); // 5.125..5.625 s
        session.seek(v, 286);
        play(0, 48000); // 5.625..6.625 s, launch 5.708, impact 5.951
        v.exporting = true;
        sync();
        render(6000);
        v.exporting = false;
        std::vector<float> peaks(54);
        float peak = 0;
        for (size_t i = 0; i < capture.size(); ++i) {
            assert(std::isfinite(capture[i]));
            float level = std::abs(capture[i]);
            peak = max(peak, level);
            peaks[i / 12000] = max(peaks[i / 12000], level);
        }
        assert(peak < .81f && peaks[19] > .1f && peaks[30] > .1f && peaks[45] > .1f);
        printf("Transport %.3f seconds, peak %.4f, launches %.3f / %.3f / %.3f\n",
               capture.size() / 96000., peak, peaks[19], peaks[30], peaks[45]);
        if (file) {
            auto out = std::fopen(file, "wb");
            assert(out);
            assert(std::fwrite(capture.data(), sizeof(float), capture.size(), out) == capture.size());
            std::fclose(out);
        }
        capture.clear();
        render(512);
        live.mute(true);
        sync();
        render(512);
        live.mute(false);
        sync();
        live.endPreview();
        assert(!live.mixer->preview);
        render(512);
        for (float sample : capture) assert(sample == 0);
    }
    void isolation() {
        live.endPreview();
        Sound::Mixer baseline;
        baseline.enabled = true;
        for (auto *m : {&baseline, live.mixer}) {
            m->inGame = true;
            m->master = .83f;
            m->windGoal = .24f;
            m->voice.send({2, 0, .4f});
        }
        // Leave an active radio command in the live mixer while viewing.
        // On return it must behave exactly like the untouched instance.
        live.preview(session.tape, 200, 1, true, 1, 0);
        std::array<float, 4096> a{}, b{};
        live.mixer->render(a.data(), 2048);
        assert(a == b);
        live.preview(session.tape, 205, 1, true, 1, 1);
        live.mixer->render(a.data(), 2048);
        assert(a != b);
        live.endPreview();
        baseline.render(b.data(), 2048);
        live.mixer->render(a.data(), 2048);
        assert(a == b);
    }
    void device() {
        assert(SDL_setenv("SDL_AUDIODRIVER", "dummy", 1) == 0);
        Sound output;
        assert(output.open());
        output.preview(session.tape, 0, 1, true, 1, 1);
        int read = 0;
        for (int i = 0; i < 50 && !read; ++i) {
            SDL_Delay(5);
            output.mixer->edit([&] { read = output.mixer->preview->read; });
        }
        assert(read);
        output.endPreview();
        assert(SDL_GetAudioDeviceStatus(output.mixer->device) == SDL_AUDIO_PLAYING);
        printf("Dummy callback consumed %d frames. Device still running after close.\n", read);
    }
};

int main(int argc, char **argv) {
    AudioTest a;
    a.init();
    a.record(false);
    for (int i = 0; i < 4; ++i) {
        a.session.seek(a.v, 0);
        a.parity(i);
    }
    a.exercise(argc > 1 ? argv[1] : nullptr);
    a.record(true);
    a.parity(0);
    a.isolation();
    a.device();
}
