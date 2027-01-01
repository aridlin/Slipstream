#include "packed.hpp"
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
#define KEY(name, n) {packed::band_##name.samples(), packed::band_##name.frames, n}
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
// Four-beat brass answer phrases, spaced to leave rests for bowed replies.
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
    const float weight = section == Run ? clip(gain * 1.65f) : 1.f;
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
    if (section == Run || section == Title) {
        if (part == Kick) {
            v->drive = 1;
            v->bend = 1.81f;
            kickDrop = std::max(kickDrop, weight);
        }
        if (part == Bass) {
            v->drive = 2;
            v->bend = 1.84f;
        }
        if (part == Tom) {
            v->drive = 3;
            v->bend = .7f;
        }
    }
}

void Music::control(float speed, int chain, float progress, int flags, int state, bool muted,
                    std::uint32_t songSeed, ScoreFlight context) {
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
        arrangement = {};
        flight = {};
        untilNext = 0;
    }
    if (section == Shop && (flags & Buy)) {
        play(Short, 76, .17f, .41f, -.4f);
        play(Short, 81, .18f, .46f, .1f, .055f);
        play(Short, 86, .18f, .69f, .5f, .116f);
    }
    if (section == Run) {
        // Do not bank old contacts while the score is switched off.
        if (silent && !master) {
            events = 0;
            arrangement = {};
            flight = {};
            return;
        }
        events |= flags;
        // A brief lock between two sixteenths still counts.
        arrangement.alert |= context.danger && !flight.danger;
        flight = context;
        idle = speed < 2 && !flight.style;
    }
}

// One update per musical sixteenth (~83 ms), independent of how often
// control() runs. Keep the same downbeat and chord through every change.
void Music::conduct(int n) {
    auto &p = arrangement;
    const float trick = clip((flight.style - 130) / 610.f);
    p.style += (trick - p.style) * (trick > p.style ? .135f : .07f);
    if (flight.danger || p.alert) {
        p.pressure = 8; // bridge gaps in volleys
        p.release = 0;
        p.resolve = true;
        p.alert = false;
    } else if (p.pressure)
        --p.pressure;
    p.combat += (float(p.pressure > 0) - p.combat) * (p.pressure ? .32f : .21f);

    // Latch the groove on eighths so a burst between subdivisions
    // can't produce a stray rush of bass notes.
    if (!(n % 2)) p.grouped = p.combat > (p.grouped ? .24f : .52f);

    // Keep a short jump in tempo. Let a sustained glide or an extended
    // rest uncover the wind, except when an attack is still under way.
    p.air = flight.airborne ? std::min(p.air + 1, 24) : 0;
    p.still = idle && !flight.airborne && !p.pressure && !p.resolve && !p.release ? std::min(p.still + 1, 32) : 0;
    if (p.air >= 15) p.resolve = true;
    const float space = p.pressure ? 0.f :
        std::max(clip((p.air - 4) / 8.f), clip((p.still - 9) / 14.f));
    p.space += (space - p.space) * (space > p.space ? .42f : .37f);

    // First grounded beat after danger, or after a long flight. Leave
    // the touchdown clear, then let the piano answer for one measure.
    if (p.release) --p.release;
    if (p.resolve && !p.pressure && !p.air && n % 4 == 0) {
        p.resolve = false;
        p.release = 16;
    }
    p.relief += (float(p.release > 0) - p.relief) * (p.release ? .52f : .24f);
    if (p.accent) --p.accent;
}

void Music::action(int bar, int n, int chord) {
    const Chord &h = harmony[chord];
    conduct(n);
    const float combat = arrangement.combat, relief = arrangement.relief;
    const float style = arrangement.style * (1 - combat) * (1 - relief);
    const float open = 1 - arrangement.space;
    const float e = dynamics;
    const int row = bar % 16;
    const int variation = (int((seed >> 7) & 3) + (bar / 16)) % 4;
    const bool fill = (row % 4 == 3 && n >= 12);
    const bool peak = e > .69f && combat < .45f && relief < .45f;
    const bool stopTime = (row == 7 || row == 15) && n >= 6 && n < 12;
    const bool answering = (bar / 16) % 2;
    const float drive = (.62f + .31f * e) * open * (1 - .8f * relief) *
                        (1 - .23f * combat - .25f * style);
    // In combat, trade the four-on-the-floor for a lower, uneven pulse.
    // Avoid adding a musical attack to the actual lock or round.
    const bool pressure = arrangement.grouped;
    const bool reply = ((bar / 2 + variation) & 1) != 0;
    const bool half = reply && style > .57f;
    const bool kick = pressure ? n == 0 || n == 6 || n == 10 + 2 * (row & 1)
                               : n % (half ? 8 : 4) == 0;
    // The kick and the upright alternate on eighths. The downbeat always
    // stays straight so catches and landing accents can fall between them.
    const bool build = row == 15 && n >= 8;
    if (kick && !stopTime && drive > .10f) {
        play(Kick, 56, .79f * drive, .275f, 0);
        play(Kick, 49, .46f * drive, .33f, 0, .026f);
        play(Kick, 69, .19f * drive, .049f, 0);
    }
    const bool offbeat = pressure ? n == 3 || n == 8 || n == 14 : n % 4 == 2;
    if (!stopTime && drive > .10f && (offbeat || (peak && n == 15 && row % 4 == 2))) {
        int root = h.bass;
        if (root < 32)
            root += 12;
        if (n == 14 && (row & 1))
            root += row % 4 == 1 ? 7 : -2;
        play(Bass, root, .63f * drive, .165f, 0);
        play(Bass, root + 19, .31f * drive, .108f, .08f);
        play(Horn, root + 12, .22f * drive, .155f, -.04f, .002f);
        play(Tom, n == 14 ? 71 : 69, .31f * drive, .095f, .04f);
        play(Short, root + 24, .22f * drive, .093f, -.2f, .005f);
        play(Hat, 62, .23f * drive * (1 - combat), .125f, -.29f);
    }
    if (n == 4 || n == 12) {
        play(Snare, 62, .40f * drive, .191f, .13f, .002f);
        play(Snare, 55, .21f * drive, .134f, -.27f, .014f);
    }
    if (peak && n % 2 && (n % 4 == 3 || (row & 1)))
        play(Hat, 65, .11f * drive, .073f, .32f);
    if ((n == 0 && row % 4 == 0) || (row == 7 && n == 12))
        play(Crash, 60, .16f * drive * (1 - combat), 1.31f, .29f);
    if (peak && (row & 2) && n % 4 == 2)
        play(Ride, 62, .116f * drive, .266f, .37f);
    if (!pressure && drive > .38f && (build || (fill && n >= 13))) {
        play(Snare, 53 + n - 8, drive * (.16f + .026f * (n - 8)), .098f, (n % 2 ? .28f : -.28f));
        if ((n == 15 || (n == 13 && peak)) && !build)
            play(Kick, 61, .64f * drive, .095f, 0);
    }
    // A held low string under the toms leaves the warning transients
    // above it. Use the same harmony as the underlying bass line.
    if (n == 0 || n == 8) {
        play(Bow, h.lower, .21f * combat, .72f, -.34f);
        play(Horn, h.middle - 12, .18f * combat, .65f, .34f, .017f);
    }
    // Pass the existing answer phrase between desks as the chain grows.
    // Trade the clipped top line for longer strokes.
    static constexpr int accents[4][5] = {
        {0, 3, 6, 9, 14}, {0, 2, 6, 10, 13}, {0, 3, 7, 10, 14}, {0, 3, 8, 11, 14}};
    for (int i = 0; i < 5; i++) {
        if (n != accents[(row / 4 + variation) % 4][i])
            continue;
        int melody = theme[answering && row % 8 < 6 ? row ^ 8 : row][i];
        if (melody < 0 || (i == 1 && row % 4 == 3))
            continue;
        const float stabs = open * (1 - .78f * combat - .8f * style) * (1 - relief);
        const float len = (i == 0 && row % 2 == 0) ? .238f : .138f;
        play(Short, melody - 12, .211f * stabs, len, -.37f);
        if (peak || i % 2 == 0) {
            play(Trumpet, melody - 12, .162f * stabs, len, .22f);
            play(Horn, melody - 24, .158f * stabs, len + .039f, -.2f);
        }
        const float lead = style * (.16f + .84f * open);
        play(reply ? Bow : Piano, melody, (reply ? .254f : .242f) * lead,
             i == 0 ? .54f : .37f, reply ? -.34f : .24f);
        if (i % 2 == 0) {
            play(reply ? Piano : Bow, melody - 12, .135f * lead, .56f, reply ? .36f : -.42f, .015f);
            play(Piano, melody, .243f * relief * open, .72f, .13f);
        }
    }
    if (n == 0 || (n == 8 && (relief > .35f || row == 14))) {
        const float swell = (.077f + .073f * style + .098f * relief) *
                            (1 - .58f * combat) * (.24f + .76f * open);
        play(Bow, h.upper, swell, 1.17f, -.6f);
        play(Bow, h.middle, swell, 1.18f, .53f, .017f);
    }
    if (stopTime && n == 8) {
        play(Horn, h.lower, .212f * drive, .31f, -.34f);
        play(Trumpet, h.top - 12, .164f * drive, .28f, .3f);
    }
    // No repeated cymbal on every kill. Leave at least two beats between
    // answers, and keep the first one clear of the actual contact.
    if (!arrangement.accent && !arrangement.pressure && !arrangement.release && open > .5f) {
        if (events & (Perfect | Boost | Spring | Kill)) {
            play(Short, h.upper + 12, .13f, .31f, -.35f, .064f);
            play(Piano, h.top, .16f, .53f, .33f, .084f);
            arrangement.accent = 8;
        } else if ((events & (Burst | Catch)) || ((events & Touchdown) && clean >= 2)) {
            play(Tom, 56, .14f, .23f, -.21f, .059f);
            arrangement.accent = 8;
        }
    }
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
            play(Piano, voicing[row][i], n == 7 ? .089f : .071f, n == 2 ? .43f : .28f, -.31f + i * .12f,
                 .009f * i);
    }
    int which = n == 0 ? 0 : n == 3 ? 1 : n == 6 ? 2 : n == 10 ? 3 : n == 14 ? 4 : -1;
    if (which >= 0 && line[row][which] >= 0) {
        int key = line[row][which];
        if (row % 2 == 0)
            play(Trumpet, key, .093f, which == 0 ? .47f : .35f, .31f, .012f);
        else
            play(Short, key + ((bar / 8) % 2 ? 12 : 0), .173f, which == 0 ? .69f : .38f, .19f, .018f);
    }
    if (n == 15 && row == 7)
        play(Snare, 62, .175f, .17f, -.19f);
}

void Music::overture(int bar, int n, int chord) {
    const Chord &h = harmony[chord];
    const int row = bar % 16;
    if (n % 4 == 0)
        play(Kick, 57, .5f, .195f, 0);
    if (n % 4 == 2) {
        play(Bass, h.bass, .427f, .182f, 0);
        play(Hat, 61, .212f, .113f, -.25f);
    }
    if (n == 4 || n == 12)
        play(Snare, 60, .28f, .22f, .31f);
    if (n == 0) {
        play(Bow, h.upper, .1f, 1.49f, -.54f);
        play(Bow, h.middle, .094f, 1.51f, .53f, .027f);
    }
    if (n == 0 || n == 3 || n == 7 || n == 10 || n == 14) {
        int key = theme[row][n == 0 ? 0 : n == 3 ? 1 : n == 7 ? 2 : n == 10 ? 3 : 4];
        if (key < 0)
            return;
        play(Short, key - 12, .198f, .224f, -.26f);
        if (row % 2 || n % 2 == 0)
            play(Trumpet, key - 12, .117f, .268f, .21f);
    }
}

void Music::perform() {
    const int steps = 16;
    const int n = pulse % steps, bar = pulse / steps;
    int chord = folia[bar % 16];
    if (bar % 16 == 14 && n >= steps / 2)
        chord = 1;
    const float bpm = section == Run     ? 176 + 8 * dynamics
                      : section == Shop  ? 96
                      : section == Title ? 158
                                         : 127;
    const float swing = section == Shop ? .18f : 0;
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
            play(Short, note, .21f, .89f, .2f);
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
            const int codaBar = (pulse - 32) / 16, beat = (pulse - 32) % 16;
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
    kickDrop *= .99958f;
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
        if (voice.drive) {
            // Parallel saturation on the close kick and pizzicato channels.
            float wet = x * (voice.drive == 1 ? 4.65f : 6.7f) / 32768.f;
            x = x * .38f + wet / (1 + std::abs(wet)) * 18432.f;
        }
        if (voice.left < voice.release) {
            float a = float(voice.left) / voice.release;
            x *= a * a * (3 - 2 * a);
        }
        if (!voice.drive)
            x *= 1.f - .8f * kickDrop;
        const float u = x * voice.gainL, v = x * voice.gainR;
        l += u;
        r += v;
        toL += u * voice.send;
        toR += v * voice.send;
        // Keep the pitch drop attached to the recorded transient even
        // when the game frame rate changes. No oscillators or live I/O.
        if (voice.drive) {
            voice.position += voice.step * (1. + voice.bend);
            voice.bend *= voice.drive == 1 ? .9954f : .9961f;
        } else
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
    float level = master *
                  (section == Run    ? .56f
                   : section == Shop ? .84f
                                     : .705f) /
                  (1 + std::max(0.f, bus - .36f) * .77f);
    left += saturate(l * level);
    right += saturate(r * level);
}
