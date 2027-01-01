#include "packed.hpp"
#include "sound.hpp"
#include "replay.hpp"
#include "dialogue_mix.hpp"
#include "music.hpp"
#include "flight.hpp"
#include "airbattle.hpp"

#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <new>

const char *slipstreamAudioCredits() { return packed::recordingCredits; }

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
PCM(nailer, 1);
PCM(crack, 1);
PCM(boom, 1);
PCM(breech, 1);
PCM(fpv, 1);
PCM(kite, 1);
PCM(missile, 1);
PCM(a_blade, 1);
PCM(a_turbine, 1);
PCM(a_plume, 1);
PCM(a_buffet, 1);
PCM(a_fabric, 1);
PCM(a_wash, 1);
#undef PCM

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

#include "air_audio.inc"

struct ThreatVoice {
    Engine main, layer;
    Flypast approach, interceptor;
    void track(const Game &g, int index) {
        const auto &e = g.foes[index];
        main.target = layer.target = 0;
        if (e.flyTime > 0) {
            float distance = glm::distance(e.fighter, g.p);
            float reach = sat(1 - distance / 137.f);
            float shift = interceptor.follow(g.time, distance, e.encounter);
            layer.play(a_plume, .61f * reach, bearing(g, e.fighter), 1.29f * shift, index);
        } else
            interceptor = {};
        if (e.hp <= 0 || e.mounted()) {
            approach = {};
            return;
        }
        float range = glm::distance(e.pos, g.p);
        float near = sat(1 - range / (e.kind == Dart ? 88.f : e.kind == Gunship ? 96.f : 68.f));
        float gain = near * (e.stagger > 0 ? .31f : 1.f);
        float pan = bearing(g, e.pos);
        float spool = e.stagger > 0 ? .71f : (e.locked ? 1.10f : 1.f);
        switch (e.kind) {
        case Hornet:
            // Keep the outside motor behind the door gun in the cockpit.
            // The open rail still hears the full approach and dive.
            if (e.pattern == Enemy::Pursuer && g.flyingLift())
                gain *= .58f;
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
            main.play(a_blade, .46f * gain, pan, spool * (.79f + .08f * near), index);
            layer.play(a_turbine, (e.boarded ? .08f : .19f) * gain, pan,
                       spool * (.72f + .13f * near), index + 2);
            break;
        }
        const float shift = approach.follow(g.time, range, e.encounter);
        main.speed *= shift;
        if (layer.target && !e.flyTime)
            layer.speed *= shift;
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

#include "steps_audio.inc"

#include "weapon_audio.inc"
#include "stress_audio.inc"
#include "airbattle_audio.inc"
#include "blackout_audio.inc"
#include "incoming_audio.inc"
#include "echo_audio.inc"

// A mechanical punch in the Flight School logbook. One, two or three
// strikes, then a short ratchet and the closing clasp for a new record.
// Existing CC0 contacts from MOVEMENT.txt and WEAPONS.txt. Keep these
// independent of gameplay hits, which fade when the result panel pauses.
struct SchoolPress {
    std::array<Hit, 11> layers{}; // feed, three pairs of contacts, four record layers
    int count = 0, wait = 0, arm = 0;
    float level = 1;

    void start(int medal, bool best) {
        if (count || medal < 0 || medal > 3) return;
        auto add = [&](const Clip &clip, int ms, float gain, float ratio, float pan) {
            layers[count++] = {&clip, 0, increment * ratio, gain, pan, ms * (rate / 1000)};
        };
        wait = rate / 4;
        arm = rate / 100;
        level = 1;
        if (!medal) {
            // Slide the card back. No alarm or heavy failure sting.
            add(deck_foley::slide[1], 12, .43f, 1.63f, .12f);
            add(deck_foley::leather[1], 38, .20f, 1.04f, .02f);
            add(deck_foley::suit, 219, .38f, .88f, -.13f);
            return;
        }
        // Leave the first tenth of a second for the landing itself.
        add(w_load, 16, .23f, 1.29f, -.14f);
        const int stamp = 138 + 109 * (medal - 1);
        for (int i = 0; i < medal; ++i) {
            const bool last = i == medal - 1;
            const int at = 138 + 109 * i;
            const float side = .13f * (i - .5f * (medal - 1));
            add(w_impact, at, last ? .44f : .28f, .73f + .13f * i, side);
            add(last ? w_metal : deck_foley::rails[i % 2], at + 7, last ? .40f : .31f,
                .79f + .17f * i, side);
        }
        if (best) {
            add(w_ratchet, stamp + 113, .24f, 1.41f, .19f);
            add(deck_foley::palm, stamp + 299, .38f, 1.10f, -.04f);
            add(w_case, stamp + 302, .35f, 1.33f, -.04f);
            add(w_metal, stamp + 309, .23f, 1.48f, -.11f);
        }
    }

    void mix(float &l, float &r, float priority) {
        // Wait briefly for an existing damage/lock cue, then yield to any
        // new warning without delaying it or stealing a gameplay voice.
        if (wait && priority > .08f) {
            --wait;
            return;
        }
        // A damage envelope starts at zero. Watch its first 10 ms.
        if (arm && --arm == 0) wait = 0;
        level += ((1.f - .97f * sat(priority * 4)) - level) * .006f;
        float a = 0, b = 0;
        for (int i = 0; i < count;) {
            layers[i].mix(a, b);
            if (!layers[i].clip) layers[i] = layers[--count];
            else ++i;
        }
        l += a * level;
        r += b * level;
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
            length = rate * 21 / 100;
            layers = {take(w_impact, .0, .66f, 1.6f, side), take(w_latch, .0, .58f, 1.83f, side * .6f, .016f),
                      take(w_case, .0, .43f, 1.92f, -side * .6f - .29f, .062f),
                      take(b_scatter, .0, .28f, 1.51f, .41f, .112f)};
        } else {
            // A close crack in the direction of the strike, a centred
            // chest thump and the slower recoil. A heavy hit lands twice.
            const bool heavy = cue.lost > 1;
            length = rate * 48 / 100;
            layers = {take(crack, .018, .65f, .91f, side),
                      take(w_impact, .0, .75f, heavy ? .49f : .64f, side * .72f, .009f),
                      take(boom, .168, .56f, 1.38f, side * .28f, .043f),
                      heavy ? take(boom, .169, .71f, 1.05f, side * .16f, .176f)
                            : take(deck_foley::suit, .0, .43f, .75f, -side * .25f, .131f)};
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

// One producer on the game thread, one consumer in the SDL callback. Only
// the game thread touches the tape, advances physics, or builds a mixer.
struct ReplayAudio {
    static constexpr int capacity = 8192, ahead = rate / 10;
    static constexpr int maxBlock = (8 * rate + ReplayTape::hz - 1) / ReplayTape::hz;
    static_assert(ahead + maxBlock < capacity);
    ReplayTape::Cursor cursor;
    std::unique_ptr<Sound> source;
    int next = 0, made = 0;
    MixOptions options;
    float speed = 0, gain = 0, position = 0;
    std::array<float, 2 * maxBlock> block{};
    std::array<float, 2 * capacity> ring{};

    // Both cursors are in output frames, not physics ticks. Publish a
    // completed span under the device lock. Never wait here for a render.
    int read = 0, end = 0;
    float last[2]{}, tail[2]{};
    static constexpr int ramp = rate / 400;
    int fade = 0;
    void flush(int at) {
        read = end = at;
        fade = ramp;
        tail[0] = last[0];
        tail[1] = last[1];
    }
    void output(float *out, int frames) {
        for (int i = 0; i < frames; ++i) {
            const bool available = read < end;
            const float edge = float(fade) / ramp;
            for (int c = 0; c < 2; ++c) {
                const float v = available ? ring[2 * (read % capacity) + c] : 0.f;
                *out++ = last[c] = v + edge * (tail[c] - v);
            }
            if (fade) --fade;
            if (available && ++read == end)
                flush(end); // Short release on underrun or end of tape.
        }
    }
};

struct Sound::Mixer {
    std::unique_ptr<ReplayAudio> preview;
    Movement movement;
    Music music;
    ScoreFlight scoreFlight;
    dialogue::Reader reader;
    dialogue::Voice voice;
    MixOptions options;
    float airLevel=1, radioLevel=1, focusLevel=1, mixMaster=1, nightAmount=0;
    SDL_AudioDeviceID device = 0;
    bool bouncing = false;
    float bounceTime = -1, bounceGain = 1;
    uint32_t bounceSeed = 0;
    std::array<aircraft_audio::Hit, 32> hits{};
    DamageCue damage;
    SchoolPress school;
    std::array<WeaponAction, 2> actions{};
    Ordnance ordnance{};
    HullAudio hull{};
    BattleAudio battleSky{};
    Incoming incoming;
    EchoAudio echo;
    StormAudio storm;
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
            if (game.flags & Burst) {
                // Tube kick stays at the shoulder. The moving rocket and
                // its impact belong to the world, even during a jump.
                hit(w_launch, .56f, .92f, -.18f);
                hit(w_report, .31f, .79f, -.11f, .004f);
                duck = max(duck, .58f);
            } else {
                hit(w_round1, .41f, .96f, -.17f);
                hit(w_latch, .23f, 1.17f, -.27f, .042f);
            }
        }
    }

    void volley(const Game &g) {
        const Clip &round = *rounds[ordnance.volley++ % std::size(rounds)];
        if (g.shellLeft == 1.48f) {
            const float pan = bearing(g, g.battery);
            hit(w_round2, .22f, .78f, pan);
            hit(w_blast, .18f, .84f, pan, .037f);
        } else if (g.inCabin()) {
            hit(round, .5f, 1.24f, .09f);
            hit(w_impact, .24f, .89f, .12f, .012f);
        } else if (g.spinning && g.shotFX == .071f) {
            // One distinct attack per physics volley. This also covers
            // taps shorter than a frame and preserves partial belts.
            hit(round, .31f, 1.15f, -.21f);
            if (g.rotaryClock % 3 == 1)
                hit(w_latch, .14f, 1.24f, -.37f, .025f);
        } else {
            float pan = 0, muzzle = 0;
            for (const auto &e : g.foes)
                if (e.hp && e.muzzle > muzzle) {
                    muzzle = e.muzzle;
                    pan = bearing(g, e.pos);
                }
            hit(round, .26f, .84f, pan);
            hit(crack, .14f, .91f, pan, .028f);
        }
    }

    AirAudio airflow;
    std::array<ThreatVoice, std::tuple_size_v<decltype(Game::foes)>> threats{};
    float duck = 0;
    void track(const Game &g) {
        incoming.clock(g);
        if (!bouncing) {
            // Use the same imminent locks as the warning mixer, not every
            // enemy in the sky. The style meter can stay hidden.
            const bool lock = !incoming.restoring && (incoming.artillery ||
                std::any_of(incoming.slots.begin(), incoming.slots.end(),
                            [](const auto &s) { return s.active; }));
            scoreFlight = {g.style.score(), g.floor < 0 && g.mantle < 0 && g.ride < 0,
                           !g.rules.peaceful && (lock || g.inCabin() || g.spinning ||
                               (g.rocket.active && g.rocket.target >= 0))};
        }
        echo.clock(g);
        ordnance.track(g);
        hull.track(g);
        battleSky.track(g);
        airflow.track(g);
        for (size_t j = 0; j < threats.size(); ++j)
            threats[j].track(g, int(j));
    }
    unsigned head = 0;
    double windPos = 0, rotorPos = 0, jetPos = 0;
    float turbineLevel = 0, spool = .84f, jetGoal = 0, spoolGoal = .84f;
    float rush = 0, near = 0, pitch = 1, master = 0, burst = 0, targetBurst = 0;
    float windGoal = 0, rotorGoal = 0, pitchGoal = 1;
    bool enabled = false, inGame = false;

    template <typename Fn> void edit(Fn apply) {
        if (!device) {
            apply();  // Offline capture has no competing callback thread.
            return;
        }
        SDL_LockAudioDevice(device);
        apply();
        SDL_UnlockAudioDevice(device);
    }

    void hit(const Clip &sound, float gain, float pitchScale, float pan, float delay = 0) {
        hits[head++ % hits.size()] = {&sound, 0, increment * pitchScale, gain, pan, int(delay * rate)};
    }

    void pulse() {
        // Separate the contact, the expanding ring and its outer arcs.
        hit(w_coil, .34f, 1.12f, -.12f);
        hit(w_roll, .31f, 1.52f, 0, .018f);
        hit(w_emp, .41f, .94f, .25f, .036f);
        hit(w_coil, .18f, .73f, -.49f, .139f);
        duck = max(duck, .61f);
    }

    void detonate(float pan = 0, float distance = 0) {
        const float reach = 1.f / (1.f + distance * .029f);
        const float delay = min(.105f, distance / 343.f);
        duck = max(duck, .35f + .65f * reach);
        hit(w_blast, .48f * reach, .79f + .23f * reach, pan, delay);
        hit(w_roll, .32f * reach, .96f, pan * .61f, delay + .019f);
        hit(w_impact, .23f * reach, .82f, pan * .75f, delay + .067f);
    }

    void detonate(const Game &g) {
        // A single rocket can tear through several aircraft in one tick.
        // Match the nearest fresh heavy explosion without replaying debris.
        float distance = -1, pan = 0;
        for (const auto &s : g.sparks) {
            if (s.age != 0 || s.scale < 1.6f)
                continue;
            const float d = glm::distance(g.p, s.p);
            if (distance < 0 || d < distance) {
                distance = d;
                pan = bearing(g, s.p);
            }
        }
        detonate(pan, max(0.f, distance));
    }

    double reversePosition = 0;
    float rewindMix = 0, rewindTarget = 0;
    bool levelsSet = false;
    float scoreLevel = 1, scoreTarget = 1, effectLevel = 1, effectTarget = 1;
    void blend(float &left, float &right, float reduction = 0) {
        float l = 0, r = 0;
        music.mix(l, r);
        if (school.count) school.mix(left, right, reduction);
        scoreLevel += (scoreTarget - scoreLevel) * .004f;
        effectLevel += (effectTarget - effectLevel) * .004f;
        // Suppress hit-driven music ducking when the player mutes effects.
        const float musicGain = scoreLevel * (1.f - max(.39f * duck, reduction * sat(effectLevel * 4)));
        left = left * effectLevel + l * musicGain;
        right = right * effectLevel + r * musicGain;
    }
    float outputGain = 1.f;
    void finishOutput(float *out, int frames) {
        // Duck the bed before adding the radio. A slower release spans
        // short gaps between syllables and keeps the background steady.
        bool talking = voice.pos < voice.sound.length || voice.request.load(std::memory_order_relaxed)>0;
        float bed = options.focus && talking && radioLevel>0 && enabled ? .43f : 1.f;
        if (bed!=1 || focusLevel!=1) {
            for(int i=0;i<frames;++i) {
                focusLevel += (bed-focusLevel) * (bed<focusLevel ? .0035f : .00017f);
                if (abs(focusLevel-bed)<.00025f) focusLevel=bed;
                out[i*2] *= focusLevel;
                out[i*2+1] *= focusLevel;
            }
        }
        voice.mix(out, frames, rate, enabled ? radioLevel : 0.f);
        // Keep panning intact when a loud hit lands on top of the score or radio.
        // Leave quiet passages untouched. No lookahead delay on weapon transients.
        // Scale the quiet ceiling with the master so the control remains
        // useful at low listening volumes. Never use automatic make-up gain.
        const float nightKnee=.115f*mixMaster;
        const float nightRange=max(.0001f,.19f*mixMaster);
        constexpr float release = 1.f / (.04f * rate);
        for (int i = 0; i < frames; ++i, out += 2) {
            const float peak = std::max(std::abs(out[0]), std::abs(out[1]));
            if (outputGain < 1.f) {
                outputGain += (1.f - outputGain) * release;
                if (outputGain > .99994f)
                    outputGain = 1.f;
            }
            nightAmount += ((options.night ? 1.f : 0.f) - nightAmount)*.0015f;
            if (nightAmount<.00005f) nightAmount=0;
            if (nightAmount>.99995f) nightAmount=1;
            const float knee = std::lerp(.63f,nightKnee,nightAmount);
            const float range = std::lerp(.8f-.63f,nightRange,nightAmount);
            if (peak > knee) {
                const float x = (peak - knee) / range;
                const float limit = knee + range * x / std::sqrt(1.f + x * x);
                outputGain = std::min(outputGain, limit / peak);
            }
            out[0] *= outputGain;
            out[1] *= outputGain;
        }
    }
    void render(float *out, int frames) {
        if (preview) {
            if (enabled)
                preview->output(out, frames);
            else
                std::fill_n(out, size_t(frames) * 2, 0.f);
            return;
        }
        auto *start = out;
        const float goal = enabled && inGame ? .83f : 0.f;
        // A drill pauses on the exact landing tick. Preserve the heel
        // and toe contacts while the deck falls away before the stamps.
        const float masterRamp = enabled && !inGame && school.count ? rate * .035f : 400.f;
        if (!goal && master < .00001f) {
            std::fill_n(out, frames * 2, 0.f);
            for (auto &h : hits)
                h.clip = nullptr;
            movement = {};
            actions = {};
            ordnance = {};
            hull = {};
            battleSky = {};
            storm = {};
            incoming = {};
            echo = {};
            damage = {};
            burst = targetBurst = duck = 0;
            for (auto &t : threats)
                t.main.gain = t.layer.gain = 0;
            for (int i = 0; i < frames; i++)
                blend(out[2 * i], out[2 * i + 1]);
            // A story can sit over a resumed shop. Keep the two voices
            // independent of engine ambience, and drain requests on mute.
            finishOutput(start, frames);
            return;
        }
        const bool radio = radioLevel>0 && (voice.pos < voice.sound.length || voice.request.load(std::memory_order_relaxed) > 0);
        for (int i = 0; i < frames; ++i) {
            // Time constants in output samples keep changes smooth at any frame rate.
            master += (goal - master) / masterRamp;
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
            float left = 0, right = 0;
            airflow.mix(left, right, blades, engine, air * recordings::wind.read(windPos, 0),
                        air * recordings::wind.read(windPos, 1));
            // Separate sustained flight noise from salvos, warnings and
            // the brief movement cues that help a pilot judge a landing.
            airLevel += (options.air*(options.night?.56f:1.f)-airLevel)*.002f;
            left*=airLevel;
            right*=airLevel;
            for (auto &t : threats) {
                t.main.mix(left, right);
                t.layer.mix(left, right);
            }
            storm.mix(left, right, radio);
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
            rotorPos += increment * airflow.rotorRate;
            jetPos += increment * spool * airflow.jetRate;
            if (jetPos >= jet.frames)
                jetPos -= jet.frames;
            if (windPos >= recordings::wind.frames)
                windPos -= recordings::wind.frames;
            if (rotorPos >= heli.frames)
                rotorPos -= heli.frames;

            hull.mix(left, right);
            battleSky.mix(left, right);
            const float reprise = echo.mix(left, right, incoming.cover, radio);
            incoming.shelter(left, right);
            for (auto &h : hits)
                h.mix(left, right);
            movement.mix(left, right);
            ordnance.mix(left, right);
            for (auto &action : actions)
                action.mix(left, right);
            const float warning = incoming.mix(left, right);
            const float reduction = max(warning, damage.mix(left, right));
            left *= master;
            right *= master;
            blend(left, right, max(reduction, reprise * effectLevel));
            *out++ = left;
            *out++ = right;
        }
        finishOutput(start, frames);
    }
    // Only the live callback uses this guard. Offline exports are clocked by
    // the simulation. A stopped picture should not sustain a lock or rotor
    // indefinitely. Let short hitches pass, keep tails and the score moving and
    // start a new endpoint at silence until the live mix has been published.
    static constexpr int hold = rate / 2;
    int fresh = 0;
    float audible = 0;
    void play(float *out, int frames) {
        if (!levelsSet && !preview) {
            std::fill_n(out, size_t(frames) * 2, 0.f);
            return;
        }
        render(out, frames);
        if (enabled && audible == 1 && fresh >= frames) {
            fresh -= frames;
            return;
        }
        for (int i = 0; i < frames; ++i, out += 2) {
            if (enabled && fresh)
                audible = std::min(1.f, audible + 1.f / (rate * .008f));
            else
                audible = std::max(0.f, audible - 1.f / (rate * (enabled ? .040f : .004f)));
            if (fresh) --fresh;
            out[0] *= audible;
            out[1] *= audible;
        }
    }
};

// A live Sound owns one reference to SDL audio. Rookfall can hold its own.
// The main thread detaches the old mixer before starting a replacement.
// The worker waits for the last callback in close(). It never touches the
// playing game or renderer and publishes the new device while paused.
struct Sound::Output {
    bool initialized = false, removed = false, added = false;
    Uint32 nextCheck = 0, backoff = 250;
    SDL_Thread *worker = nullptr;
    std::atomic<bool> ready{false};
    std::unique_ptr<Mixer> pending;

    static int SDLCALL replace(void *raw) {
        auto &self = *static_cast<Output *>(raw);
        auto &pending = self.pending;
        if (pending && pending->device) {
            SDL_CloseAudioDevice(pending->device);
            // Preserve the musical phrase, but never replay old impacts,
            // queued dialogue or buffered preview sound on the new device.
            auto previous = std::move(pending);
            pending.reset(new (std::nothrow) Mixer{});
            if (pending)
                pending->music = std::move(previous->music);
        } else if (!pending) {
            pending.reset(new (std::nothrow) Mixer{});
        }
        if (pending) {
            SDL_AudioSpec want{};
            want.freq = rate;
            want.format = AUDIO_F32SYS;
            want.channels = 2;
            want.samples = 512;
            want.userdata = pending.get();
            want.callback = [](void *data, Uint8 *buf, int count) {
                static_cast<Mixer *>(data)->play(reinterpret_cast<float *>(buf), count / int(2 * sizeof(float)));
            };
            pending->device = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
        }
        self.ready.store(true, std::memory_order_release);
        return 0;
    }
    void adopt(Sound &sound) {
        if (pending && pending->device) {
            sound.mixer = pending.release();
            sound.mixer->enabled = !sound.muted;
            SDL_PauseAudioDevice(sound.mixer->device, 0);
            backoff = 250;
            nextCheck = SDL_GetTicks() + 500;
        } else {
            nextCheck = SDL_GetTicks() + backoff;
            backoff = std::min<Uint32>(4000, backoff * 2);
        }
    }
    void connect(Sound &sound, bool startup) {
        removed = added = false;
        if (!initialized) {
            initialized = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
            if (!initialized) {
                adopt(sound);
                return;
            }
        }
        if (sound.mixer) {
            pending.reset(sound.mixer);
            sound.mixer = nullptr;
            sound.nextStep = 0;
        }
        ready.store(false, std::memory_order_relaxed);
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
        // Some desktop drivers wait for a buffer drain or server timeout.
        // Leave the flight loop running and take the result on a later frame.
        if (!startup) {
            worker = SDL_CreateThread(replace, "SlipstreamAudio", this);
            if (worker) return;
        }
#else
        (void)startup;
#endif
        replace(this);
        adopt(sound);
    }
    ~Output() {
        if (worker)
            SDL_WaitThread(worker, nullptr);
        if (initialized && SDL_WasInit(SDL_INIT_AUDIO)) {
            if (pending && pending->device)
                SDL_CloseAudioDevice(pending->device);
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
    }
};

bool Sound::open() {
    if (mixer || output)
        return mixer && !mixer->bouncing;
    output = new Output;
    output->connect(*this, true);
    return mixer != nullptr;
}

void Sound::deviceEvent(const SDL_AudioDeviceEvent &e) {
    if (!output || e.iscapture) return;
    // ADDED carries a device index. REMOVED carries an open device ID.
    // Never reset a working output when SDL enumerates speakers or mics.
    if (e.type == SDL_AUDIODEVICEREMOVED && mixer && e.which == mixer->device)
        output->removed = true;
    if (e.type == SDL_AUDIODEVICEADDED && !mixer)
        output->added = true;
}

void Sound::serviceDevice() {
    if (!output) return;
    auto &d = *output;
    if (d.worker) {
        if (!d.ready.load(std::memory_order_acquire)) return;
        SDL_WaitThread(d.worker, nullptr);
        d.worker = nullptr;
        d.adopt(*this);
        return;
    }
    const Uint32 now = SDL_GetTicks();
    if (mixer && !d.removed) {
        if (!SDL_TICKS_PASSED(now, d.nextCheck)) return;
        d.nextCheck = now + 500;
        // Mobile suspension and deliberate pauses are not a disconnect.
        if (SDL_GetAudioDeviceStatus(mixer->device) != SDL_AUDIO_STOPPED) return;
    } else if (!mixer && !d.added && !SDL_TICKS_PASSED(now, d.nextCheck)) {
        return;
    }
    d.connect(*this, false);
}

bool Sound::openBounce() {
    if (output)
        return false;
    if (mixer)
        return mixer->bouncing;
    mixer = new (std::nothrow) Mixer{};
    if (!mixer)
        return false;
    mixer->bouncing = true;
    mixer->enabled = !muted;
    mixer->scoreLevel = mixer->scoreTarget = 0;
    return true;
}

void Sound::bounce(const Game &g, float *stereo, int frames) {
    if (!stereo || frames <= 0)
        return;
    if (!mixer || !mixer->bouncing) {
        std::fill_n(stereo, size_t(frames) * 2, 0.f);
        return;
    }
    // A held frame can drain a tail, but must never trigger the event again.
    // Time can jump backwards when Endless rebases its world.
    const bool fresh = mixer->bounceTime != g.time || mixer->bounceSeed != g.seed;
    if (fresh) {
        mixer->bounceTime = g.time;
        mixer->bounceSeed = g.seed;
        battle(g);
        if (g.flags & Foot) step();
        if (g.flags & Touch) land(g.slam);
        if (g.flags & Bump) land(.9f);
        if (g.flags & Burst) dash();
        if (g.flags & Catch) grab();
        enemies(g);
    }

    float rotor = 0, jet = 0, power = 0;
    for (const auto &d : g.fleet) {
        float near = sat(1.f - glm::length(g.p - d.pose.p) / 45);
        if (d.heli())
            rotor = max(near, rotor);
        else if (near > jet) {
            jet = near;
            power = d.pose.throttle;
        }
    }
    turbine(jet, power);
    // Keep sample pitch fixed in slow playback. Only actual in-game time
    // slip turns the recorded wind backwards, as in the live mix.
    mixer->rewindTarget = g.slowed ? .44f : 0.f;
    mixer->effectTarget = mixer->bounceGain * (1 - .22f * mixer->rewindTarget);
    update(fresh ? timestep : 0.f, g.speed, g.floor < 0, rotor, true);
    mixer->render(stereo, frames);
}

void Sound::preview(const ReplayTape &tape, float position, float speed, bool playing,
                    float master, float effects, MixOptions mix) {
    if (!mixer || mixer->bouncing)
        return;
    if (!mixer->preview) {
        auto stream = std::make_unique<ReplayAudio>();
        mixer->edit([&] {
            mixer->school = {};
            mixer->preview = std::move(stream);
        });
    }
    auto &p = *mixer->preview;
    const float gain = master * effects;
    if (!playing || muted || gain <= 0 || tape.empty()) {
        if (p.speed) {
            mixer->edit([&] { p.flush(0); });
            p.speed = 0;
        }
        return;
    }
    speed = clamp(speed, .125f, 1.f);
    position = clamp(position, 0.f, float(tape.size() - 1));
    const auto sample = [speed](double tick) {
        return int(std::lround(tick * rate / (ReplayTape::hz * speed)));
    };
    const int at = sample(position);
    int read = 0;
    bool reset = speed != p.speed || gain != p.gain || p.options!=mix || position < p.position;
    mixer->edit([&] {
        // Follow the picture after a dropped frame, without chasing the
        // small clock differences between video frames and SDL callbacks.
        mixer->fresh = Mixer::hold;
        reset |= std::abs(at - p.read) > rate / 30;
        if (reset) p.flush(at);
        read = p.read;
    });
    if (reset) {
        // Prime moving engines and short tails without playing the skipped
        // events. A fresh mixer also drops the old shot on a seek or rewind.
        p.next = max(0, int(position) - int(.25f * speed * ReplayTape::hz));
        p.made = sample(p.next);
        p.source.reset();
        p.speed = speed;
        p.gain = gain;
        p.options = mix;
    }
    p.position = position;
    if (p.made >= read + ReplayAudio::ahead || p.next >= int(tape.size()))
        return;
    // The unpublished span never wraps onto the part being read. Even a
    // slow tick fits between the target lead and the end of the ring.
    while (p.made < read + ReplayAudio::ahead && p.next < int(tape.size())) {
        if (!p.source || tape.cutBefore(p.next)) {
            p.source = std::make_unique<Sound>();
            if (!p.source->openBounce()) { p.speed = 0; return; }
            p.source->volumes(master, 0, effects, 0, mix);
        }
        if (!tape.seek(p.next, p.cursor)) break;
        const int to = sample(++p.next);
        p.source->bounce(p.cursor.game(), p.block.data(), to - p.made);
        for (int i = max(read, p.made); i < to; ++i)
            std::copy_n(&p.block[2 * (i - p.made)], 2, &p.ring[2 * (i % ReplayAudio::capacity)]);
        p.made = to;
    }
    mixer->edit([&] { p.end = p.made; });
}

void Sound::endPreview() {
    if (!mixer || !mixer->preview)
        return;
    std::unique_ptr<ReplayAudio> finished;
    mixer->edit([&] { finished = std::move(mixer->preview); });
}

Sound::~Sound() {
    if (output) {
        if (mixer) output->pending.reset(mixer);
        delete output;
    } else {
        delete mixer; // Offline bounce or standalone mixer test.
    }
}

void Sound::volumes(float master, float music, float effects, float reverse, MixOptions mix) {
    if (mixer)
        mixer->edit([&] {
            mixer->options = mix;
            mixer->mixMaster = master;
            mixer->radioLevel = master*mix.radio;
            if (mixer->bouncing) {
                if (mixer->bounceTime<0) {
                    mixer->airLevel=mix.air*(mix.night?.56f:1.f);
                    mixer->nightAmount=mix.night?1.f:0.f;
                }
                mixer->bounceGain = master * effects;
                // Start at the requested gain, with no full-volume transient.
                if (mixer->bounceTime < 0)
                    mixer->effectLevel = mixer->bounceGain;
                return;
            }
            mixer->fresh = Mixer::hold;
            mixer->scoreTarget = master * music;
            mixer->effectTarget = master * effects;
            mixer->rewindTarget = reverse;
            // Apply the saved levels before the first note. Later slider
            // changes still ramp smoothly in blend().
            if (!mixer->levelsSet) {
                mixer->levelsSet = true;
                mixer->airLevel = mix.air * (mix.night ? .56f : 1.f);
                mixer->nightAmount = mix.night ? 1.f : 0.f;
                mixer->scoreLevel = mixer->scoreTarget;
                mixer->effectLevel = mixer->effectTarget;
            }
        });
}
void Sound::mute(bool value) {
    muted = value;
    if (mixer)
        mixer->edit([&] {
            mixer->enabled = !value;
            if (value) mixer->school = {};
        });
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
        mixer->edit([&] {
            mixer->track(game);
            if (!game.sliding())
                mixer->movement.release = true;
        });
}

void Sound::floorCreak() {
    if (mixer && !muted)
        mixer->edit([&] { mixer->hit(floorboard, 1.8f, 1.f, .61f); });
}
void Sound::speak(const dialogue::Caption &caption) {
    if (mixer && !mixer->bouncing)
        mixer->voice.send(mixer->reader.read(muted ? dialogue::Caption{} : caption));
}
void Sound::quietRoom() {
    if (!mixer)
        return;
    mixer->edit([&] {
        mixer->ordnance = {};
        mixer->hull = {};
        mixer->battleSky = {};
        mixer->storm = {};
        mixer->incoming = {};
        mixer->echo = {};
        mixer->inGame = true;
        mixer->windGoal = mixer->rotorGoal = mixer->jetGoal = 0;
        mixer->airflow = {};
        for (auto &voice : mixer->threats)
            voice.main.target = voice.layer.target = 0;
    });
}
void Sound::schoolResult(int medal, bool best) {
    if (!mixer || muted || mixer->bouncing)
        return;
    mixer->edit([&] {
        if (!mixer->preview && mixer->effectTarget > 0)
            mixer->school.start(medal, best);
    });
}

void Sound::step() {
    if (!mixer || muted || nextStep > 0)
        return;
    nextStep = .10f;
    mixer->edit([&] { mixer->movement.step(); });
}

void Sound::land(float force01) {
    if (!mixer || muted)
        return;
    nextStep = .145f;
    const float f = std::clamp(force01, 0.f, 1.f);
    mixer->edit([&] { mixer->movement.land(f); });
}

void Sound::dash() {
    if (mixer && !muted)
        mixer->edit([&] { mixer->targetBurst = 1.f; });
}

void Sound::grab() {
    if (!mixer || muted)
        return;
    nextStep = .16f;
    mixer->edit([&] { mixer->movement.grab(); });
}

void Sound::score(float speed, int chain, float progress, int flags, int state, bool off, uint32_t seed) {
    if (mixer && !mixer->bouncing)
        mixer->edit([&] {
            auto flight = mixer->scoreFlight;
            flight.danger |= (flags & (NearMiss | Impact | Kill | Katana)) != 0;
            mixer->music.control(speed, chain, progress, flags, state, muted || off, seed, flight);
        });
}
void Sound::battle(const Game &game) {
    const int flags = game.flags;
    if (mixer && !muted)
        mixer->edit([&] {
            mixer->incoming.step(game);
            mixer->echo.step(game);
            mixer->storm.step(game);
        });
    if (mixer && !muted && game.weather == Weather::Blackout && !game.dead && !game.won &&
        (game.relayStrike() || (flags & Boost)))
        mixer->edit([&] { relaySounds(*mixer, game); });
    if (mixer && !muted && (flags & (Foot | Touch | Bump | Catch | Slide | Leap))) {
        // The game calls step before land when both happen in one tick.
        if (flags & (Touch | Bump))
            nextStep = .10f;
        mixer->edit([&] { mixer->movement.contact(game); });
    }
    if (!mixer || muted ||
        !(flags & (Blast | Pulse | Fire | Spring | Impact | Board | Volley | Contact | Snap | Stress | Detonation | Slide | Flyby | Katana | Couple | Uncouple)))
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
        if (flags & Slide)
            mixer->targetBurst = .24f;
        if (game.onCore() && game.breach.armed && (flags & Stress)) {
            mixer->hit(b_crack, .37f, .85f, -.19f);
            mixer->hit(b_shear, .36f, 1.11f, .18f, .094f);
            mixer->hit(b_strain, .24f, 1.15f, .04f, .136f);
        }
        if (flags & Couple) {
            mixer->hit(w_latch, .28f, .81f, -.11f);
            mixer->hit(w_ratchet, .31f, 1.28f, .24f, .039f);
        }
        if (flags & Uncouple)
            mixer->hit(w_haul, .25f, 1.47f, .17f);
        if (flags & Volley)
            mixer->volley(game);
        const bool fracture = (flags & (Stress | Snap | Detonation)) && mixer->hull.event(game, mixer->duck);
        if ((flags & Snap) && (!fracture || (game.summon > 0 && game.summon <= .18f)))
            mixer->hit(w_latch, .39f, .98f, -.41f);
        if (flags & Contact)
            mixer->hit(w_metal, .29f, 1.18f, .06f, .030f);
        if (flags & Fire)
            mixer->fire(game);
        if (flags & Detonation)
            mixer->detonate(game);
        else if (flags & Katana) {
            // The recorded wind swells on takeoff. Follow the draw from
            // left to right with a metal catch and the chassis splitting.
            mixer->hit(w_metal, .24f, 1.76f, -.44f, Game::katanaTime * .055f);
            mixer->hit(w_impact, .29f, 1.43f, -.09f, Game::katanaTime * .277f);
            mixer->hit(crack, .34f, 1.82f, .31f, Game::katanaTime * .315f);
            mixer->hit(b_scatter, .19f, 1.41f, .48f, Game::katanaTime * .50f);
        } else if (flags & Blast) {
            mixer->hit(crack, .27f, .52f, -.08f);
            mixer->hit(boom, .59f, 1.12f, .07f);
        }
        mixer->damage.start(game);
        if (flags & (Pulse | Spring | Board | Katana))
            mixer->targetBurst = 1;
        if (flags & Pulse)
            mixer->pulse();
    });
}
