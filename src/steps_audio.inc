// Movement foley. Keep personal contact sounds out of the hit pool so that
// automatic fire and a nearby explosion can't evict a handhold or a landing.
namespace deck_foley {
inline Clip mono(packed::Span sample) {
    return {sample.samples(), sample.frames, 1};
}
using namespace packed;
const Clip boots[] = {mono(audio_m_boot1), mono(audio_m_boot2), mono(audio_m_boot3), mono(audio_m_boot4)};
const Clip sprint[] = {mono(audio_m_run1), mono(audio_m_run2), mono(audio_m_run3), mono(audio_m_run4)};
const Clip panel[] = {mono(audio_m_plate1), mono(audio_m_plate2), mono(audio_m_plate3)};
const Clip rails[] = {mono(audio_m_bar1), mono(audio_m_bar2)};
const Clip leather[] = {mono(audio_m_glove1), mono(audio_m_glove2)};
const Clip slide[] = {mono(audio_m_slide1), mono(audio_m_slide2)};
const Clip sole = mono(audio_m_slam), palm = mono(audio_m_hold), suit = mono(audio_m_push);
} // namespace deck_foley

struct Movement {
    // All selection and scheduling happens under the device lock. The
    // renderer only advances active hits and a single sustained skid.
    std::array<Hit, 12> playing{};
    int count = 0, impactLock = 0;
    Hit skid{};
    bool release = false;
    unsigned stride = 0, grip = 0, slips = 0;
    float pace = .5f;
    int hands = 0;
    bool hollow = false, rail = false;

    void play(const Clip &clip, float gain, float pitch, float pan, int delayMs = 0) {
        if (count < int(playing.size()))
            playing[count++] = {&clip, 0, increment * pitch, gain, pan, delayMs * (rate / 1000)};
    }

    // One toe and heel for each stride. The shuffle shifts on every group
    // of four, so neither foot is tied to a single original recording.
    void step() {
        using namespace deck_foley;
        unsigned n = stride++;
        float pan = (n & 1) ? .105f : -.105f;
        float pitch = .90f + .11f * pace + .014f * float(n * 3 % 5);
        play(boots[(n + n / 4) % 4], .25f + .085f * pace, pitch, pan);
        if (pace > .08f)
            play(sprint[(n * 3 + 2 * (n / 5)) % 4], .155f * pace, pitch + .055f, pan, 3);
        if (hollow)
            play(panel[n % 3], .16f, pitch * .86f, pan * .47f, 9);
    }

    void land(float force) {
        using namespace deck_foley;
        // Collision correction can report a bump and a touchdown together,
        // or repeated side contacts against the same fin.
        const bool repeat = impactLock > 0;
        impactLock = rate * 78 / 1000;
        if (repeat)
            return;
        unsigned n = stride++;
        float pan = (n & 1) ? .10f : -.10f;
        float pitch = 1.03f - .22f * force;
        play(boots[n % 4], .29f + .17f * force, pitch, pan);
        play(sprint[(n + 1) % 4], .12f + .16f * force, pitch * 1.08f, -pan, 41 - int(20 * force));
        if (force > .2f)
            play(sole, .39f * force, .94f - .22f * force, 0, 7);
        if (hollow || force > .44f)
            play(panel[n % 3], (hollow ? .12f : .03f) + .13f * force, .81f * pitch, -pan, 53);
    }

    void grab() {
        using namespace deck_foley;
        unsigned n = grip++;
        float pan = hands == 1 ? -.22f : hands == 2 ? .22f : 0;
        float pitch = .92f + .043f * float(n % 4);
        play(palm, .44f, pitch, pan);
        play(rails[n % 2], rail ? .31f : .14f, pitch * (rail ? .97f : .74f), pan, 7);
        play(leather[n % 2], .16f, .86f + .09f * pace, pan, 19);
        if (hands == 3)
            play(palm, .29f, pitch * 1.07f, .14f, 45);
        hands = 0;
        rail = false;
    }

    void contact(const Game &game) {
        using namespace deck_foley;
        pace = sat((game.speed - 4.f) / 14.f);
        int index = game.mantle >= 0 ? game.mantle : game.floor;
        rail = game.rung;
        if (index >= 0 && index < int(game.fleet.size())) {
            const auto &deck = game.fleet[index];
            hollow = deck.compact() || deck.climb || deck.style == 5;
            rail = deck.climb || game.rung;
        }
        if (game.flags & Catch)
            hands = game.hands;
        if (game.flags & Slide) {
            unsigned n = slips++;
            play(suit, .25f, .89f + .04f * pace, -.12f);
            skid = {&slide[n % 2], 0, increment * (.87f + .11f * pace), .38f, 0, 0};
            release = false;
        }
        // A shotgun or a hijacked drone can also set Leap in midair.
        if ((game.flags & Leap) && game.takeoffFX >= .23f && !(game.flags & (Fire | Boost))) {
            play(sprint[(stride + 1) % 4], .22f, 1.14f, .04f);
            play(suit, .13f, 1.04f, -.06f, 13);
        }
    }

    void mix(float &left, float &right) {
        if (impactLock)
            --impactLock;
        for (int i = 0; i < count;) {
            playing[i].mix(left, right);
            if (!playing[i].clip)
                playing[i] = playing[--count];
            else
                ++i;
        }
        if (skid.clip) {
            if (release)
                skid.gain = max(0.f, skid.gain - .38f / (.021f * rate));
            if (!skid.gain)
                skid.clip = nullptr;
            else
                skid.mix(left, right);
        }
    }
};
