// Real SDL callbacks, with controlled endpoint errors and a slow replacement.
// Optional output is stereo 48 kHz f32, repeated before/after a stalled picture.
#include <SDL.h>
#include <atomic>
#include <cassert>
#include <cstdio>

namespace backend {
std::atomic<int> attempts{0};
std::atomic<bool> hold{false}, reject{false};
bool stopped = false;
static SDL_AudioDeviceID open(const char *name, int capture, const SDL_AudioSpec *want,
                              SDL_AudioSpec *got, int flags) {
    ++attempts;
    assert(!capture && !name && want->freq == 48000 && want->channels == 2);
    assert(want->format == AUDIO_F32SYS && !flags);
    Uint32 until = SDL_GetTicks() + 2000;
    while (hold && !SDL_TICKS_PASSED(SDL_GetTicks(), until)) SDL_Delay(1);
    if (reject) {
        SDL_SetError("Output unavailable");
        return 0;
    }
    return SDL_OpenAudioDevice(name, capture, want, got, flags);
}
static SDL_AudioStatus status(SDL_AudioDeviceID id) {
    return stopped ? SDL_AUDIO_STOPPED : SDL_GetAudioDeviceStatus(id);
}
}
#define SDL_OpenAudioDevice backend::open
#define SDL_GetAudioDeviceStatus backend::status
#include "../src/sound.cpp"
#undef SDL_GetAudioDeviceStatus
#undef SDL_OpenAudioDevice

struct AudioTest {
    static void event(Sound &s, Uint32 type, Uint32 which, bool capture = false) {
        SDL_AudioDeviceEvent e{};
        e.type = type;
        e.which = which;
        e.iscapture = capture;
        s.deviceEvent(e);
    }
    static void settle(Sound &s) {
        Uint32 until = SDL_GetTicks() + 3000;
        while (s.output->worker && !SDL_TICKS_PASSED(SDL_GetTicks(), until)) {
            s.serviceDevice();
            SDL_Delay(1);
        }
        assert(!s.output->worker);
    }
    static void checkLive(Sound &s, int replayPosition = -1) {
        assert(s.mixer && SDL_GetAudioDeviceStatus(s.mixer->device) == SDL_AUDIO_PLAYING);
        bool read = false;
        for (int i = 0; i < 400 && !read; ++i) {
            SDL_Delay(2);
            // The callback can run while a newly sought replay is still
            // being prepared. Wait for the first actual published samples.
            s.mixer->edit([&] {
                read = replayPosition >= 0 ? s.mixer->preview->read > replayPosition
                                          : s.mixer->fresh < Sound::Mixer::hold;
            });
        }
        assert(read);
    }
    static void devices() {
        using namespace backend;
        Sound s;
        reject = true;
        assert(!s.open() && !s.openBounce() && !s.muted);
        for (int i = 0; i < 20; ++i) s.serviceDevice();
        assert(attempts == 1);
        // Missing output notices must not permanently strand a session.
        s.output->nextCheck = SDL_GetTicks();
        s.serviceDevice();
        settle(s);
        assert(!s.mixer && attempts == 2 && s.output->backoff == 1000);
        reject = false;
        event(s, SDL_AUDIODEVICEADDED, 0, true);
        s.serviceDevice();
        assert(!s.output->worker && !s.mixer);
        event(s, SDL_AUDIODEVICEADDED, 0);
        s.serviceDevice();
        settle(s);
        assert(s.open() && attempts == 3 && !s.muted);
        s.volumes(1, .6f, .8f);
        s.update(.016f, 18, true, .8f, true);
        checkLive(s);
        auto id = s.mixer->device;
        SDL_PauseAudioDevice(id, 1);
        event(s, SDL_AUDIODEVICEADDED, id);
        event(s, SDL_AUDIODEVICEREMOVED, id, true);
        event(s, SDL_AUDIODEVICEREMOVED, id + 1);
        s.output->nextCheck = SDL_GetTicks();
        s.serviceDevice();
        assert(s.mixer && s.mixer->device == id && attempts == 3);
        assert(SDL_GetAudioDeviceStatus(id) == SDL_AUDIO_PAUSED);
        s.step();
        s.floorCreak();
        assert(s.mixer->head && s.nextStep > 0);
        // A slow driver cannot block the desktop game thread. Drain a whole
        // batch of duplicate notifications before SDL can recycle the ID.
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
        hold = true;
#endif
        event(s, SDL_AUDIODEVICEREMOVED, id);
        event(s, SDL_AUDIODEVICEREMOVED, id);
        event(s, SDL_AUDIODEVICEADDED, 0);
        s.serviceDevice();
        if (hold) {
            assert(s.output->worker && !s.mixer);
            for (int i = 0; i < 100; ++i) {
                s.land(.9f);
                s.dash();
                s.serviceDevice();
            }
            assert(s.output->worker && !s.mixer);
            hold = false;
        }
        s.mute(true);
        settle(s);
        assert(s.mixer && !s.mixer->enabled && !s.nextStep && !s.mixer->head && attempts == 4);
        s.volumes(.5f, .6f, .8f, 0, {1, .60f, true, true});
        checkLive(s);
        s.mixer->edit([&] {
            assert(s.mixer->audible == 0 && s.mixer->options.night && s.mixer->mixMaster == .5f);
        });
        s.mute(false);
        // Lose the endpoint inside a replay. Refill from the new playback
        // position instead of emitting the buffer that was queued before.
        ReplayTape tape;
        Run run;
        run.begin(1, {});
        Game g;
        g.stage(run, 0);
        for (int i = 0; i < 90; ++i) tape.step(g, {});
        s.preview(tape, 0, 1, true, 1, 1);
        assert(s.mixer->preview);
        stopped = true;
        s.output->nextCheck = SDL_GetTicks();
        s.serviceDevice();
        stopped = false;
        settle(s);
        assert(s.mixer && !s.mixer->preview && attempts == 5);
        s.preview(tape, 48, 1, true, 1, 1);
        checkLive(s, 48 * rate / 144);
        s.endPreview();
        // Keep failing and recovering. Closing a Sound with a pending worker
        // must also retire the newly opened device and release our SDL ref.
        for (int i = 0; i < 8; ++i) {
            reject = true;
            event(s, SDL_AUDIODEVICEREMOVED, s.mixer->device);
            s.serviceDevice();
            settle(s);
            assert(!s.mixer);
            reject = false;
            event(s, SDL_AUDIODEVICEADDED, i);
            s.serviceDevice();
            settle(s);
            assert(s.mixer);
            s.volumes(1, .5f, .8f);
            checkLive(s);
        }
        event(s, SDL_AUDIODEVICEREMOVED, s.mixer->device);
        s.serviceDevice();
    }
    static void stall(bool guard, FILE *out) {
        Sound s;
        s.mixer = new Sound::Mixer;
        auto &m = *s.mixer;
        m.enabled = true;
        Run run;
        run.begin(1, {});
        run.stage = 15;
        Game g;
        g.stage(run, 0);
        float peak = 0, held = 0, silent = 0, resume = 0;
        auto audio = [&](int frames) {
            float lr[1024]{};
            assert(frames <= 512);
            if (guard) m.play(lr, frames);
            else m.render(lr, frames);
            float level = 0;
            for (int i = 0; i < frames * 2; ++i) {
                assert(std::isfinite(lr[i]));
                level = std::max(level, std::abs(lr[i]));
            }
            if (out) assert(fwrite(lr, sizeof(float), 2 * frames, out) == size_t(2 * frames));
            peak = std::max(peak, level);
            return level;
        };
        for (int tick = 0; tick < 432; ++tick) {
            g.step({});
            s.volumes(1, .6f, .85f, 0, {1, .65f, true, true});
            s.enemies(g);
            s.battle(g);
            s.turbine(.8f, .9f);
            s.update(timestep, g.speed, g.floor < 0, .52f, true);
            s.score(g.speed, g.chain, .5f, g.flags, 1, false, g.seed);
            auto level = audio((tick + 1) * rate / 144 - tick * rate / 144);
            if (tick >= 150) resume = std::max(resume, level);
            if (tick == 143) {
                for (int i = 0; i < 100; ++i) {
                    auto block = audio(480);
                    if (i < 40) held = std::max(held, block);
                    if (i >= 56) silent = std::max(silent, block);
                }
            }
        }
        printf("%s peak %.4f, brief hitch %.4f, long stall %.4f, resumed %.4f\n",
               guard ? "Live" : "Reference", peak, held, silent, resume);
        assert(peak < .306f && held > .005f && resume > .005f);
        assert(guard ? silent == 0 : silent > .005f);
    }
};
int main(int argc, char **argv) {
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIO_DRIVER", "dummy", 1);
    assert(SDL_Init(SDL_INIT_AUDIO | SDL_INIT_EVENTS) == 0);
    AudioTest::devices();
    assert(SDL_WasInit(SDL_INIT_AUDIO)); // host's device subsystem
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    assert(!SDL_WasInit(SDL_INIT_AUDIO));
    printf("SDL dummy device lifecycle passed after %d open attempts\n", backend::attempts.load());
    SDL_Quit();
    FILE *p = argc > 1 ? fopen(argv[1], "wb") : nullptr;
    assert(argc == 1 || p);
    AudioTest::stall(false, p);
    AudioTest::stall(true, p);
    if (p) assert(!fclose(p));
}
