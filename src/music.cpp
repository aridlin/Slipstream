#include "music.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
// Folia ground after Arcangelo Corelli, La Follia, Op. 5 no. 12, first
// edition (Rome, Gasparo Pietra Santa, 1700), pp. 62-68. New top lines,
// movement variations, orchestration, jazz interlude and percussion.
constexpr int rate = 48000;
enum Part { Piano, Bow, Short, Bass, Horn, Trumpet, Kick, Snare, Hat, Tom, Ride, Crash };
enum Scene { Title, Run, Pause, Shop, Win, Fall };
enum Gesture {
    Touchdown = 2,
    Burst = 4,
    Catch = 8,
    Spring = 64,
    Boost = 128,
    Perfect = 256,
    Buy = 512,
    Kill = 1024
};
struct Sample {
    const std::int16_t *wave;
    int frames, root;
};
#define EMBED(name)                                                                                          \
    asm(".pushsection .rodata\n.balign 8\n"                                                                  \
        "band_" #name ":\n.incbin \"assets/band/" #name ".pcm\"\n"                                           \
        ".set len_" #name ", . - band_" #name "\n.balign 8\n"                                                \
        "bandbytes_" #name ":\n.quad len_" #name "\n.popsection\n");                                         \
    extern "C" const std::int16_t band_##name[];                                                             \
    extern "C" const std::uint64_t bandbytes_##name;
EMBED(piano36)
EMBED(piano42)
EMBED(piano48)
EMBED(piano54)
EMBED(piano60)
EMBED(piano66)
EMBED(piano72)
EMBED(piano78)
EMBED(piano84)
EMBED(piano90)
EMBED(strings36)
EMBED(strings43)
EMBED(strings47)
EMBED(strings53)
EMBED(strings57)
EMBED(strings59)
EMBED(strings62)
EMBED(strings66)
EMBED(strings69)
EMBED(strings72)
EMBED(strings76)
EMBED(strings79)
EMBED(strings83)
EMBED(spic36)
EMBED(spic43)
EMBED(spic47)
EMBED(spic53)
EMBED(spic57)
EMBED(spic59)
EMBED(spic62)
EMBED(spic66)
EMBED(spic69)
EMBED(spic72)
EMBED(spic76)
EMBED(spic79)
EMBED(spic83)
EMBED(bass28)
EMBED(bass34)
EMBED(bass38)
EMBED(bass42)
EMBED(bass45)
EMBED(bass49)
EMBED(bass56)
EMBED(horn36)
EMBED(horn43)
EMBED(horn46)
EMBED(horn50)
EMBED(horn53)
EMBED(horn57)
EMBED(horn60)
EMBED(horn74)
EMBED(horn77)
EMBED(trumpet53)
EMBED(trumpet57)
EMBED(trumpet60)
EMBED(trumpet63)
EMBED(trumpet67)
EMBED(trumpet70)
EMBED(trumpet74)
EMBED(trumpet77)
EMBED(trumpet81)
EMBED(trumpet84)
EMBED(kick)
EMBED(snare)
EMBED(hat)
EMBED(tom)
EMBED(ride)
EMBED(crash)
#undef EMBED
#define KEY(name, n) {band_##name, int(bandbytes_##name / 2), n}
const Sample piano[] = {KEY(piano36, 36), KEY(piano42, 42), KEY(piano48, 48), KEY(piano54, 54),
                        KEY(piano60, 60), KEY(piano66, 66), KEY(piano72, 72), KEY(piano78, 78),
                        KEY(piano84, 84), KEY(piano90, 90)};
const Sample strings[] = {KEY(strings36, 36), KEY(strings43, 43), KEY(strings47, 47), KEY(strings53, 53),
                          KEY(strings57, 57), KEY(strings59, 59), KEY(strings62, 62), KEY(strings66, 66),
                          KEY(strings69, 69), KEY(strings72, 72), KEY(strings76, 76), KEY(strings79, 79),
                          KEY(strings83, 83)};
const Sample spic[] = {KEY(spic36, 36), KEY(spic43, 43), KEY(spic47, 47), KEY(spic53, 53), KEY(spic57, 57),
                       KEY(spic59, 59), KEY(spic62, 62), KEY(spic66, 66), KEY(spic69, 69), KEY(spic72, 72),
                       KEY(spic76, 76), KEY(spic79, 79), KEY(spic83, 83)};
const Sample bass[] = {KEY(bass28, 28), KEY(bass34, 34), KEY(bass38, 38), KEY(bass42, 42),
                       KEY(bass45, 45), KEY(bass49, 49), KEY(bass56, 56)};
const Sample horn[] = {KEY(horn36, 36), KEY(horn43, 43), KEY(horn46, 46), KEY(horn50, 50), KEY(horn53, 53),
                       KEY(horn57, 57), KEY(horn60, 60), KEY(horn74, 74), KEY(horn77, 77)};
const Sample trumpet[] = {KEY(trumpet53, 53), KEY(trumpet57, 57), KEY(trumpet60, 60), KEY(trumpet63, 63),
                          KEY(trumpet67, 67), KEY(trumpet70, 70), KEY(trumpet74, 74), KEY(trumpet77, 77),
                          KEY(trumpet81, 81), KEY(trumpet84, 84)};
const Sample kick[] = {KEY(kick, 60)};
const Sample snare[] = {KEY(snare, 60)};
const Sample hat[] = {KEY(hat, 60)};
const Sample tom[] = {KEY(tom, 60)};
const Sample ride[] = {KEY(ride, 60)};
const Sample crash[] = {KEY(crash, 60)};
#undef KEY
struct Bank {
    const Sample *keys;
    int size;
};
const Bank banks[] = {
    {piano, int(std::size(piano))}, {strings, int(std::size(strings))}, {spic, int(std::size(spic))},
    {bass, int(std::size(bass))},   {horn, int(std::size(horn))},       {trumpet, int(std::size(trumpet))},
    {kick, int(std::size(kick))},   {snare, int(std::size(snare))},     {hat, int(std::size(hat))},
    {tom, int(std::size(tom))},     {ride, int(std::size(ride))},       {crash, int(std::size(crash))}};

constexpr int folia[] = {0, 1, 0, 2, 3, 2, 0, 1, 0, 1, 0, 2, 3, 2, 0, 0};
struct Chord {
    int bass, lower, middle, upper, top;
};
constexpr Chord harmony[] = {
    {38, 50, 57, 65, 74}, {33, 52, 57, 64, 73}, {36, 48, 55, 64, 72}, {29, 53, 57, 65, 72}};
// Four-beat piano answer phrases, spaced to leave rests for bowed replies.
// Negative entries leave a rest for an answering instrument.
constexpr int theme[16][5] = {
    {74, 81, 77, 76, 74}, {73, 76, 81, -1, 76}, {77, 76, 74, 69, 72}, {76, 74, 72, 67, 64},
    {69, 72, 77, 81, 79}, {76, 79, 84, 83, 79}, {81, 77, 74, 72, 69}, {73, 76, 81, -1, 85},
    {86, 81, 77, 74, 76}, {81, 76, 73, -1, 69}, {74, 77, 81, 84, 81}, {79, 76, 72, 74, 76},
    {77, 81, 84, -1, 81}, {79, 76, 72, 67, 72}, {77, 74, 73, 76, 81}, {74, -1, 69, 72, 73}};
float clip(float x) {
    return std::clamp(x, 0.f, 1.f);
}
float saturate(float x) {
    float a = std::abs(x);
    if (a <= .48f)
        return x;
    return std::copysign(.48f + .33f * (a - .48f) / (.33f + a - .48f), x);
}
} // namespace

float Music::random() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return float(rng >> 8) * (1.f / 16777216);
}

void Music::play(int part, int note, float gain, float seconds, float pan, float delay) {
    if (gain < .002f || note < 0)
        return;
    const auto bank = banks[part];
    const Sample *key = bank.keys;
    for (int i = 1; i < bank.size; ++i) {
        const auto *candidate = bank.keys + i;
        if (std::abs(candidate->root - note) < std::abs(key->root - note))
            key = candidate;
    }
    Voice *v = &voices.front();
    for (auto &voice : voices) {
        if (!voice.wave) {
            v = &voice;
            break;
        }
        if (voice.left < v->left)
            v = &voice;
    }
    const bool drum = part >= Kick;
    float stretch = float(note - key->root) + (random() - .5f) * (drum ? .96f : .055f);
    double step = (32000. / rate) * std::exp2(stretch / 12.);
    int duration = std::min(int(seconds * rate), int((key->frames - 1) / step));
    if (duration <= 1)
        return;
    if (part == Bass && key->root == 38)
        gain *= .68f;
    if (part == Horn && key->root >= 50)
        gain *= .78f;
    if (part == Trumpet && key->root >= 74)
        gain *= .72f;
    if (part == Bow && key->root <= 48)
        gain *= .75f;
    if (part == Piano && key->root == 42)
        gain *= .76f;
    gain *= (.92f + random() * .14f) / 32768.f;
    float shift = std::clamp(pan + (random() - .5f) * .075f, -.95f, .95f);
    float release = drum ? .035f : part == Bow ? .19f : part == Piano ? .115f : part == Bass ? .054f : .08f;
    float roomSend = part == Bass || part == Kick  ? .09f
                     : part == Bow || part == Horn ? .67f
                     : drum                        ? .24f
                                                   : .43f;
    *v = {key->wave,
          key->frames,
          int(rate * (delay + random() * (drum ? .0025f : .007f))),
          duration,
          std::min(duration / 2, int(rate * release)),
          0.,
          step,
          gain * std::sqrt(1 - shift),
          gain * std::sqrt(1 + shift),
          roomSend};
}

void Music::control(float speed, int chain, float progress, int flags, int state, bool muted,
                    std::uint32_t songSeed) {
    silent = muted;
    paused = state == Pause;
    if (paused)
        return;
    const float motion = clip((speed - 2.f) / 18.f);
    clean = std::max(0, chain);
    target = clip(.065f + .59f * motion + .061f * std::min(clean, 5) + .19f * clip(progress));
    if (section != state || (state == Run && songSeed != seed)) {
        // Retries pick up the next phrase. A new stage or shop gets its own downbeat.
        if (section == Run)
            resumeBar = (pulse / 64 + 1) * 64;
        if (seed != songSeed || state == Title)
            resumeBar = 0;
        for (auto &voice : voices)
            if (voice.wave) {
                if (voice.wait > 0)
                    voice.wave = nullptr;
                else {
                    if (voice.left > 4200) {
                        // Preserve the instantaneous amplitude if this was already a release.
                        if (voice.release > voice.left) {
                            float t = float(voice.left) / voice.release;
                            const float a = t * t * (3 - 2 * t);
                            voice.gainL *= a;
                            voice.gainR *= a;
                        }
                        voice.left = voice.release = 4200;
                    }
                }
            }
        pulse = (state == Run && section == Fall) ? resumeBar : 0;
        seed = songSeed;
        rng = (seed ^ 0x6746eb39u ^ pulse) | 1u;
        dynamics = state == Run ? target : 0;
        events = 0;
        section = state;
        untilNext = 0;
    }
    if (section == Shop && (flags & Buy)) {
        play(Piano, 76, .27f, .41f, -.4f);
        play(Piano, 81, .24f, .46f, .1f, .055f);
        play(Piano, 86, .23f, .69f, .5f, .116f);
    }
    if (section == Run)
        events |= flags;
}

void Music::action(int bar, int n, int chord) {
    const Chord &h = harmony[chord];
    const float e = dynamics;
    const int row = bar % 16;
    const int variation = (int((seed >> 7) & 3) + (bar / 16)) % 4;
    const bool fill = (row % 4 == 3 && n >= 12);
    const bool peak = e > .69f;
    const bool stopTime = (row == 7 || row == 15) && n >= 6 && n < 12;
    const bool answering = (bar / 16) % 2;
    float drive = .68f + e * .32f;
    // The bass drum and off-beats interlock across the bar line.
    static constexpr unsigned kicks[] = {0x0489, 0x4441, 0x0921, 0x0249};
    if (!stopTime && (kicks[(bar + variation) % 4] & (1u << n)))
        play(Kick, 60, .58f * drive, .48f, 0);
    if (n == 4 || n == 12) {
        play(Snare, 60, .56f * drive, .53f, .12f, .005f);
        if (peak)
            play(Hat, 59, .20f, .22f, -.28f);
    } else if ((n == 3 && row % 2 == 1) || (n == 10 && peak) || (n == 15 && !fill))
        play(Snare, 62, .14f * drive, .13f, .19f, .008f);
    if (!stopTime && !fill && (n % 2 == 0 || (peak && (n == 7 || n == 13 || n == 15))))
        play(Hat, 60, (n % 4 == 2 ? .28f : n % 2 == 0 ? .19f : .11f) * drive, .18f, -.34f);
    if ((n == 0 && row % 4 == 0) || (e > .53f && n == 8 && row % 8 == 6))
        play(Crash, 60, .21f * drive, 1.9f, .38f);
    if (!stopTime && peak && n % 4 == 2 && (bar / 2) % 2)
        play(Ride, 60, .19f, .67f, .42f);
    if (fill && n >= 13) {
        play(n == 13 ? Snare : Tom, n == 14 ? 64 : 59, n == 13 ? .34f : .28f, .33f, .2f - .24f * (n - 13));
    }
    // A re-articulated pizzicato bass; an upbeat points into the next root.
    if (!stopTime && (n == 0 || n == 8 || n == 6 || n == 11 || (n == 14 && !fill))) {
        int b = h.bass;
        if (n == 6)
            b += 7;
        if (n == 11)
            b += 12;
        if (n == 14)
            b = harmony[folia[(row + 1) % 16]].bass - 1;
        play(Bass, b, (n % 8 == 0 ? .34f : .25f) * drive, n % 8 == 0 ? .48f : .23f, -.04f);
    }
    static constexpr int accents[4][5] = {
        {0, 3, 6, 9, 14}, {0, 2, 6, 10, 13}, {0, 3, 7, 10, 14}, {0, 3, 8, 11, 14}};
    for (int i = 0; i < 5; i++) {
        if (n != accents[(row / 4 + variation) % 4][i])
            continue;
        int melody = theme[row][i];
        // The second pass swaps the two phrases over the same ground.
        if (answering && row % 8 < 6)
            melody = theme[row ^ 8][i];
        if (melody < 0)
            continue;
        float len = i == 0 ? .43f : (i == 4 ? .27f : .32f);
        const float weight = i == 0 || i == 2 ? 1.f : .77f;
        play(Piano, melody, .34f * weight, len + .15f, .23f);
        if (answering && row % 4 < 2 && i == 1)
            play(Short, melody, .17f, .26f, -.5f, .033f);
        if (i == 0 || i == 2)
            play(Piano, melody - 12, .16f * weight, len, -.18f, .008f);
        if (i == 0 && row % 2 == 0)
            play(Piano, h.middle, .11f, .41f, -.14f, .014f);
        if (peak && (row % 4 == 2 || row % 4 == 3) && (i == 0 || i == 2))
            play(Trumpet, melody > 81 ? melody - 12 : melody, .093f * weight, len + .03f, .42f);
    }
    const float shortGain = stopTime ? .066f : .16f + e * .066f;
    if (n == 0 || n == 6 || n == 8 || n == 11 || n == 14) {
        play(Short, n == 11 ? h.middle : h.lower, shortGain, .245f, -.43f);
        if (!stopTime && (n == 0 || n == 8))
            play(Short, h.upper, .14f * drive, .26f, .49f, .011f);
    } else if (!stopTime && e > .34f && (n == 2 || n == 5 || n == 10 || n == 13)) {
        play(Short, n == 5 || n == 13 ? h.middle + 12 : h.upper, .124f, .185f, -.36f, .012f);
    }
    if (n == 0) {
        play(Bow, h.upper, .126f, row == 14 ? .74f : 1.43f, -.53f);
        if (e > .23f)
            play(Bow, h.middle, .111f, 1.46f, .42f, .019f);
        if (e > .45f || row % 4 == 0)
            play(Horn, h.lower, .113f, row % 2 ? .62f : 1.04f, .16f);
    }
    if (stopTime && n == 8) {
        play(Horn, h.lower, .16f, .45f, .37f);
        play(Piano, h.top - 12, .16f, .58f, -.21f, .025f);
    }
    if (n == 8 && e > .32f)
        play(Bow, h.top, .127f, .76f, -.32f);
    if (n == 11 && e > .56f && row % 2 == 0)
        play(Horn, h.middle, .093f, .33f, .19f);

    // Musical responses wait at most one sixteenth. Numerous physics steps
    // in the same interval coalesce into one accent instead of a pile-up.
    if (events & (Perfect | Boost | Spring | Kill)) {
        play(Piano, h.top + 12, .235f, .41f, .42f);
        play(Short, h.upper + 12, .16f, .31f, -.4f, .019f);
        if (events & (Perfect | Kill))
            play(Crash, 61, .19f, .86f, .21f);
    } else if (events & Burst) {
        play(Tom, 65, .27f, .27f, -.16f);
        play(Short, h.middle + 12, .15f, .27f, .42f);
    } else if (events & Catch)
        play(Tom, 56, .19f, .29f, -.27f);
    else if ((events & Touchdown) && clean >= 2)
        play(Ride, 60, .21f, .54f, .38f);
    events = 0;
}

void Music::shop(int bar, int n) {
    // Syncopations in the right hand, closed hat behind the beat,
    // a walking upright, and space between the piano and trumpet answers.
    static constexpr int walk[8][4] = {{38, 41, 45, 46}, {43, 38, 41, 44}, {45, 40, 43, 37},
                                       {38, 41, 40, 34}, {34, 41, 45, 37}, {36, 40, 43, 44},
                                       {45, 43, 40, 37}, {38, 45, 41, 37}};
    static constexpr int voicing[8][3] = {{53, 60, 64}, {53, 58, 62}, {55, 61, 64}, {53, 57, 60},
                                          {53, 57, 62}, {52, 58, 62}, {55, 58, 61}, {53, 57, 64}};
    static constexpr int line[8][5] = {{69, 72, 76, 74, -1}, {70, 69, 67, -1, 62}, {64, 67, 70, 69, 67},
                                       {65, -1, 64, 62, -1}, {69, 74, 77, 76, 72}, {70, 67, 64, 62, -1},
                                       {61, 64, 67, 70, 73}, {74, -1, 69, 65, 64}};
    int row = bar % 8;
    if (n % 4 == 0)
        play(Bass, walk[row][n / 4], .29f, n == 12 ? .32f : .48f, -.1f);
    if (n == 0 || n == 7 || n == 10)
        play(Kick, 59, .295f, .32f, -.05f);
    if (n == 4 || n == 12)
        play(Snare, 57, .23f, .25f, .2f, .017f);
    if (n == 3 || n == 11 || n == 14)
        play(Hat, 62, .19f, .19f, -.39f, .007f);
    if (n % 4 == 0 || n == 6 || n == 14)
        play(Ride, 60, n % 4 == 0 ? .17f : .10f, .86f, .36f);
    if (n == 2 || n == 7 || n == 12) {
        for (int i = 0; i < 3; i++)
            play(Piano, voicing[row][i], n == 7 ? .126f : .096f, n == 2 ? .43f : .28f, -.31f + i * .12f,
                 .009f * i);
    }
    int which = n == 0 ? 0 : n == 3 ? 1 : n == 6 ? 2 : n == 10 ? 3 : n == 14 ? 4 : -1;
    if (which >= 0 && line[row][which] >= 0) {
        int key = line[row][which];
        if (row == 2 || row == 6)
            play(Trumpet, key, .093f, which == 0 ? .47f : .35f, .31f, .012f);
        else
            play(Piano, key + ((bar / 8) % 2 ? 12 : 0), .235f, which == 0 ? .69f : .38f, .19f, .018f);
    }
    if (n == 15 && row == 7)
        play(Snare, 62, .175f, .17f, -.19f);
}

void Music::overture(int bar, int n, int chord) {
    const Chord &h = harmony[chord];
    const int row = bar % 16;
    if (n == 0) {
        play(Piano, h.bass + 12, .234f, 1.58f, -.22f);
        play(Bow, h.upper, .099f, 1.73f, -.53f, .026f);
        play(Bow, h.middle, .086f, 1.76f, .45f, .053f);
        if (row % 4 == 0)
            play(Horn, h.lower, .083f, 1.21f, .22f);
    }
    if (n == 2 || n == 6 || n == 10)
        play(Piano, n == 2 ? h.middle : n == 6 ? h.upper : h.lower + 12, .135f, .58f, -.24f, .016f);
    if (n == 0 || n == 4 || n == 7 || n == 9) {
        int key = theme[row][n == 0 ? 0 : n == 4 ? 1 : n == 7 ? 2 : 3];
        play(Piano, key, .269f, n == 0 ? .79f : .48f, .25f);
        if (n == 0 && row % 4 >= 2)
            play(Short, key - 12, .12f, .39f, -.15f);
    }
}

void Music::perform() {
    const int steps = section == Title ? 12 : 16;
    const int n = pulse % steps, bar = pulse / steps;
    int chord = folia[bar % 16];
    if (bar % 16 == 14 && n >= steps / 2)
        chord = 1;
    const float bpm = section == Run     ? 145 + 16 * dynamics
                      : section == Shop  ? 96
                      : section == Title ? 103
                                         : 127;
    const float swing = section == Shop ? .18f : section == Run ? .045f : 0;
    untilNext += (rate * 15. / bpm) * (1 + (n % 2 ? -swing : swing));
    if (section == Run)
        action(bar, n, chord);
    if (section == Shop)
        shop(bar, n);
    if (section == Title)
        overture(bar, n, chord);
    if (section == Fall && !pulse) {
        play(Tom, 54, .36f, .51f, -.07f);
        play(Bass, 33, .21f, .38f, .15f);
        play(Short, 52, .16f, .32f, .3f);
    }
    if (section == Win) {
        if (pulse == 0 || pulse == 3 || pulse == 6 || pulse == 8) {
            int note = pulse == 0 ? 69 : pulse == 3 ? 73 : pulse == 6 ? 76 : 86;
            play(Piano, note, .32f, .89f, .2f);
            play(Trumpet, note - 12, .15f, pulse == 8 ? 1.7f : .36f, .31f);
            play(Tom, pulse == 8 ? 56 : 64, .34f, .39f, 0);
        }
        if (pulse == 8) {
            play(Bow, 74, .21f, 2.4f, -.4f);
            play(Bow, 69, .15f, 2.4f, .42f);
            play(Horn, 50, .16f, 1.79f, .13f);
            play(Bass, 38, .36f, 1.58f, 0);
            play(Crash, 60, .31f, 2.86f, -.37f);
        }
        if (pulse >= 32) {
            const int codaBar = (pulse - 32) / 12, beat = (pulse - 32) % 12;
            overture(codaBar, beat, codaBar % 16 == 14 && beat >= 6 ? 1 : folia[codaBar % 16]);
        }
    }
    ++pulse;
}

void Music::Reflection::write(float value, int length) {
    low += .35f * (value - low);
    line[index] = std::abs(low) < 1e-14f ? 0 : low;
    if (++index == length)
        index = 0;
}

void Music::mix(float &left, float &right) {
    if (section < 0)
        return;
    const float targetGain = (paused || silent) ? 0.f : 1.f;
    master += (targetGain - master) / 620.f;
    if (!targetGain && master < .00005f) {
        master = 0;
        return;
    }
    dynamics += (target - dynamics) / 12800.f;
    if (--untilNext <= 0)
        perform();
    float l = 0, r = 0, toL = 0, toR = 0;
    for (Voice &voice : voices) {
        if (!voice.wave)
            continue;
        if (voice.wait > 0) {
            --voice.wait;
            continue;
        }
        const int index = int(voice.position);
        if (index + 1 >= voice.frames) {
            voice.wave = nullptr;
            continue;
        }
        float x = voice.wave[index];
        x += float(voice.position - index) * (voice.wave[index + 1] - x);
        if (voice.left < voice.release) {
            float a = float(voice.left) / voice.release;
            x *= a * a * (3 - 2 * a);
        }
        const float u = x * voice.gainL, v = x * voice.gainR;
        l += u;
        r += v;
        toL += u * voice.send;
        toR += v * voice.send;
        voice.position += voice.step;
        if (--voice.left <= 0)
            voice.wave = nullptr;
    }
    // Orthogonal feedback diffusion. The two shorter reflections bring
    // the players together, the long diagonal pair decays behind them.
    const float a = room[0].read(), b = room[1].read(), c = room[2].read(), d = room[3].read();
    room[0].write(toL + .327f * (a + b + c + d), 1571);
    room[1].write(toR + .327f * (a - b + c - d), 1973);
    room[2].write(toR + .327f * (a + b - c - d), 2749);
    room[3].write(toL + .327f * (a - b - c + d), 3433);
    l += (a - c * .74f + d * .19f) * .34f;
    r += (b - d * .74f + c * .19f) * .34f;
    const float peak = std::max(std::abs(l), std::abs(r));
    bus += (peak - bus) * (peak > bus ? .012f : .00013f);
    float level = master * .705f / (1 + std::max(0.f, bus - .36f) * .77f);
    left += saturate(l * level);
    right += saturate(r * level);
}
