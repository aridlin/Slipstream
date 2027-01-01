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
