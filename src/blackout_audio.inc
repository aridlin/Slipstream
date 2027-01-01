const Clip thunder{packed::audio_relay.samples(), packed::audio_relay.frames, 1};

template<class Mixer> void relaySounds(Mixer &m, const Game &g) {
    if (g.relayStrike()) {
        // Alternating cloud banks. Let the electrical strike lead the
        // rumble. The pitch changes with distance and the seed.
        const float side = g.relaySide();
        const float near = ((g.seed + 11 * g.relayCycle()) % 7) / 6.f;
        float level = g.rules.peaceful || g.run.quietFlight ? .21f : .34f;
        m.hit(thunder, level * (.78f + .22f * near), .87f + .24f * near,
              .42f * side, .39f - .12f * near);
    }
    if ((g.flags & Boost) && g.relayWing(g.last) && g.padFX >= .58f && g.dashLeft > 0) {
        m.hit(w_coil, .34f, 1.12f, -.19f);
        m.hit(w_coil, .19f, .82f, .23f, .092f);
    }
}

// Follow the bolt the player saw. A separate voice lets a warning duck
// the rumble, and a rewind can cancel a strike still travelling to the ear.
struct StormAudio {
    Hit roll{};
    float last = -1, targetPan = 0, targetGain = 0, sourceGain = 0;
    vec3 bolt{};
    uint32_t seed = 0;

    void step(const Game &g) {
        if (g.weather != Weather::Storm || g.fleet.empty() || g.shop || g.dead || g.won) {
            last = -1;
            sourceGain = targetGain = 0;
            return;
        }
        const float clock = g.stormClock();
        const int cycle = int(floorf(clock / Game::stormPeriod));
        const bool continuous = seed == g.seed && last >= 0 && clock >= last && clock - last < .2f;
        if (!continuous) sourceGain = 0;
        if (continuous && int(floorf(last / Game::stormPeriod)) < cycle && g.stormStrength() > .16f) {
            // Strike ends close to the flight level. Distance sets the
            // sound delay. The stereophonic bearing follows head turns.
            bolt = vec3(138 * g.boltSide(), 12, -290);
            sourceGain = (g.rules.peaceful || g.run.quietFlight ? .15f : .26f) * g.stormStrength();
            const float pitch = .88f + .036f * float((g.seed + 5u * cycle) % 7);
            roll = {&thunder, 0, increment * pitch, 0, 0, int(rate * glm::length(bolt) / 343.f)};
        }
        if (roll.clip) {
            targetPan = bearing(g, g.p + bolt + vec3(0, g.eyeHeight(), 0));
            targetGain = g.inCabin() ? .31f * sourceGain : sourceGain;
        }
        last = clock;
        seed = g.seed;
    }

    void mix(float &l, float &r, bool radio) {
        if (!roll.clip) return;
        roll.pan += (targetPan - roll.pan) * .0011f;
        roll.gain += (targetGain * (radio ? .46f : 1.f) - roll.gain) * .0015f;
        if (!targetGain && (roll.delay || roll.gain < .00001f)) {
            roll = {};
            return;
        }
        roll.mix(l, r);
    }
};
