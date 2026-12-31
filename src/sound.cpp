#include "packed.hpp"
#include "sound.hpp"
#include "dialogue_mix.hpp"
#include "music.hpp"
#include "flight.hpp"

#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace aircraft_audio {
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
    const Clip name {                                                                                        \
        packed::audio_##name.samples(), packed::audio_##name.frames, channels                                \
    }
namespace recordings {
PCM(wind, 2);
}
PCM(heli, 1);
PCM(jet, 1);
PCM(floorboard, 1);
PCM(foot1, 1);
PCM(foot2, 1);
PCM(foot3, 1);
PCM(foot4, 1);
PCM(touchdown, 1);
PCM(nailer, 1);
PCM(crack, 1);
PCM(boom, 1);
PCM(moss, 1);
PCM(breech, 1);
PCM(fpv, 1);
PCM(kite, 1);
PCM(missile, 1);
#undef PCM

const Clip *const steps[] = {&foot1, &foot2, &foot3, &foot4};
constexpr int rate = 48000;
constexpr double increment = 32000.0 / rate;

float bearing(const Game &g, vec3 point) {
    vec3 delta = point - g.p - vec3(0, g.eyeHeight(), 0);
    return .72f * glm::dot(delta, vec3(cosf(g.yaw), 0, -sinf(g.yaw))) / max(1.7f, glm::length(delta));
}

// The voices follow the same slots as the simulation. Keep two independent
// recordings per slot so a launch can overlap the departing aircraft.
struct Engine {
    const Clip *clip = nullptr;
    double pos = 0;
    float gain = 0, target = 0, pan = 0, side = 0, pitch = 1, speed = 1;
    void play(const Clip &sample, float volume, float balance, float ratio, int slot) {
        if (clip != &sample || (gain < .00001f && !target)) {
            clip = &sample;
            pos = (&sample == &missile ? 0 : (slot * 17837) % clip->frames);
            gain = 0;
            pitch = ratio;
            pan = balance;
        }
        target = volume;
        side = balance;
        speed = ratio;
    }
    void mix(float &l, float &r) {
        if (!clip || (!target && gain < .00001f))
            return;
        gain += (target - gain) * .0012f;
        pan += (side - pan) * .002f;
        pitch += (speed - pitch) * .001f;
        float value = clip->read(pos, 0) * gain;
        l += value * (1.f - pan);
        r += value * (1.f + pan);
        pos += increment * pitch;
        if (pos >= clip->frames)
            pos -= clip->frames;
    }
};

struct ThreatVoice {
    Engine main, layer;
    void track(const Game &g, int index) {
        const auto &e = g.foes[index];
        main.target = layer.target = 0;
        if (e.flyTime > 0) {
            float reach = sat(1 - glm::distance(e.fighter, g.p) / 122.f);
            layer.play(jet, .43f * reach, bearing(g, e.fighter), 1.01f + .43f * reach, index);
        }
        if (e.hp <= 0 || e.mounted())
            return;
        float range = glm::distance(e.pos, g.p);
        float near = sat(1 - range / (e.kind == Dart ? 88.f : e.kind == Gunship ? 96.f : 68.f));
        float gain = near * (e.stagger > 0 ? .31f : 1.f);
        float pan = bearing(g, e.pos);
        float spool = e.stagger > 0 ? .71f : (e.locked ? 1.10f : 1.f);
        switch (e.kind) {
        case Hornet:
            main.play(fpv, .55f * gain, pan, spool * (.88f + .22f * near + .05f * e.bank), index);
            break;
        case Kite:
            main.play(kite, .59f * gain, pan, spool * (.8f + .17f * near), index);
            break;
        case Dart:
            main.play(missile, .64f * gain, pan, spool * (.93f + .23f * near), index);
            break;
        case Splitter: {
            float turn = ease((2.55f - e.remaining()) / .7f);
            main.play(fpv, .39f * gain, pan - .13f, .53f + .2f * turn, index);
            layer.play(fpv, .34f * gain, pan + .13f, .61f + .3f * turn, index + 5);
            break;
        }
        case Relay:
            main.play(fpv,.46f*gain,pan,1.25f+.14f*sinf(13*e.age),index);
            layer.play(kite,.19f*gain,pan,1.51f,index+2);
            break;
        case Mortar:
            main.play(heli,.36f*gain,pan,.83f,index);
            layer.play(jet,.36f*gain,pan,e.locked?1.12f:.64f,index+1);
            break;
        case Cathedral:
            main.play(jet,.76f*gain,pan,.53f+.05f*sinf(e.age*2),index);
            layer.play(heli,.45f*gain,pan,.67f,index+1);
            break;
        case Winch:
            main.play(heli,.41f*gain,pan,e.locked?1.8f:1.28f,index);
            layer.play(fpv,.24f*gain,pan,.51f,index+3);
            break;
        case Scythe:
            main.play(jet,.55f*gain,pan,.95f+near*.66f,index);
            break;
        case Harrier:
            main.play(kite,.4f*gain,pan,.58f,index);
            layer.play(missile,(e.locked?.3f:.08f)*gain,pan,1.42f,index+1);
            break;
        case Gunship:
            main.play(heli, .52f * gain, pan, spool * (.72f + .08f * near), index);
            layer.play(jet, .22f * gain, pan, spool * (.67f + .14f * near), index + 2);
            break;
        }
    }
};

struct Hit {
    const Clip *clip = nullptr;
    double pos = 0, stride = 0;
    float gain = 0, pan = 0;
    int delay = 0;
    void mix(float &left, float &right) {
        if (!clip)
            return;
        if (delay) {
            --delay;
            return;
        }
        float value = gain * clip->read(pos, 0);
        left += value * (1.f - pan);
        right += value * (1.f + pan);
        pos += stride;
        if (pos >= clip->frames)
            clip = nullptr;
    }
};

// Each hand owns one bounded action. A new shot replaces its own old tail
// without stealing the other hand's latch or a voice from the impact pool.
struct WeaponAction {
    struct Cut {
        Hit sample;
        int age, length;
    };
    std::array<Cut, 8> cuts{};
    int count = 0;
    void start(int kind, float duration, float side, float level) {
        count = 0;
        // The animation runs in fractions of the cooldown. Scale contact
        // times with it, leaving the pitch of each recorded material intact.
        // Source offsets and output lengths below are in milliseconds.
        auto cue = [&](float phase, const Clip &clip, int offset, int ms, float pitch, float gain,
                       float pan = .27f) {
            int delay = int(phase * duration * rate + .5f);
            int length = min(ms * rate / 1000, int(duration * rate) - delay);
            cuts[count++] = {{&clip, offset * 32., increment * pitch, gain * level, side * pan, delay},
                             0, length};
        };
        switch (kind) {
        case Riveter:
            // Pneumatic ram, collator return and the next rivet indexing.
            cue(0, nailer, 43, 52, .94f, .49f);
            cue(0, crack, 18, 68, .84f, .29f, .14f);
            cue(.73f, foot2, 14, 23, 1.77f, .24f);
            break;
        case Shotgun:
            // The two barrel reports land a few milliseconds apart. Keep
            // their woodland decay under the returning breech and latch.
            cue(0, moss, 4, 465, .94f, .69f, .15f);
            cue(0, moss, 0, 390, .75f, .38f, .06f);
            cue(.09f, breech, 13, 61, .90f, .44f);
            cue(.191f, breech, 1634, 41, 1.65f, .32f, .15f);
            cue(.206f, breech, 1637, 42, 1.39f, .27f, .39f);
            cue(.493f, breech, 2902, 67, 1.12f, .40f, .16f);
            cue(.608f, breech, 9, 52, 1.29f, .30f);
            cue(.688f, breech, 1939, 173, .91f, .60f);
            break;
        case RailLance:
            cue(0, crack, 19, 174, .96f, .49f, .12f);
            cue(0, boom, 168, 193, 1.32f, .30f, .09f);
            cue(.27f, foot1, 14, 45, 1.56f, .24f);
            cue(.72f, nailer, 42, 42, .83f, .32f);
            cue(.788f, foot3, 17, 40, 1.48f, .26f);
            break;
        case ArcCaster:
            // Brushes tick against the collector and the prongs fold in.
            cue(0, crack, 18, 95, 1.47f, .43f);
            cue(.21f, foot2, 14, 34, 1.95f, .23f);
            cue(.34f, nailer, 3, 54, 1.17f, .19f);
            cue(.675f, nailer, 6, 32, 1.82f, .23f);
            cue(.755f, foot1, 14, 40, 2.07f, .28f);
            break;
        case Harpoon:
            // Catch the pawl, haul the drum, then latch the shaft.
            cue(0, nailer, 42, 113, .69f, .53f);
            cue(0, crack, 18, 125, .75f, .31f, .14f);
            cue(.30f, foot4, 39, 48, .85f, .26f);
            cue(.58f, nailer, 0, 68, .91f, .24f);
            cue(.80f, foot2, 14, 39, 1.48f, .26f);
            cue(.878f, nailer, 44, 55, 1.21f, .34f);
            break;
        case Flak:
            cue(0, crack, 18, 115, .83f, .43f);
            cue(0, boom, 167, 127, 1.62f, .27f, .13f);
            cue(.265f, nailer, 44, 29, 1.51f, .27f);
            cue(.365f, foot2, 14, 31, 1.39f, .19f);
            cue(.684f, foot4, 40, 37, 1.27f, .27f);
            cue(.805f, foot1, 14, 45, 1.18f, .31f);
            break;
        }
    }
    void mix(float &l, float &r) {
        for (int i = 0; i < count;) {
            auto &cut = cuts[i];
            auto &sample = cut.sample;
            if (sample.delay > 0) {
                --sample.delay;
                ++i;
                continue;
            }
            float a = 0, b = 0;
            sample.mix(a, b);
            float gain = ease(cut.age / 32.f) * ease((cut.length - cut.age) / 416.f);
            l += a * gain;
            r += b * gain;
            if (++cut.age >= cut.length || !sample.clip)
                cut = cuts[--count];
            else
                ++i;
        }
    }
};

// The hit on the player needs to survive simultaneous detonations and
// gunfire. Reserve these four voices instead of competing for effect slots.
struct DamageCue {
    std::array<Hit, 4> layers{};
    int age = 0, length = 0;
    void start(const Game &game) {
        const auto &cue = game.hitCue;
        if (!(game.flags & Impact) || (!cue.armor && cue.lost <= 0))
            return;
        const vec3 right(cosf(game.yaw), 0, -sinf(game.yaw));
        const float side = .47f * clamp(glm::dot(cue.direction, right), -1.f, 1.f);
        // Cue points are seconds into the original 32 kHz recordings,
        // just before contact. In particular boom has 173 ms of pre-roll.
        auto take = [](const Clip &clip, double offset, float gain, float pitch, float pan,
                       float delay = 0.f) {
            return Hit{&clip, offset * 32000, increment * pitch, gain, pan, int(delay * rate)};
        };
        age = 0;
        if (cue.armor) {
            // Hard latch opening followed by three lighter fragments
            // scattering across the ears. No low body blow on a block.
            length = rate * 32 / 100;
            layers = {take(nailer, .041, .65f, 1.72f, side), take(foot1, .014, .72f, 2.1f, side * .6f, .016f),
                      take(nailer, .043, .4f, 2.25f, -side * .6f - .29f, .062f),
                      take(foot3, .016, .54f, 1.61f, .41f, .112f)};
        } else {
            // A close crack in the direction of the strike, a centred
            // chest thump and the slower recoil. A heavy hit lands twice.
            const bool heavy = cue.lost > 1;
            length = rate * 48 / 100;
            layers = {take(crack, .018, .65f, .91f, side),
                      take(foot4, .016, .85f, heavy ? .49f : .64f, side * .72f, .009f),
                      take(boom, .168, .56f, 1.38f, side * .28f, .043f),
                      heavy ? take(boom, .169, .71f, 1.05f, side * .16f, .176f)
                            : take(foot2, .012, .51f, .69f, -side * .25f, .131f)};
        }
    }
    // Return the brief reduction in score level. The world recovers
    // smoothly while the recorded tail decays, even at low frame rates.
    float mix(float &left, float &right) {
        if (age >= length)
            return 0;
        const float attack = sat(float(age) / (rate * .002f));
        const float duck = attack * ease(float(length - age) / (length * .78f));
        const float gain = attack * ease(float(length - age) / (rate * .08f));
        float l = 0, r = 0;
        for (auto &layer : layers)
            layer.mix(l, r);
        left = left * (1 - .76f * duck) + l * gain;
        right = right * (1 - .76f * duck) + r * gain;
        ++age;
        return duck * .59f;
    }
};
} // namespace aircraft_audio
using namespace aircraft_audio;

struct Sound::Mixer {
    Music music;
    dialogue::Reader reader;
    dialogue::Voice voice;
    SDL_AudioDeviceID device = 0;
    std::array<Hit, 32> hits{};
    DamageCue damage;
    std::array<WeaponAction, 2> actions{};
    void fire(const Game &game) {
        // Called once per physics tick with Fire set. A fresh shot starts
        // at .16 exactly. Older flashes are already decaying by this point.
        const int right = game.run.rightGun();
        const bool rightOnly = right && !game.run.leftGun();
        const bool main = game.shotFX == .16f && game.weapon;
        const bool alt = game.altShotFX == .16f && right && !rightOnly;
        const float level = main && alt ? .72f : 1.f;
        if ((main && game.weapon == Shotgun) || (alt && right == Shotgun))
            duck = max(duck, .72f);
        if (main)
            actions[rightOnly].start(game.weapon, game.primaryDuration(game.weapon),
                                     rightOnly ? 1.f : -1.f, level);
        if (alt)
            actions[1].start(right, game.primaryDuration(right), 1.f, level);
        if (!main && !alt) {
            // Launcher and unarmed boarding use Fire without a primary.
            hit(nailer, .38f, .57f, -.16f);
            hit(crack, .49f, .93f, -.09f);
            if (game.flags & Burst)
                hit(boom, .34f, 1.32f, -.16f);
        }
    }

    std::array<ThreatVoice, std::tuple_size_v<decltype(Game::foes)>> threats{};
    float duck = 0;
    void track(const Game &g) {
        for (size_t j = 0; j < threats.size(); ++j)
            threats[j].track(g, int(j));
    }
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

    void detonate() {
        duck = 1;
        hit(crack, .45f, .69f, -.12f);
        hit(boom, .59f, .9f, .06f, .012f);
        hit(boom, .38f, .54f, -.05f, .051f);
        hit(nailer, .19f, .62f, .62f, .109f);
        hit(crack, .13f, .47f, -.51f, .217f);
    }

    double reversePosition = 0;
    float rewindMix = 0, rewindTarget = 0;
    float scoreLevel = 1, scoreTarget = 1, effectLevel = 1, effectTarget = 1;
    void blend(float &left, float &right, float reduction = 0) {
        float l = 0, r = 0;
        music.mix(l, r);
        scoreLevel += (scoreTarget - scoreLevel) * .004f;
        effectLevel += (effectTarget - effectLevel) * .004f;
        // Suppress hit-driven music ducking when the player mutes effects.
        const float musicGain = scoreLevel * (1.f - max(.39f * duck, reduction * sat(effectLevel * 4)));
        left = left * effectLevel + l * musicGain;
        right = right * effectLevel + r * musicGain;
    }
    void render(float *out, int frames) {
        auto *start = out;
        const float goal = enabled && inGame ? .83f : 0.f;
        if (!goal && master < .00001f) {
            std::fill_n(out, frames * 2, 0.f);
            for (auto &h : hits)
                h.clip = nullptr;
            actions = {};
            damage = {};
            burst = targetBurst = duck = 0;
            for (auto &t : threats)
                t.main.gain = t.layer.gain = 0;
            for (int i = 0; i < frames; i++)
                blend(out[2 * i], out[2 * i + 1]);
            // A story can sit over a resumed shop. Keep the two voices
            // independent of engine ambience, and drain requests on mute.
            voice.mix(start, frames, rate, enabled ? effectTarget : 0.f);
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
            for (auto &t : threats) {
                t.main.mix(left, right);
                t.layer.mix(left, right);
            }
            duck *= .99991f;
            left *= 1.f - .57f * duck;
            right *= 1.f - .57f * duck;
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

            for (auto &h : hits)
                h.mix(left, right);
            for (auto &action : actions)
                action.mix(left, right);
            const float reduction = damage.mix(left, right);
            left *= master;
            right *= master;
            blend(left, right, reduction);
            *out++ = std::clamp(left, -1.f, 1.f);
            *out++ = std::clamp(right, -1.f, 1.f);
        }
        voice.mix(start, frames, rate, enabled ? effectTarget : 0.f);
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

void Sound::enemies(const Game &game) {
    if (mixer)
        mixer->edit([&] { mixer->track(game); });
}

void Sound::floorCreak() {
    if (mixer && !muted)
        mixer->edit([&] { mixer->hit(floorboard, 1.8f, 1.f, .61f); });
}
void Sound::speak(const dialogue::Caption &caption) {
    if (mixer)
        mixer->voice.send(mixer->reader.read(muted ? dialogue::Caption{} : caption));
}
void Sound::quietRoom() {
    if (!mixer)
        return;
    mixer->edit([&] {
        mixer->inGame = true;
        mixer->windGoal = mixer->rotorGoal = mixer->jetGoal = 0;
        for (auto &voice : mixer->threats)
            voice.main.target = voice.layer.target = 0;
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
void Sound::battle(const Game &game) {
    const int flags = game.flags;
    if (!mixer || muted ||
        !(flags & (Blast | Pulse | Fire | Spring | Impact | Board | Volley | Contact | Snap | Slide | Flyby | Katana)))
        return;
    mixer->edit([&] {
        if (flags & Flyby) {
            float pan = 0;
            for (const auto &e : game.foes)
                if (e.flyTime > 0)
                    pan = bearing(game, e.fighter);
            mixer->hit(crack, .17f, .77f, pan);
            mixer->hit(boom, .22f, 1.29f, pan * .47f, .048f);
        }
        if (flags & Slide) {
            mixer->hit(touchdown, .29f, .62f, .34f);
            mixer->hit(foot2, .17f, .49f, -.21f, .048f);
            mixer->targetBurst = .69f;
        }
        if (flags & Volley) {
            float pan = 0;
            for (const auto &e : game.foes)
                if (e.hp && e.kind == Gunship && e.volley)
                    pan = bearing(game, e.pos);
            if(game.inCabin()){
                mixer->hit(crack,.55f,1.18f,.09f);
                mixer->hit(boom,.28f,1.83f,.08f,.013f);
            } else if(game.spinning) {
                mixer->hit(nailer,.24f,1.55f,-.28f);
                if(game.rotaryClock%3==1)mixer->hit(boom,.145f,1.89f,-.28f);
            } else mixer->hit(nailer, .22f, 1.31f, pan);
            mixer->hit(crack, .16f, .88f, pan, .041f);
        }
        if (flags & Snap)
            mixer->hit(nailer, .38f, 1.42f, -.41f);
        if (flags & Contact)
            mixer->hit(crack, .27f, 1.65f, .06f, .034f);
        if (flags & Fire)
            mixer->fire(game);
        if (flags & Detonation)
            mixer->detonate();
        else if (flags & Katana) {
            // The recorded wind swells on takeoff. Follow the draw from
            // left to right with a metal catch and the chassis splitting.
            mixer->hit(foot1, .24f, 2.34f, -.44f, Game::katanaTime * .055f);
            mixer->hit(nailer, .29f, 1.94f, -.09f, Game::katanaTime * .277f);
            mixer->hit(crack, .34f, 1.82f, .31f, Game::katanaTime * .315f);
            mixer->hit(foot3, .19f, 1.83f, .48f, Game::katanaTime * .50f);
        } else if (flags & Blast) {
            mixer->hit(crack, .27f, .52f, -.08f);
            mixer->hit(boom, .59f, 1.12f, .07f);
        }
        mixer->damage.start(game);
        if (flags & (Pulse | Spring | Board | Katana))
            mixer->targetBurst = 1;
        if (flags & Pulse)
            mixer->hit(boom, .5f, 1.67f, 0);
    });
}
