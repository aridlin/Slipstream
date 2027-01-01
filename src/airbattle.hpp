#pragma once
#include "flight.hpp"

// Five merges, tied to the route instead of elapsed play time. Only their
// local clocks need to travel with a rewind or retry. Positions are shared
// by the tracer endpoints, aircraft, wing launch, HUD and spatial mixer.
namespace airbattle {
constexpr int intercept = 1;
constexpr float duration = 5.8f;
constexpr float fireLead = .26f;
constexpr float wingLife = 3.48f;
inline bool enabled(const Game &g) {
    return g.hasAirBattle();
}

using Clocks = std::array<int, 5>;
constexpr int finalTick = int(duration / timestep) + 1;
inline int ticks(float age) { return clamp(int(std::round(age / timestep)), 0, finalTick); }
void observe(Game &g, const Clocks &clocks);
inline int station(const Game &g, int pass) {
    const int count = int(g.fleet.size());
    const int ids[]{0, 4, 8, (count + 6) / 2, count - 3};
    return ids[pass];
}
inline float side(const Game &g, int pass) {
    // Shed the wing beside the low branch. Keep the high sling clear.
    return pass == intercept ? (g.fleet[6].base.x > g.fleet[4].base.x ? 1.f : -1.f)
                             : (g.seed & (1u << (pass + 4)) ? 1.f : -1.f);
}
inline float hit(int pass) {
    constexpr float at[]{1.64f, 1.11f, 1.78f, 1.49f, 1.87f};
    return at[pass];
}
inline int count(int pass) { return 3 + pass + (pass == 4); }
inline bool destroyed(int pass, int id) {
    return (id == 0 && pass != 0) || (id == 3 && pass == 4);
}
inline float strike(int pass, int id) {
    return hit(pass) + (id == 3 ? .58f : 0.f);
}
inline vec3 anchor(const Game &g, int pass) {
    return g.fleet[station(g, pass)].base + wind * g.time;
}

// Approach in opposing banks. Echelon offsets are in convoy coordinates
// until the lead is hit, when its wingmen peel off over the wreck.
inline vec3 offset(int pass, int id, float age, float sign) {
    float t = age - hit(pass);
    int slot = id / 2;
    if (pass == intercept && id == 0) {
        float a = min(0.f, t), b = max(0.f, t);
        return {sign * (32.f + 19.f * a * a + 14.f * b * b),
                8.f - 6.f * t + 11.f * a * a - 13.f * b * b, -15.f + 17.f * t * abs(t)};
    }
    const bool pursuer = id & 1;
    const float s = pursuer ? -sign : sign;
    const float spread = max(t, 0.f);
    const float lead = pass == intercept ? 0.f : 1.f;
    float z = pursuer ? (-2.f - lead * 55.f) : (-28.f - 56.f * lead);
    float x = pursuer ? (42.f - 11.f * lead) : (9.f + 6.f * lead);
    float y = pursuer ? 33.f : 34.f;
    // The final pair trade fire at different heights over the carrier.
    if (pass == 4 && id >= 2)
        y += 11.f;
    const float slope = pursuer ? -15.f : 14.f;
    vec3 out{sign * x + s * ((37.f + pass * 3.2f) * t - slot * 17.f),
             y + slot * 3.f + (2.f + slot) * sinf(2.6f * t + pass + id) +
                 (pursuer ? 9.f : 4.f) * spread * spread,
             z + slope * t + slot * (pursuer ? 12.f : -11.f)};
    if (destroyed(pass, id)) {
        const float u = max(0.f, age - strike(pass, id));
        // Continue outboard even while tumbling beneath the fight.
        out.y -= (pursuer ? 20.f : 17.f) * u * u;
        out.x += s * 12.f * u * u;
        out.z += 14.f * u * u;
    }
    return out;
}
inline float scale(int pass, int id, float age) {
    float end = destroyed(pass, id) ? strike(pass, id) + 1.81f : 4.35f + .18f * (id / 2);
    return ease(age / .35f) * ease((end - age) / .64f) *
           (pass == intercept && !id ? 1.69f : (id & 1) ? 1.15f : .96f);
}
inline vec3 velocity(int pass, int id, float age, float sign) {
    return wind + (offset(pass, id, age + .006f, sign) - offset(pass, id, age - .006f, sign)) / .012f;
}
inline float roll(int pass, int id, float age, float sign) {
    float t = age - strike(pass, id);
    float bank = ((id & 1) ? -1.f : 1.f) * .64f * sinf(2.2f * t + .7f * id);
    if (destroyed(pass, id))
        bank += max(t, 0.f) * (id ? -5.3f : 4.9f);
    return sign * bank;
}
inline bool ferry(const Section &s) {
    // Station five is a sling on this flight. It never makes a Wing
    // itself, so this cannot select one of the ordinary fracture pieces.
    return s.kind == Section::Wing && s.owner == 5;
}
} // namespace airbattle
