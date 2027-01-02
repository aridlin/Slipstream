#include "packed.hpp"
#include "music.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstdlib>
#include <string_view>

namespace {
// Folia ground after Arcangelo Corelli, La Follia, Op. 5 no. 12, first
// edition (Rome, Gasparo Pietra Santa, 1700), pp. 62-68. New top lines,
// movement variations, orchestration, jazz interlude and percussion.
constexpr int rate = 48000;
enum Part {
    Piano,
    Bow,
    Short,
    Bass,
    Horn,
    Trumpet,
    Kick,
    Snare,
    Hat,
    Tom,
    Ride,
    Crash,
    Cut0,
    Cut1,
    Cut2,
    Cut3,
    Cut4,
    Cut5,
    Cut7,
    Cut9,
    Cut18,
    Cut20,
    Cut30,
    Suck,
    Body,
    Lash,
    Wire,
    Mach,
    Fly,
    Inhale,
    Ratchet,
    Under,
    Shard,
    Drift,
    Mouth,
    Motor,
    Grit,
    Bark,
    Wake,
    Snap,
    JetAir,
    Rip,
    Haze,
    Foil,
    Slide,
    Lock,
    Plate
};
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
const Sample cuts[] = {
    KEY(cut0, 60),
    KEY(cut1, 60),
    KEY(cut2, 60),
    KEY(cut3, 60),
    KEY(cut4, 60),
    KEY(cut5, 60),
    KEY(cut7, 60),
    KEY(cut9, 60),
    KEY(cut18, 60),
    KEY(cut20, 60),
    KEY(cut30, 60),
    KEY(suck, 60),
    KEY(body, 60),
    KEY(lash, 60),
    KEY(wire, 60),
    KEY(mach, 60),
    KEY(fly, 60),
    KEY(inhale, 60),
    {packed::audio_w_ratchet.samples(), packed::audio_w_ratchet.frames, 60},
    KEY(under, 36),
    KEY(shard, 60),
    KEY(drift, 60),
    KEY(mouth, 60),
    KEY(motor, 36),
    KEY(grit, 34),
    KEY(bark, 38),
    KEY(wake, 36),
    KEY(snap, 60),
    KEY(jetair, 60),
    KEY(rip, 60),
    KEY(haze, 60),
    KEY(foil, 60),
    // Trim two strokes from the same packed recording at 32 kHz.
    {packed::audio_w_action.samples()+16*32, (116-16)*32, 60},
    {packed::audio_w_action.samples()+199*32, packed::audio_w_action.frames-199*32, 60},
    {packed::audio_w_impact.samples(), packed::audio_w_impact.frames, 60},
};
static_assert(packed::audio_w_action.frames > 230*32);
static_assert(std::size(cuts) == Plate - Cut0 + 1);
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
    const auto bank = part >= Cut0 ? Bank{cuts + (part-Cut0),1} : banks[part];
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
    const bool drum = part >= Kick && part <= Ratchet;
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
    float release = part == Drift                  ? .051f
                    : part == Under                ? .028f
                    : part >= Shard                ? .011f
                    : part >= Cut0 && part <= Suck ? .009f
                    : drum                         ? .035f
                    : part == Bow                  ? .19f
                    : part == Piano                ? .115f
                    : part == Bass                 ? .054f
                                                   : .08f;
    float roomSend = part == Drift                  ? .48f
                     : part == Under                ? .02f
                     : part >= Shard                ? .23f
                     : part >= Cut0                 ? .118f
                     : part == Bass || part == Kick ? .09f
                     : part == Bow || part == Horn  ? .67f
                     : drum                         ? .24f
                                                    : .43f;
    if (part >= Motor) {
        release = part == Haze    ? .081f
                  : part == Foil  ? .029f
                  : part == Wake  ? .044f
                  : part == Motor ? .024f
                  : part == Snap  ? .038f
                                  : .012f;
        roomSend = part == Haze    ? .62f
                   : part == Foil  ? .40f
                   : part == Motor ? .015f
                   : part == Wake  ? .6f
                   : part == Snap  ? .32f
                                   : .21f;
    }
    if (part == Slide || part == Lock || part == Plate) {
        release = .009f;
        roomSend = .085f;
    }
    *v = {key->wave,
          key->frames,
          int(rate * (delay + random() * (part >= Cut0 ? .00065f
                                          : drum       ? .0025f
                                                       : .007f))),
          duration,
          std::min(duration / 2, int(rate * release)),
          0.,
          step,
          gain * std::sqrt(1 - shift),
          gain * std::sqrt(1 + shift),
          roomSend};
    if (section == Run || section == Title) {
        if (part == Body || part == Cut0 || part == Cut9 || part == Snap || part == Lock || part == Plate)
            v->bus = Bus::Key;
        if (part == Motor)
            v->bus = Bus::Low;
        if (part == Grit || part == Bark || part == Wake || part == Haze)
            v->bus = Bus::Edge;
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
        detector = 0;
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

    // Resolve combat on the next beat, independently of landing.
    if (p.release) --p.release;
    if (p.resolve && !p.pressure && n % 4 == 0) {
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
    const float e = dynamics;
    const int row = bar % 16;
    const int variation = (int((seed >> 7) & 3) + (bar / 16)) % 4;
    const bool fill = (row % 4 == 3 && n >= 12);
    const bool peak = e > .69f && combat < .45f && relief < .45f;
    const bool stopTime = (row == 7 || row == 15) && n >= 6 && n < 12;
    const bool answering = (bar / 16) % 2;
    const float drive = (.62f + .31f * e) * (1 - .8f * relief) *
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
        const float stabs = (1 - .78f * combat - .8f * style) * (1 - relief);
        const float len = (i == 0 && row % 2 == 0) ? .238f : .138f;
        play(Short, melody - 12, .211f * stabs, len, -.37f);
        if (peak || i % 2 == 0) {
            play(Trumpet, melody - 12, .162f * stabs, len, .22f);
            play(Horn, melody - 24, .158f * stabs, len + .039f, -.2f);
        }
        play(reply ? Bow : Piano, melody, (reply ? .254f : .242f) * style,
             i == 0 ? .54f : .37f, reply ? -.34f : .24f);
        if (i % 2 == 0) {
            play(reply ? Piano : Bow, melody - 12, .135f * style, .56f, reply ? .36f : -.42f, .015f);
            play(Piano, melody, .243f * relief, .72f, .13f);
        }
    }
    if (n == 0 || (n == 8 && (relief > .35f || row == 14))) {
        const float swell = (.077f + .073f * style + .098f * relief) *
                            (1 - .58f * combat);
        play(Bow, h.upper, swell, 1.17f, -.6f);
        play(Bow, h.middle, swell, 1.18f, .53f, .017f);
    }
    if (stopTime && n == 8) {
        play(Horn, h.lower, .212f * drive, .31f, -.34f);
        play(Trumpet, h.top - 12, .164f * drive, .28f, .3f);
    }
    // No repeated cymbal on every kill. Leave at least two beats between
    // answers, and keep the first one clear of the actual contact.
    if (!arrangement.accent && !arrangement.pressure && !arrangement.release) {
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

// The standard kit is available for comparison with the same arrangement.
// Read only once at startup, outside the render callback.
static const bool useHardware = [] {
    const char *percussion = std::getenv("SLIPSTREAM_PERCUSSION");
    return !percussion || std::string_view(percussion) != "kit";
}();

// Mach Cut IV, alternate take. An edit is one bar on the sampler. Capital letters
// strike the kit. K/L put the bass on the kick, d/p/m/o answer it between
// hits, and x/X replay pieces of the printed snare, reese and rocket tail.
// Each successive hit or hard rest closes the previous bass gate.
void Music::mach(int bar, int n, float tick) {
    const bool title = section == Title;
    if (!title) conduct(n);
    auto &p = arrangement;
    const float energy = title ? .46f : dynamics;
    const float style = p.style * (1 - p.combat);
    const int row = bar % 8, phrase = bar / 8 % 8;
    const bool push = phrase == 2 || phrase == 5 || phrase == 7;
    const bool half = (phrase == 3 && row < 6) || (title && phrase % 2 == 0 && row < 4);
    const bool drop = phrase == 3 || phrase == 6;
    const float drums = (.69f + .27f*energy) * (1 - .83f*p.relief) * (1 - .15f*p.combat);
    const float width = .20f + .54f*style;
    const float air = (1 - p.combat*.74f)*(1 - .84f*p.relief);
    const int turn = (seed >> 5) % 3;
    struct Edit { int root; char hits[17]; };
    static constexpr Edit edits[] = {
        {29, "K--g" "S.dp" "-gK-" "Sgm-"}, // 0
        {29, "K-gk" "S.od" "--Sg" "p--x"},
        {29, "K--g" "S.dp" "-gK-" "S.od"},
        {29, "k.p-" "SxgK" "-gSf" "txX!"},
        {32, "K--g" "S.dp" "-gK-" "Sgdk"}, // 4
        {32, "K.gK" "S.gd" "-gL-" "Sfkg"},
        {29, "K--g" "S.dp" "gKSt" "tSfx"},
        {29, "K.xk" "S.d-" "kgSX" "X!!!"},
        {29, "K.g-" "S.K-" "g.d-" "S.gk"}, // 8
        {29, "K.K-" "S.gk" "gK.S" "gp.d"},
        {27, "K--g" "S.dp" "-gK-" "S.gx"},
        {27, "K-gd" "Skxg" "L-gk" "S.Xx"},
        {29, "K.gx" "S.dp" "-gK-" "Sxm-"}, // 12
        {29, "K.gK" "Sxod" "-.Sg" "p-Xx"},
        {32, "K..g" "S.dx" "K.gk" "S.gX"},
        {29, "K-Kg" "Sxgk" "SX!!" "!!!!"},
        {29, "K---" "--pp" "S.m-" "d---"}, // 16
        {29, "K--g" "k.d-" "S.op" "----"},
        {32, "K---" "-gK-" "S--g" "d-p-"},
        {27, "K-gd" "-.k-" "S.xt" "ttXX"},
        {29, "k.d-" "F.dp" "-gK-" "Sxm-"}, // 20
        {29, "k.dp" "F.od" "k.Sg" "p-Xx"},
        {32, "k.p-" "F.d-" "k.gK" "S.dx"},
        {29, "K-gk" "Sx.K" "-gsx" "SXx!"},
        {29, "K--." "S.dp" "-.K-" "S..g"}, // 24
        {29, "K.gk" "S..." "L--." "S.x."},
        {29, "K--." "g.dp" "-gK-" "Sgm-"}, // 26
        {29, "K--g" "S.od" "----" "p---"},
        {29, "K.xk" "S.d-" "kgSX" "d---"},
        {29, "K..g" "Sxtt" "tx.g" "SX!!"},
        // Second endings. r/R are the two parts of one pump action.
        {29, "K.xk" "S.d-" "kgSX" "r!R!"}, // 30
        {29, "K.gk" "S..." "L--." "r.R."},
        {29, "K--." "S.dp" "--k." "S..k"},
        {27, "k..d" "S.gK" "--.g" "P..."},
        {29, "K-g." "S.p-" "gK--" "---!"}, // 34
        {29, "K..k" "S.gd" "--k." "Sg.."},
        {29, "k.p-" "S.xK" "--Sg" "d--k"},
        {32, "K-.g" "S..d" "gL--" "Pwk."},
        {29, "K--g" "S.dp" "--.K" "S.og"}, // 38
        {27, "K..d" "-.k-" "S.xt" "ttXX"},
        {29, "K.gK" "S.d-" "g.k." "r.R!"},
        {29, "K..g" "S.kp" "--K-" "S.wk"},
        {29, "K..k" "S.gd" "-K.g" "Sxp-"}, // 42
        {29, "K--." "S.dp" "-.K-" "P.gk"},
        {29, "K--g" "S.dp" "-gK-" "S.m-"},
        {29, "k.gd" "S--k" ".K-g" "P.x."}
    };
    static constexpr int page[][8] = {
        {0,1,2,3,4,37,0,30},    {0,8,38,9,10,40,6,28},
        {12,13,44,36,14,5,6,29},   {16,17,26,27,18,19,21,15},
        {0,42,38,3,4,11,6,23},   {20,21,22,13,41,9,10,28},
        {8,9,10,40,16,39,12,15}, {0,13,38,36,14,37,6,23}
    };
    static_assert([] {
        for (auto &edit : edits)
            if (std::string_view(edit.hits).size() != 16) return false;
        for (auto &section : page)
            for (int id : section)
                if (id < 0 || id >= int(std::size(edits))) return false;
        return true;
    }());
    int id = page[phrase][row];
    if (half && title && phrase != 3) id = 16 + row;
    if (p.grouped) {
        // Keep the first statement, then displace the pickup or tie
        // the low note across beat four instead of looping two bars.
        static constexpr int danger[2][8] = {
            {24,25,32,33,24,31,43,35}, {24,45,32,25,24,35,34,33}
        };
        id = danger[(bar/32)%2][row];
    }
    const auto &edit = edits[id];
    const int root = edit.root;
    char c = edit.hits[n];
    const bool reply = c == 'd' || c == 'p' || c == 'm' || c == 'o';
    // Keep the two-note response audible on the busier flight bars and
    // under threat. Leave the game effects and the main kick untouched.
    const bool answer = (row == 4 || row == 6 || p.grouped) &&
                        edit.hits[6] == 'd' && edit.hits[7] == 'p';
    const bool accent = !title && !p.accent && !p.pressure && !p.release &&
                         (events & (Boost | Perfect | Spring | Kill | Catch));
    if (accent && (c == '.' || c == 'g')) {
        c = 'x';
        p.accent = 8;
    }
    const int pitch = tick < .077f ? 66 : 65;
    const float side = (row % 2 ? width : -width);
    auto hit = [&](int part, int note, float gain, float len, float pan, float at = 0.f) {
        play(part,note,gain*drums,len,pan,at);
    };
    // Continuous ride and alternating ghost hands keep the pulse through the recuts.
    if (c != '!' && c != 'X' && c != 'r' && c != 'R' && c != 'w') {
        const float hats = (half ? (.04f+.126f*row) : 1.f) * (1 - .63f*p.combat) * (reply ? .59f : 1.f) *
                           (answer && n >= 6 && n <= 8 ? .78f : 1.f);
        // Keep the offbeat, but drop the downbeat ride on answering bars.
        const bool skip = (id==32 || id==35 || id==38 || id==42 || id==34 || id==36);
        if (skip && !(n%4)) {
            if (n==8 && id!=34) hit(Cut1,pitch-1,.21f*hats,tick,-side,.004f);
        } else if (!(n%2)) {
            hit(Ride, 62 + (row+turn)%3, (n%4 ? .19f : .125f)*hats, .31f, width*.76f);
            hit(n%4 ? Cut2 : Cut1, pitch, (n%4 ? .39f : .21f)*hats, tick, -width);
        } else if (c == 'g' || c == '-' || c == '.') {
            hit(Cut1, pitch+1, (n%4 == 3 ? .23f : .155f)*hats, tick, .4f*side, .0028f);
        }
    }
    const bool main = c == 'K' || c == 'L';
    const bool kick = main || c == 'k' || c == 'F';
    if (kick) {
        const float level = main || n%4 == 0 ? 1.f : .78f;
        hit(n%2 ? Cut9 : Cut0, pitch-1, .49f*level, tick*1.05f, 0);
        hit(Body, 60, .57f*level, tick*1.65f, 0);
    }
    // Each substitution uses a single sampler trigger, so switching to
    // the regular kit keeps the random seed and the rest of the take intact.
    if (c == 'r') {
        if (useHardware) hit(Slide,59,.98f,tick*1.25f,-.15f);
        else hit(Cut3,pitch,.40f,tick,-.15f);
    } else if (c == 'R') {
        if (useHardware) hit(Lock,58,1.08f,tick*1.23f,.09f);
        else hit(Snap,62,.54f,.17f,.09f);
    } else if (c == 'P') {
        if (useHardware) hit(Plate,63,.73f,tick*1.55f,-.05f);
        else hit(Snap,61,.56f,.17f,-.05f);
    } else if (c == 'w') {
        if (useHardware) hit(Ratchet,67,.66f,tick*1.47f,-side*.55f);
        else hit(Cut2,pitch,.41f,tick,-side*.55f);
    } else if (c == 'S' || c == 'F') {
        const bool hard = (n == 4 && !(row%2)) || half || n == 10;
        hit(Snap, hard ? 61 : 60, hard ? .605f : .52f,
            answer && n==4 ? tick*2.1f : hard ? .28f : .18f, -.035f);
        hit(hard ? Cut4 : Cut20, pitch, hard ? .34f : .275f, tick, .045f);
        if (hard) hit(JetAir, 67, .078f, answer ? .093f : .135f, -side, .007f);
        else hit(Lash, 65, .18f, .155f, .12f);
    } else if (c == 'g' || c == 'f' || c == 's') {
        hit(c == 'g' ? ((n+row+turn)%2 ? Cut7 : Cut3) : Cut20, pitch, c == 'g' ? .265f : .48f,
            tick*1.05f, side*.58f, .0025f);
        if (style > .32f || push)
            hit(JetAir, 66+n%4, .145f*std::max(.56f,style), tick*.74f, -side);
    }
    if (main || reply) {
        int span = 1;
        while (n+span < 16 && std::string_view("-.g").find(edit.hits[n+span]) != std::string_view::npos)
            ++span;
        const int note = root + (c == 'p' ? 7 : c == 'm' ? 3 : c == 'o' ? 12 : c == 'L' ? -2 : 0);
        const bool lift = ((phrase == 4 || phrase == 7) && (row == 0 || row == 2))
                       || ((phrase == 0 || phrase == 2 || phrase == 5) && row == 1 && n == 12);
        // Long low attacks swell back through the first backbeat.
        if (main && n+span+1 < 16 && edit.hits[n+span] == 'S' && edit.hits[n+span+1] == '.') span += 2;
        const float delay = main ? .018f : .002f;
        const float gate = (span-.06f)*tick - delay;
        hit(Motor, c == 'o' ? root : note, main ? .61f : .53f, gate, 0, delay);
        if (main) {
            hit(Grit,note,half ? .19f : .32f,gate,.08f,delay*.55f);
            hit(Wake,note,.33f,gate,-side*.71f,delay);
            if (span >= 3) {
                hit(Wake,note+12,.12f+.064f*style,gate,side,delay+.008f);
                const float bloom = (half ? .325f : .205f) * air;
                hit(Haze,note+24,bloom,gate+.045f,-.58f,delay);
                hit(Haze,note+24,.75f*bloom,gate+.026f,.61f,delay+.023f);
            }
        } else {
            hit(Grit,note+12,.18f,std::min(.105f,gate),side*.43f);
            hit(Wake,note+12,.24f,gate,-side*.46f);
            const bool call = row < 2 || id == 26 || id == 27 || (answer && (n==6 || n==7));
            hit(Foil,note+(lift ? 36 : 24),call ? .525f : .432f,gate+.016f,side*.48f);
            hit(Haze,note+24,.25f,gate+.048f,-side*.76f,.005f);
            if (n==12 && call && !p.grouped)
                hit(Foil,note+24,.20f,tick*1.1f,side,tick*1.52f);
            hit(Cut5,pitch-5,.25f,tick*.68f,side);
            if (span >= 2 && !(call && n==12))
                hit(Foil,note+24,.125f,gate*.82f,-side,.066f);
        }
    }
    if (!p.grouped && push && style > .35f && n == 11 && (row == 1 || row == 5)) {
        // A short descending snare drag lands on the returning pitched attack.
        for (int j=0; j<3; ++j)
            hit(Cut30,72-j*4,.34f+.035f*j,tick*.33f,side*(j-1),tick*j/3);
    }
    if (c == 't') {
        // Follow a rough tom with a double kick, then cut both to the same length.
        for (int j=0; j<2; ++j) {
            hit(Tom,64-(n%4)*2-j,.435f,tick*.77f,(j ? .35f : -.35f),j*tick*.5f);
            hit(Cut9,pitch+1,.37f,tick*.48f,0,j*tick*.5f);
        }
    }
    if (c == 'x' || c == 'X') {
        const int count = c=='X' ? (push || style > .67f ? 3 : 2) : 1;
        for (int j=0; j<count; ++j) {
            const float length = tick/count;
            hit(Rip,60 + (n%3-1)*3 + (row%2 ? -2 : 3)*j,
                (c=='X' ? .63f : .54f)-j*.068f, length, (j%2 ? side : -side)*.8f, j*length);
        }
    }
    // The flyby and its reversed intake lead into the same shared cut as the drums.
    if (row==0 && !n && !half) {
        hit(Crash,62,.26f,1.26f,.37f);
        if (!title && (phrase==0 || phrase==4)) play(Mach,58,.30f*air,.46f,0);
        if (phrase%2) {
            play(Fly,63,.32f*air,1.75f,-.5f);
            play(Fly,59,.23f*air,2.1f,.57f,.097f);
        }
    }
    if (row == 7 && !n && (drop || phrase==0)) play(Inhale,62,.24f*air,tick*13,-.29f);
    if (drop && row == 7 && n == 14) play(Suck,57,.48f*air,tick*2,.24f);
    if (!half && row == 3 && n == 10 && !p.grouped) hit(Wire,61,.19f,tick*3,-side);
    if (p.release == 16 && !title) {
        play(Inhale,65,.21f,tick*13,-.5f);
        play(Haze,root+24,.19f,tick*13,.51f);
    }
    events = 0;
}



// Read once during static startup, outside the audio callback.
static const bool classicScore = [] {
    auto choice = std::getenv("SLIPSTREAM_SCORE");
    return choice && std::string_view(choice) == "classic";
}();

void Music::perform() {
    if (!classicScore && (section == Run || section == Title)) {
        const float tick = 15.f / (section==Title ? 180.f : 188.f + 14.f*dynamics);
        untilNext += rate * double(tick);
        mach(pulse/16,pulse%16,tick);
        ++pulse;
        return;
    }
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
    float lowL = 0, lowR = 0, midL = 0, midR = 0, key = 0;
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
        switch (voice.bus) {
        case Bus::Low:
            lowL += u;
            lowR += v;
            break;
        case Bus::Edge:
            midL += u;
            midR += v;
            break;
        case Bus::Key:
            key = std::max(key, std::abs(u + v));
            [[fallthrough]];
        case Bus::Main:
            l += u;
            r += v;
            break;
        }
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
    // Short sidechain from the sounding kit after wait, velocity and gate.
    // 0.6 ms attack and 47 ms recovery. A quiet ghost leaves the sub intact.
    detector += (std::min(1.f, key * 1.36f) - detector) * (key * 1.36f > detector ? .034f : .00044f);
    if (detector < 1e-14f)
        detector = 0;
    l += lowL * (1 - .84f * detector) + midL * (1 - .56f * detector);
    r += lowR * (1 - .84f * detector) + midR * (1 - .56f * detector);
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
