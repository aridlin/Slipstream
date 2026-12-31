#include "sound.hpp"
#include "music.hpp"
#include "flight.hpp"

#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace {
// Recordings are decoded offline. The callback never opens files or allocates.
struct Clip {
    const std::int16_t *samples;
    int frames;
    int channels;

    float read(double pos, int side) const {
        const int i = int(pos);
        const int j = i + 1 == frames ? 0 : i + 1;
        const int ch = channels == 1 ? 0 : side;
        const float a = samples[i * channels + ch];
        const float b = samples[j * channels + ch];
        return (a + float(pos - i) * (b - a)) / 32768.f;
    }
};

#define PCM(name, channels)                                                                                  \
    asm(".pushsection .rodata\n.balign 8\n"                                                                  \
        "ss_" #name ":\n.incbin \"assets/audio/" #name ".pcm\"\n"                                            \
        ".set size_" #name ", . - ss_" #name "\n.balign 8\n"                                                 \
        "bytes_" #name ":\n.quad size_" #name "\n.popsection\n");                                            \
    extern "C" const std::int16_t ss_##name[];                                                               \
    extern "C" const std::uint64_t bytes_##name;                                                             \
    const Clip name {                                                                                        \
        ss_##name, int(bytes_##name / (2 * channels)), channels                                              \
    }
namespace recordings {
PCM(wind, 2);
}
PCM(heli, 1);
PCM(jet, 1);
PCM(foot1, 1);
PCM(foot2, 1);
PCM(foot3, 1);
PCM(foot4, 1);
PCM(touchdown, 1);
PCM(nailer, 1);
PCM(crack, 1);
PCM(boom, 1);
#undef PCM

const Clip *const steps[] = {&foot1, &foot2, &foot3, &foot4};
constexpr int rate = 48000;
constexpr double increment = 32000.0 / rate;

struct Hit {
    const Clip *clip = nullptr;
    double pos = 0, stride = 0;
    float gain = 0, pan = 0;
    int delay = 0;
};
} // namespace

struct Sound::Mixer {
    Music music;
    SDL_AudioDeviceID device = 0;
    std::array<Hit, 12> hits{};
    unsigned head = 0, foot = 0;
    double windPos = 0, rotorPos = 0, jetPos = 0;
    float turbineLevel = 0, spool = .84f, jetGoal = 0, spoolGoal = .84f;
    float rush = 0, near = 0, pitch = 1, master = 0, burst = 0, targetBurst = 0;
    float windGoal = 0, rotorGoal = 0, pitchGoal = 1;
    bool enabled = false, inGame = false;

    template <typename Fn> void edit(Fn apply) {
        SDL_LockAudioDevice(device);
        apply();
        SDL_UnlockAudioDevice(device);
    }

    void hit(const Clip &sound, float gain, float pitchScale, float pan, float delay = 0) {
        hits[head++ % hits.size()] = {&sound, 0, increment * pitchScale, gain, pan, int(delay * rate)};
    }

    double reversePosition = 0;
    float rewindMix = 0, rewindTarget = 0;
    float scoreLevel = 1, scoreTarget = 1, effectLevel = 1, effectTarget = 1;
    void blend(float &left, float &right) {
        float l = 0, r = 0;
        music.mix(l, r);
        scoreLevel += (scoreTarget - scoreLevel) * .004f;
        effectLevel += (effectTarget - effectLevel) * .004f;
        left = left * effectLevel + l * scoreLevel;
        right = right * effectLevel + r * scoreLevel;
    }
    void render(float *out, int frames) {
        const float goal = enabled && inGame ? .83f : 0.f;
        if (!goal && master < .00001f) {
            std::fill_n(out, frames * 2, 0.f);
            for (auto &h : hits)
                h.clip = nullptr;
            burst = targetBurst = 0;
            for (int i = 0; i < frames; i++)
                blend(out[2 * i], out[2 * i + 1]);
            return;
        }
        for (int i = 0; i < frames; ++i) {
            // Time constants in output samples keep changes smooth at any frame rate.
            master += (goal - master) / 400.f;
            rush += (windGoal - rush) / 2800.f;
            near += (rotorGoal - near) / 3700.f;
            pitch += (pitchGoal - pitch) / 4700.f;
            burst += (targetBurst - burst) / 430.f;
            targetBurst *= .99984f;
            turbineLevel += (jetGoal - turbineLevel) / 3150.f;
            spool += (spoolGoal - spool) / 7700.f;
            const float engine = turbineLevel * jet.read(jetPos, 0);
            const float blades = near * heli.read(rotorPos, 0);
            rewindMix += (rewindTarget - rewindMix) * .003f;
            const float air = rush + .61f * burst;
            float left = blades + engine + air * recordings::wind.read(windPos, 0);
            float right = blades + engine + air * recordings::wind.read(windPos, 1);
            // Reverse the recorded slipstream as the formation runs back.
            if (rewindMix > .0001f) {
                float gain = .73f * rewindMix;
                left = std::lerp(left, recordings::wind.read(reversePosition, 1), gain);
                right = std::lerp(right, recordings::wind.read(reversePosition, 0), gain);
                reversePosition -= increment * (.58f + 2.86f * rewindMix);
                if (reversePosition < 0)
                    reversePosition += recordings::wind.frames;
            } else
                reversePosition = windPos;
            windPos += increment * (pitch + .51f * burst);
            rotorPos += increment;
            jetPos += increment * spool;
            if (jetPos >= jet.frames)
                jetPos -= jet.frames;
            if (windPos >= recordings::wind.frames)
                windPos -= recordings::wind.frames;
            if (rotorPos >= heli.frames)
                rotorPos -= heli.frames;

            for (auto &h : hits) {
                if (!h.clip)
                    continue;
                if (h.delay) {
                    --h.delay;
                    continue;
                }
                float value = h.gain * h.clip->read(h.pos, 0);
                left += value * (1.f - h.pan);
                right += value * (1.f + h.pan);
                h.pos += h.stride;
                if (h.pos >= h.clip->frames)
                    h.clip = nullptr;
            }
            left *= master;
            right *= master;
            blend(left, right);
            *out++ = std::clamp(left, -1.f, 1.f);
            *out++ = std::clamp(right, -1.f, 1.f);
        }
    }
};

bool Sound::open() {
    if (mixer)
        return true;
    auto m = std::make_unique<Mixer>();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        return false;
    SDL_AudioSpec want{};
    want.freq = rate;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 512;
    want.userdata = m.get();
    want.callback = [](void *data, Uint8 *buf, int count) {
        static_cast<Mixer *>(data)->render(reinterpret_cast<float *>(buf), count / int(2 * sizeof(float)));
    };
    m->device = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (!m->device) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    mixer = m.release();
    mixer->enabled = !muted;
    SDL_PauseAudioDevice(mixer->device, 0);
    return true;
}

Sound::~Sound() {
    if (!mixer)
        return;
    if (SDL_WasInit(SDL_INIT_AUDIO)) {
        SDL_CloseAudioDevice(mixer->device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    delete mixer;
}

void Sound::volumes(float master, float music, float effects, float reverse) {
    if (mixer)
        mixer->edit([&] {
            mixer->scoreTarget = master * music;
            mixer->effectTarget = master * effects;
            mixer->rewindTarget = reverse;
        });
}
void Sound::mute(bool value) {
    muted = value;
    if (mixer)
        mixer->edit([&] { mixer->enabled = !value; });
}

void Sound::update(float dt, float speed, bool airborne, float heliProximity01, bool active) {
    if (!mixer)
        return;
    nextStep = active ? std::max(0.f, nextStep - dt) : 0.f;
    const float rush = std::clamp(speed / 22.f, 0.f, 1.f);
    const float near = std::clamp(heliProximity01, 0.f, 1.f);
    mixer->edit([&] {
        mixer->inGame = active;
        mixer->windGoal = .115f + .27f * rush + (airborne ? .135f : 0.f);
        mixer->pitchGoal = .87f + .24f * rush + (airborne ? .10f : 0.f);
        mixer->rotorGoal = .39f * near * std::sqrt(near);
    });
}

void Sound::turbine(float jetProximity01, float throttle01) {
    if (!mixer)
        return;
    const float distanceGain = std::clamp(jetProximity01, 0.f, 1.f);
    const float power = std::clamp(throttle01, 0.f, 1.f);
    mixer->edit([&] {
        mixer->jetGoal = distanceGain * (.125f + .185f * power);
        mixer->spoolGoal = .84f + .32f * power;
    });
}

void Sound::step() {
    if (!mixer || muted || nextStep > 0)
        return;
    nextStep = .10f;
    mixer->edit([&] {
        unsigned id = mixer->foot++ % 4;
        mixer->hit(*steps[id], .36f, 1.01f + .014f * id, id % 2 ? .14f : -.14f);
    });
}

void Sound::land(float force01) {
    if (!mixer || muted)
        return;
    nextStep = .145f;
    const float f = std::clamp(force01, 0.f, 1.f);
    mixer->edit([&] {
        mixer->hit(touchdown, .36f + .34f * f, 1.04f - .23f * f, -.04f);
        mixer->hit(foot3, .24f + .20f * f, .93f - .15f * f, .11f, .024f);
    });
}

void Sound::dash() {
    if (mixer && !muted)
        mixer->edit([&] { mixer->targetBurst = 1.f; });
}

void Sound::grab() {
    if (!mixer || muted)
        return;
    nextStep = .16f;
    mixer->edit([&] {
        mixer->hit(foot1, .41f, 1.27f, -.34f);
        mixer->hit(foot4, .38f, 1.16f, .34f, .053f);
    });
}

void Sound::score(float speed, int chain, float progress, int flags, int state, bool off, uint32_t seed) {
    if (mixer)
        mixer->edit([&] { mixer->music.control(speed, chain, progress, flags, state, muted || off, seed); });
}
void Sound::battle(int flags, int weapon) {
    if (!mixer || muted || !(flags & (Blast | Pulse | Fire | Spring | Impact | Board)))
        return;
    mixer->edit([&] {
        if (flags & Fire) {
            mixer->hit(nailer, .38f, weapon == 1 ? 1.16f : weapon == 2 ? .74f : .57f, .10f);
            mixer->hit(crack, weapon == 1 ? .25f : .49f, weapon == 2 ? .64f : .93f, -.06f);
            if (weapon == 3)
                mixer->hit(boom, .26f, 1.45f, 0);
        }
        if (flags & Blast) {
            mixer->hit(crack, .27f, .52f, -.08f);
            mixer->hit(boom, .59f, 1.12f, .07f);
        }
        if (flags & Impact)
            mixer->hit(touchdown, .56f, .62f, .2f);
        if (flags & (Pulse | Spring | Board))
            mixer->targetBurst = 1;
        if (flags & Pulse)
            mixer->hit(boom, .5f, 1.67f, 0);
    });
}
