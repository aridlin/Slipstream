// Two passing engines and short cannon bursts leave the player's weapon,
// damage and threat slots untouched. Their recordings come from the flight,
// weapon and fracture banks. Choose by range, not by submission order.
struct BattleAudio {
    Engine jets[2];
    std::array<Hit, 7> reports{};
    std::array<float, 5> last{};
    unsigned head = 0;
    bool live = false;
    void track(const Game &g) {
        using namespace airbattle;
        if (!enabled(g) || g.shop) {
            if (live)
                *this = {};
            return;
        }
        live = true;
        float gain[2]{}, pan[2]{}, ratio[2]{};
        for (int pass = 0; pass < int(g.sorties.size()); ++pass) {
            const float age = g.sorties[pass];
            float previous = last[pass];
            last[pass] = age;
            if (age <= 0 || age >= duration)
                continue;
            const float sign = side(g, pass);
            vec3 center = anchor(g, pass);
            for (int j = 0; j < count(pass); ++j) {
                vec3 p = center + offset(pass, j, age, sign), v = p - g.p;
                float d = max(1.f, glm::length(v));
                int team = j & 1;
                float level = .37f * min(1.f, airbattle::scale(pass, j, age)) * ease((139 - d) / 88) /
                              (1.f + .023f * d);
                if (level <= gain[team])
                    continue;
                float radial = glm::dot(v / d, velocity(pass, j, age, sign) - wind - g.velocity - g.carry);
                gain[team] = level;
                pan[team] = bearing(g, p);
                ratio[team] = (team ? 1.21f : .91f) * 343.f / (343.f + clamp(radial, -95.f, 95.f));
            }
            // Never replay a whole salvo when the menu closes or a rewind
            // jumps directly into the middle of a pass.
            if (previous >= age || age - previous > .19f)
                continue;
            auto emit = [&](int id, float at, const Clip &clip, float volume, float speed) {
                if (at <= previous || at > age)
                    return;
                vec3 p = center + offset(pass, id, at, sign);
                float distance = glm::distance(g.p, p);
                float level = volume * ease((131.f - distance) / 65.f) / (1.f + distance * .019f);
                if (level > .001f)
                    reports[head++ % reports.size()] = {&clip, 0, increment * speed, level, bearing(g, p),
                                                        int(rate * distance / 343.f)};
            };
            for (int victim : {0, 3}) {
                if (victim && pass != 4)
                    break;
                float at = strike(pass, victim);
                for (int k = 0; k < 5; ++k)
                    emit(victim ? 2 : 1, at - fireLead - .054f * k, *rounds[(pass + k) % 3], .19f,
                         .72f + .046f * k);
                if (pass) {
                    emit(victim, at, pass == intercept ? b_shear : w_blast, .36f, .74f + .061f * pass);
                    emit(victim, at + .082f, pass == intercept ? b_scatter : w_roll, .23f, 1.23f - .07f * pass);
                }
            }
        }
        for (int i = 0; i < 2; ++i)
            jets[i].play(i ? a_plume : a_turbine, gain[i], pan[i], gain[i] ? ratio[i] : 1.f, i + 6);
    }
    void mix(float &l, float &r) {
        if (!live)
            return;
        for (auto &jet : jets)
            jet.mix(l, r);
        for (auto &shot : reports)
            shot.mix(l, r);
    }
};
