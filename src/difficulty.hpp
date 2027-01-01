#pragma once
#include <algorithm>

// Player-selected assists and challenge are independent of the route's
// generated difficulty. A standard run retains the original tuning.
struct FlightRules {
    // IDs are saved in player profiles. Keep existing presets in their original order.
    enum Preset { Assist, Standard, Expert, Custom, Peaceful };
    static constexpr const char *names[]{"ASSIST", "STANDARD", "EXPERT", "CUSTOM", "PEACEFUL"};
    int coyoteMs = 105, reachPct = 100, enemiesPct = 100, damagePct = 100, rewinds = 2;
    int airControlPct = 100, bufferMs = 145, attackPct = 100, immunityMs = 1100, timeSlipPct = 100;

    // Distinct from a custom run with the enemy density slider at zero.
    bool peaceful = false;

    static constexpr FlightRules preset(Preset p) {
        if (p == Peaceful) {
            FlightRules r;
            r.peaceful = true;
            r.enemiesPct = 0;
            return r;
        }
        if (p == Assist)
            return {180, 135, 65, 150, 4, 135, 210, 135, 1650, 150};
        if (p == Expert)
            return {55, 85, 150, 75, 1, 80, 85, 80, 700, 75};
        return {};
    }
    constexpr bool operator==(const FlightRules &) const = default;
    constexpr Preset mode() const {
        if (peaceful)
            return Peaceful;
        return *this == preset(Standard) ? Standard : *this == preset(Assist) ? Assist :
               *this == preset(Expert) ? Expert : Custom;
    }
    constexpr void clamp() {
        coyoteMs = std::clamp(coyoteMs, 0, 300);
        reachPct = std::clamp(reachPct, 75, 175);
        enemiesPct = std::clamp(enemiesPct, 0, 200);
        damagePct = std::clamp(damagePct, 50, 200);
        rewinds = std::clamp(rewinds, 0, 5);
        airControlPct = std::clamp(airControlPct, 50, 200);
        bufferMs = std::clamp(bufferMs, 0, 300);
        attackPct = std::clamp(attackPct, 50, 200);
        immunityMs = std::clamp(immunityMs, 0, 3000);
        timeSlipPct = std::clamp(timeSlipPct, 50, 200);
    }
    constexpr float reach(float distance) const { return distance * (reachPct / 100.f); }

    // Keep fractional damage on the target. Even a single-point rivet can
    // be tuned without losing every fraction or rolling a random crit.
    constexpr int gunDamage(int base, int &fraction) const {
        int scaled = base * damagePct + fraction;
        fraction = scaled % 100;
        return scaled / 100;
    }
};
