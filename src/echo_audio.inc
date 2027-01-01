// Reverse the recorded cloth and aluminium contacts into the same instant
// on arrival. On spring, the runner's forward slap meets that same reversed
// hit. Source cuts are credited in MOVEMENT.txt and WEAPONS.txt.
struct EchoAudio {
    struct Take {
        const Clip *clip = nullptr;
        double pos = 0, stride = 0;
        float gain = 0;
        int delay = 0;

        void start(const Clip &cut, float volume, float speed, float wait = 0) {
            *this = {&cut, speed < 0 ? double(cut.frames - 1) : 0., increment * speed, volume,
                     int(wait * rate)};
        }
        float read() {
            if (!clip)
                return 0;
            if (delay) {
                --delay;
                return 0;
            }
            const float sample = gain * clip->read(pos, 0);
            pos += stride;
            if (pos < 0 || pos >= clip->frames)
                clip = nullptr;
            return sample;
        }
    };
    struct Cue {
        Take front, back;
        float pan = 0, side = 0, gain = 0, reach = 0;
        float accent = 0;
        bool playing() const { return front.clip || back.clip; }
        void locate(const Game &g, vec3 point, bool start) {
            side = bearing(g, point);
            const float d = glm::distance(point, g.p + vec3(0, g.eyeHeight(), 0));
            reach = sat(1 - d / 57.f) / (1 + .055f * d);
            if (start) {
                pan = side;
                gain = reach;
            }
        }
        void mix(float &l, float &r, float room = 0) {
            if (!playing())
                return;
            pan += (side - pan) * .003f;
            gain += (reach - gain) * .003f;
            // Give the case or cloth a little more definition than the
            // reversed body. Keep both at their original bearing.
            const float lift = accent * room;
            const float sample = gain * (front.read() * (1 + lift) + back.read() * (1 + .72f * lift));
            l += sample * (1 - pan);
            r += sample * (1 + pan);
        }
    };
    // Two shot slots let a reversed report finish under the next trigger.
    // The disappearing contact must survive even a full minigun belt.
    Cue arrival, spring, discharge;
    std::array<Cue, 2> shots{};
    float age = -1, time = -1, lastShot = -1;
    unsigned count = 0;
    bool spent = false;
    float level = 1, lowL = 0, lowR = 0;
    bool sounding = false, fading = false;

    float room = 0, dip = 0, depth = 0;
    int hold = 0;

    void clock(const Game &g) {
        // Only battle observes forward ticks. Frame draws can scrub history.
        if (time >= 0 && (g.time < time || g.dead || !g.echoAllowed())) {
            age = time = -1;
            fading = true;
        }
    }
    void step(const Game &g) {
        clock(g);
        const auto &e = g.echo;
        if (e.pulsed && !g.dead && g.echoAllowed()) {
            // A reversed arc answers the local pulse from the spent echo.
            // Reuse the credited high-voltage recordings in WEAPONS.txt.
            const bool start = (g.flags & Pulse) && e.remaining == Game::Echo::pulseLife && time != g.time;
            if (start) {
                discharge.front.start(w_coil, .64f, -.73f, .092f);
                discharge.back.start(w_emp, .78f, 1.42f, .394f);
                sounding = true;
                fading = false;
            }
            if (discharge.playing()) discharge.locate(g, e.p, start);
            time = g.time;
            age = -1;
            return;
        }
        if (g.dead || !g.echoAllowed() || !e.active) {
            age = -1;
            return;
        }
        if (e.age == age)
            return;
        const bool start = age < 0 || e.age < age;
        const vec3 chest = e.p + vec3(0, 1.34f, 0);
        if (start) {
            *this = {};
            // Resuming in the middle of an echo must not announce it twice.
            if (e.age <= .035f) {
                arrival.front.start(deck_foley::suit, .50f, -.53f);
                arrival.back.start(w_impact, .255f, -.7f, .056f);
                sounding = true;
            }
            spent = e.stepped && e.stepFX < .30f;
        }
        time = g.time;
        age = e.age;
        if (arrival.playing()) {
            arrival.locate(g, chest, start);
            if (start) {
                arrival.accent = .38f;
                depth = .23f * sat(arrival.reach * 2);
                hold = int(.14f * rate);
            }
        }
        // Keep the cadence, but group extremely close volleys. The quiet
        // ejection comes first, then the report collapses into the muzzle.
        if (e.fired && age - lastShot >= .065f) {
            auto &cue = shots[count++ % shots.size()];
            const float ratio = 1.4f + .065f * float((count * 3) % 4);
            cue.front.start(w_case, .18f, ratio);
            cue.back.start(w_report, .30f, -ratio);
            cue.locate(g, chest + .53f * e.aim, true);
            // Only punctuate spaced shots. No repeated dips on automatic
            // fire, or double accent when the first shot coincides with entry.
            const bool spaced = age - lastShot >= .24f && (age > .20f || !arrival.playing());
            cue.accent = spaced ? .40f + .56f * (1 - cue.reach) : 0;
            if (spaced && cue.reach > .025f) {
                depth = .19f * sat(cue.reach * 5);
                hold = int(.105f * rate);
            }
            lastShot = age;
            sounding = true;
        }
        // Pin the contact where the runner pushed off. Follow the source
        // on arrival only, while its position can still diverge rapidly.
        if (e.stepped && !spent) {
            spring.front.start(deck_foley::rails[0], .56f, .69f);
            spring.back.start(w_impact, .31f, -1.32f, .012f);
            spring.locate(g, e.p + vec3(0, Game::Echo::height, 0), true);
            spent = sounding = true;
        }
    }

    float mix(float &l, float &r, float warning, bool radio) {
        // Reserve headroom for incoming fire and voice. Use a short attack
        // and a longer release, even if the wave has already ended.
        if (!sounding && !dip)
            return 0;
        const float free = (radio || fading) ? 0.f : 1 - warning;
        room += (free - room) * .014f;
        const float aim = hold > 0 && sounding ? depth * free : 0.f;
        if (hold > 0) --hold;
        dip += (aim - dip) / (rate * (aim > dip ? .008f : .042f));
        if (dip < .00001f && !aim) dip = 0;
        if (!sounding)
            return dip;
        float a = 0, b = 0;
        arrival.mix(a, b, room);
        spring.mix(a, b);
        discharge.mix(a, b);
        for (auto &shot : shots)
            shot.mix(a, b, room);
        // Leave the bright edge of a shot to the real runner. A brief
        // release keeps a rewind or an interrupted transmission click-free.
        const float target = fading ? 0.f : (radio ? .46f : 1.f) * (1 - .72f * warning);
        level += (target - level) * .004f;
        lowL += (a - lowL) * .43f;
        lowR += (b - lowR) * .43f;
        l += lowL * level;
        r += lowR * level;
        if ((fading && level < .00004f) ||
            (!arrival.playing() && !spring.playing() && !discharge.playing() && !shots[0].playing() && !shots[1].playing() &&
             std::abs(lowL) + std::abs(lowR) < .00001f)) {
            lowL = lowR = 0;
            sounding = false;
        }
        return dip;
    }
};
