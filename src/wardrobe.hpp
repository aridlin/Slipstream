#pragma once
#include <array>
#include <cmath>

struct Wardrobe {
    struct Pattern { const char *name; int flight; };
    static constexpr std::array<Pattern,4> patterns{{
        {"SOVA", 0}, {"COURIER", 5}, {"STATIC", 15}, {"AFTERIMAGE", 30}
    }};
    static constexpr int count = int(patterns.size());
    static bool earned(int pattern, int completed) {
        return pattern == 0 || (pattern > 0 && pattern < count && completed >= patterns[pattern].flight);
    }
    bool open = false, airborne = false, saveError = false;
    int preview = 0, worn = 0, best = 0, award = 0;
    float angle = 2.56f, target = 2.56f, clock = 0;
    void enter(int selected, int completed) {
        *this = Wardrobe{};
        open = true;
        best = completed;
        worn = preview = earned(selected, best) ? selected : 0;
    }
    void advance(float sec, bool still) {
        if (!open) return;
        angle = still ? target : angle + (target - angle) * (1.f - std::exp(-13.f * sec));
        if (!still) clock += sec;
    }
};
