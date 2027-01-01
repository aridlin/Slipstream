// Weapon reports and foley are one-shot recordings. The minigun motor,
// belt and moving cable blend in and out independently of the trigger cuts.
#define WEAPON_CLIP(name) const Clip w_##name{packed::audio_w_##name.samples(), packed::audio_w_##name.frames, 1}
WEAPON_CLIP(bore);
WEAPON_CLIP(report);
WEAPON_CLIP(action);
WEAPON_CLIP(case);
WEAPON_CLIP(load);
WEAPON_CLIP(latch);
WEAPON_CLIP(gatling);
WEAPON_CLIP(drive);
WEAPON_CLIP(round0);
WEAPON_CLIP(round1);
WEAPON_CLIP(round2);
WEAPON_CLIP(launch);
WEAPON_CLIP(trail);
WEAPON_CLIP(blast);
WEAPON_CLIP(roll);
WEAPON_CLIP(coil);
WEAPON_CLIP(emp);
WEAPON_CLIP(ratchet);
WEAPON_CLIP(winch);
WEAPON_CLIP(haul);
WEAPON_CLIP(metal);
WEAPON_CLIP(impact);
#undef WEAPON_CLIP
constexpr const Clip *rounds[]{&w_round0, &w_round1, &w_round2};

// A voice follows the physical object until the player stops the action.
// Update targets on game frames. Smooth in samples on the 48 kHz thread.
struct Mechanism {
    double pos = 0;
    float gain = 0, target = 0, pitch = 1, speed = 1, pan = 0, side = 0;
    void follow(float level, float rateScale, float balance) {
        target = level;
        speed = rateScale;
        side = balance;
    }
    void mix(const Clip &clip, float &l, float &r, float release, bool loop = true) {
        if (target == 0 && gain < .00001f)
            return;
        gain += (target - gain) * (target > gain ? .004f : release);
        pitch += (speed - pitch) * .0014f;
        pan += (side - pan) * .002f;
        if (!loop && pos >= clip.frames)
            return;
        float value = clip.read(pos, 0) * gain;
        l += value * (1.f - pan);
        r += value * (1.f + pan);
        pos += increment * pitch;
        if (loop && pos >= clip.frames)
            pos -= clip.frames;
    }
};

// The pilot hears the gun mounted just outside the cabin. Snapshots are
// slower than the 18 Hz barrel, so clock confirmed rounds at the output
// sample rate. Never play one report per packet or loop a stale trigger.
struct RailGun {
    Mechanism feed;
    std::array<Hit, 3> cuts{};
    int aircraft = -1, received = 0, queued = 0, interval = 0, tail = 0;
    unsigned serial = 0;
    float pan = 0, insideL = 0, insideR = 0;
    int ringing = 0;
    // A replacement mixer can join halfway through an existing capture.
    bool resync = true;

    void track(const Game &g) {
        const auto &seat = g.team.seat;
        const auto &peer = g.team.other;
        if (!g.flyingLift() || g.dead || g.won || !g.peerLive ||
            peer.role != Game::Team::Gunner || seat.id != peer.id) {
            // Skip anything fired across a gap in the connection. A fresh
            // boarding starts a new counter, even on the same aircraft.
            resync = g.flyingLift() && !g.peerLive;
            aircraft = -1;
            received = queued = interval = tail = 0;
            feed.target = 0;
            return;
        }
        if (aircraft != seat.id) {
            aircraft = seat.id;
            received = resync ? g.team.otherShots : max(0, g.team.otherShots - 1);
            resync = false;
        }
        // Keep only a short burst after a slow reply. Resent snapshots do
        // not create extra rounds and a lost reply cannot queue a fusillade.
        queued = min(3, queued + max(0, g.team.otherShots - received));
        received = max(received, g.team.otherShots);
        pan = bearing(g, g.p + seat.rail() + vec3(0, 1.28f, 0));
        feed.side = pan;
    }
    void mix(float &l, float &r) {
        if (!queued && !ringing) return;
        if (interval > 0) --interval;
        if (queued && !interval) {
            --queued;
            interval = (rate * 8 + 72) / 144;
            tail = interval + rate / 26;
            // Pitch the outside report down through the cabin. The belt
            // stays separate from the pilot's controls and local weapons.
            constexpr float pitch[]{.89f, .904f, .861f, .913f, .882f};
            auto &cut = cuts[serial % cuts.size()];
            cut = {rounds[serial % std::size(rounds)], 0, increment * pitch[serial % std::size(pitch)], .20f, pan};
            ringing = rate / 4;
            ++serial;
            feed.follow(.119f, .78f, pan);
        }
        if (tail && !--tail) feed.target = 0;
        float left = 0, right = 0;
        feed.mix(w_gatling, left, right, .0014f);
        for (auto &cut : cuts) cut.mix(left, right);
        // Attenuate the exposed crack through the cockpit shell. The gunner
        // still gets the full-band report from the local weapon mixer.
        insideL += .31f * (left - insideL);
        insideR += .31f * (right - insideR);
        l += insideL;
        r += insideR;
        --ringing;
    }
};

struct Ordnance {
    RailGun rail;
    Mechanism motor, belt, cable, trail;
    unsigned volley = 0;
    bool rocketLive = false;
    void track(const Game &g) {
        const bool live = !g.dead && !g.won;
        rail.track(g);
        const float rpm = live ? sat(g.rotorHeat) : 0;
        motor.follow(.087f * rpm, .28f + .44f * rpm, -.27f);
        belt.follow(live && g.spinning ? .33f * rpm : 0, .70f + .22f * rpm, -.12f);

        float pull = 0, pan = 0;
        if (live && g.harpoonTarget >= 0 && g.harpoonFX > Game::harpoonTail) {
            const vec3 tip = g.harpoonTip();
            pull = sat(glm::distance(g.p, tip) / 30.f);
            pan = bearing(g, tip) * .6f + (g.harpoonRight ? .22f : -.22f);
        }
        if (live && g.onCore() && g.rideTime < .53f)
            cable.follow(.21f, 1.42f - 1.10f * g.rideTime, bearing(g,g.grabPoint)*.6f);
        else if (live && g.reel.latched)
            cable.follow(.21f, .63f + 1.52f * g.reel.age, bearing(g,g.hose(1)) * .64f);
        else
            cable.follow(.21f * pull, 1.15f - .5f * pull, pan);

        // A fast airburst can begin and end in one game frame. Never loop
        // a launch hiss or start a ghost trail after the explosion.
        if (live && g.rocket.active) {
            if (!rocketLive)
                trail.pos = 0;
            const float close = 1.f / (1.f + glm::distance(g.p, g.rocket.pos) * .041f);
            trail.follow(.47f * close, .78f + .38f * close, bearing(g, g.rocket.pos));
            rocketLive = true;
        } else {
            trail.target = 0;
            rocketLive = false;
        }
    }
    void mix(float &l, float &r) {
        rail.mix(l, r);
        motor.mix(w_drive, l, r, .0005f);
        belt.mix(w_gatling, l, r, .0011f);
        cable.mix(w_winch, l, r, .0009f);
        trail.mix(w_trail, l, r, .0018f, false);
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
    unsigned serial = 0;
    void start(int kind, float duration, float side, float level) {
        count = 0;
        // Vary the report slightly while keeping shell and latch contacts
        // pinned to the same animation phase, even with Overclock.
        static constexpr float shifts[]{1.f, .977f, 1.014f, .993f, 1.027f};
        const float variation = shifts[serial++ % std::size(shifts)];
        auto cue = [&](float phase, const Clip &clip, int offset, int ms, float pitch, float gain,
                       float pan = .27f) {
            int delay = int(phase * duration * rate + .5f);
            int length = min(ms * rate / 1000, int(duration * rate) - delay);
            cuts[count++] = {{&clip, offset * 32., increment * pitch * variation, gain * level, side * pan, delay},
                             0, length};
        };
        switch (kind) {
        case Riveter:
            cue(0, nailer, 43, 52, .94f, .49f);
            cue(0, crack, 18, 68, .84f, .29f, .14f);
            cue(.73f, w_latch, 41, 23, 1.68f, .24f);
            break;
        case Shotgun:
            // Two different 12-gauge reports. The sharp leading transient
            // clears the body by a few ms. Match doublebarrel.inc's open,
            // separate ejections, seat, closing breech and locked hinge.
            cue(0, w_bore, 0, 780, .92f, .66f, .12f);
            cue(0, w_report, 0, 165, 1.04f, .36f, .21f);
            cue(.09f, breech, 22, 96, .88f, .53f);
            cue(.195f, w_case, 0, 94, 1.14f, .34f, .05f);
            cue(.212f, w_case, 0, 106, .95f, .28f, .54f);
            cue(.508f, w_load, 19, 215, .92f, .50f);
            cue(.755f, w_action, 0, 115, .97f, .32f);
            cue(.82f, breech, 1949, 183, .8f, .64f);
            break;
        case RailLance:
            cue(0, crack, 19, 195, .93f, .48f, .12f);
            cue(0, w_coil, 8, 217, .83f, .37f, .06f);
            cue(.012f, w_blast, 0, 261, 1.49f, .29f, .14f);
            cue(.72f, w_action, 16, 74, .94f, .30f);
            cue(.788f, w_latch, 0, 76, 1.17f, .34f);
            break;
        case ArcCaster:
            cue(0, w_coil, 0, 216, 1.19f, .58f);
            cue(.21f, w_metal, 0, 58, 1.21f, .21f);
            cue(.34f, w_ratchet, 16, 96, 1.17f, .20f);
            cue(.675f, w_latch, 3, 92, 1.36f, .32f);
            cue(.755f, w_impact, 0, 96, 1.32f, .22f);
            break;
        case Harpoon:
            // The travel rasp plays even on a miss. Only a snag adds the
            // moving chain loop tracked from the cable endpoint.
            cue(0, w_launch, 0, 139, 1.24f, .34f);
            cue(0, w_ratchet, 16, 235, .94f, .41f);
            cue(.035f, w_haul, 15, 445, 1.22f, .29f);
            cue(.76f, w_latch, 0, 95, 1.08f, .25f);
            cue(.878f, w_action, 17, 108, .94f, .36f);
            break;
        case Flak:
            cue(0, w_round0, 0, 112, .72f, .49f, .14f);
            cue(0, w_report, 0, 157, 1.08f, .32f);
            cue(.265f, w_impact, 0, 83, 1.24f, .27f);
            cue(.365f, w_case, 0, 76, 1.14f, .23f, .45f);
            cue(.715f, w_action, 14, 122, 1.18f, .32f);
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
