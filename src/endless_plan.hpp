#pragma once
#include "difficulty.hpp"
#include <array>
#include <istream>
#include <ostream>
#include <string>

// Only the custom launch button uses this plan. A zero value always gives
// the standard convoy behaviour. Persist the plan separately from FlightRules.
struct EndlessPlan {
    enum Field { Seed, Sky, Turns, Gaps, Motion, Supplies, Difficulty, Weapon, Rig, Waves, Rewinds, View, Count };
    static constexpr int pageSize = 6;
    static constexpr int choices[Count] = {10000, 8, 4, 3, 3, 4, 5, 6, 4, 4, 5, 3};
    std::array<int, Count> values{};
    bool operator==(const EndlessPlan &) const = default;
    int operator[](Field field) const { return values[field]; }
    std::string seedLabel() const { return std::to_string(10000 + values[Seed]).substr(1); }
    void turn(Field field, int change) {
        const int n = choices[field];
        values[field] = (values[field] + n + change % n) % n;
    }
    void write(std::ostream &out) const {
        for (int i : values) out << ' ' << i;
    }
    void read(std::istream &in) {
        EndlessPlan p;
        for (int i = 0; i < Count; ++i) {
            int &v = p.values[i];
            if (!(in >> v) || v < 0 || v >= choices[i]) return;
        }
        *this = p;
    }
    FlightRules rules(FlightRules profile) const {
        constexpr FlightRules::Preset presets[]{FlightRules::Standard, FlightRules::Assist,
            FlightRules::Standard, FlightRules::Expert, FlightRules::Peaceful};
        return values[Difficulty] ? FlightRules::preset(presets[values[Difficulty]]) : profile;
    }
    int supplyInterval() const {
        constexpr int options[]{7, 4, 12, 0};
        return options[values[Supplies]];
    }
    int lives() const {
        constexpr int options[]{0, 1, 3, 5, 0};
        return options[values[Rewinds]];
    }
    bool unlimited() const { return values[Rewinds] == 4; }
    int waveLevel(int tier) const {
        switch (values[Waves]) {
        case 1: return 0;            // Introductory enemies only.
        case 2: return tier + 6;     // Late waves at launch.
        default: return tier;
        }
    }
};
