#pragma once
#include "flight.hpp"

namespace formation {
// Per-leg turn and rise scores, stretched across the actual route length.
// The seed still supplies the aircraft, spacing jitter, mirror and motion.
// A fork is a high sling and a low spring/taxi at the same station. They
// share a flight clock, so they cannot drift together and block one another.
struct Score {
    const char *turns, *rises;
    unsigned forks;
    int extra;
};
constexpr Score routes[] = {
    {".........", ".........", 0, 0}, // Dawn Post uses the training seed verbatim
    {"..><.<>..", "vv.^^.vv.", 0, 0},
    {">>>..<<<<", "^^^..vvvv", 1, 0},
    {"<<<>>>.<<", "^^^^.^^^.", 0, 1},
    {">><<.>><<", "vvvv.vvvv", 0, 0},
    {">>>><<<<<", "vvv.^^^^^", 1, 0},
    {".........", "^^^^^^^^^", 0, 2},
    {"><><.><><", "^vv^^vv^^", 1, 1},
    {"<<<<<<..>", "vvvvvv.^^", 0, 2},
    {">>>.>>>.>", "^^.^^.^^.", 1, 3},
    {">><<<<>>>", "vvvv^^^^v", 0, 1},
    {"..>>>.<<<", ".vvv..^^^", 1, 0},
    {"<<<...>>>", "vvvvvvvvv", 0, 2},
    {">....<<<<", "^^^vvvvvv", 1, 1},
    {"<<>>>>><<", "..^^^vvvv", 3, 3},
    {">>>>>>>>.", "...vvv^^^", 0, 2},
    {">.<.>.<.>", "^^^^^^^^^", 1, 3},
    {"<<...>...", "^^^^.vvvv", 3, 3},
    {"<>>>>..<<", "vvvvv^^^^", 1, 2},
    {"..<<<>>>.", "^^.vv.^^.", 3, 4},
    {"...>.....", "vvvvvvv..", 0, 3},
    {"<<<>>>><<", "vv.^^.vv.", 1, 2},
    {">>>>>><<<", ".^^.vvvvv", 2, 3},
    {"<><<<>><>", "vvvvvvvvv", 1, 1},
    {">>>>.<<<<", "^^^^^vvvv", 3, 4},
    {">>><<<>>>", "^^vv^^vv^", 0, 2},
    {"<<<<<....", "vv..vv..v", 3, 3},
    {">>>...>>>", "^^^^^^vvv", 2, 4},
    {"><><><><>", "^vv^vv^vv", 3, 4},
    {">>><<<<..", "^^^^^^^^^", 3, 5},
};
static_assert(std::size(routes) == stages);

inline int rowEnd(const std::vector<Craft> &ships, int id) {
    return id + 1 < int(ships.size()) && ships[id + 1].base.z == ships[id].base.z ? id + 1 : id;
}

inline void arrange(Game &g, int stage) {
    if (stage <= 1 || stage > stages)
        return;
    auto &ships = g.fleet;
    auto score = routes[stage - 1];
    // Extend sections before the carrier, never between the training wing and sling.
    for (int i = 0; i < score.extra; ++i) {
        Craft d = ships[i + 1];
        d.phase += 2.45f;
        d.freq *= .94f;
        ships.insert(ships.end() - 1, d);
    }
    const int count = int(ships.size());
    const float sign = g.seed & 256 ? -1.f : 1.f;
    float x = 0, y = 0, z = 0;
    for (int i = 1; i < count; ++i) {
        auto &d = ships[i];
        const auto &prev = ships[i-1];
        int beat = (i - 1) * 9 / (count - 1);
        char turn = score.turns[beat], pitch = score.rises[beat];
        const bool fork = (i == 5 && (score.forks & 1)) || (i == 9 && (score.forks & 2));
        const bool merge = (i == 6 && (score.forks & 1)) || (i == 10 && (score.forks & 2));
        const float noise = d.phase / 6.28318f - .5f;
        const float dir = turn == '>' ? 1.f : turn == '<' ? -1.f : 0.f;
        float dx = dir * (5.55f + .66f * g.difficulty) + noise * 2.6f;
        float dy = pitch == '^' ? 1.03f : pitch == 'v' ? -3.4f : -.48f;
        float gap = 12.7f + 1.45f * g.difficulty + noise * 3.f;
        if (i % 4 == 2 && !merge) {
            gap += 3.f + 2.67f * g.difficulty;
            dx *= .72f;
            dy = min(dy, -.85f);
        }
        if (d.climb) {
            dy = (d.climb == 2 ? 4.55f : 5.38f) + .27f * g.difficulty;
            gap = 12.2f + .88f * g.difficulty;
            dx *= .75f;
        } else if (fork || merge) {
            dx = 0;
            dy = -.72f;
            gap = 13.45f;
            d.side *= .46f;
            d.heave *= .55f;
            if (fork) d.style = 4;
            if (merge && stage == 20) {
                // Both lightning shortcuts end on a wide, unobstructed wing.
                d.style = 3;
                d.surge *= .55f;
            }
        } else if (i == 1) {
            gap = 11.2f + g.difficulty;
            dx *= .5f;
        } else if (prev.climb && pitch != '^')
            dy -= 1.06f;
        if (i + 1 == count) {
            dx *= .55f;
            dy = min(dy, -.4f);
        }
        // Late flights break out of the spine. Switch across the convoy
        // in pairs, with shorter fore-aft gaps on the hard lateral cuts.
        // Leave the raised rails, fork approaches and bay entrance clear.
        if (stage >= 12 && i >= 3 && i + 1 < count && !fork && !merge && !d.climb) {
            int phase = (i + stage) % 6;
            bool cut = phase < 2 || (stage >= 19 && phase >= 4);
            if (cut) {
                float width = stage >= 24 ? 15.4f : stage >= 19 ? 13.f : 10.4f;
                float bend = (stage % 3 == 0 ? (i & 1) : phase < 2) ? 1.f : -1.f;
                dx = bend * (width + noise * 1.8f);
                gap = max(9.4f, gap * .64f);
                dy = min(dy, -1.32f);
                d.side *= .56f;
            }
        }
        // The fourth aircraft banks away from the raised sling. Players
        // can take the near wingtip, or commit a burst for a centre landing.
        // On longer stages, the far turn sends them back across the route.
        if (stage >= 18 && stage % 4 != 1 && i + 1 < count && (i == 4 || i == 12) && !d.climb) {
            d.style = 3;
            float side = (stage & 2) ? 1.f : -1.f;
            dx = (i == 4 ? side : -side) * (16.6f + g.difficulty * .9f + noise);
            dy = -3.3f;
            gap = 9.35f;
            d.side *= .42f;
            d.heave *= .67f;
        }
        if (stage == 20 && (i == 4 || i == 8)) {
            d.style = 3;
            d.side *= .46f;
        }
        x += sign * dx;
        y += dy + noise * .46f;
        z -= (prev.compact() ? 2.45f : 10.45f) + (d.compact() ? 2.4f : 10.4f) + gap;
        d.base = {x, y, z};
    }
    for (int i : {9, 5}) {
        if (!(score.forks & (i == 5 ? 1 : 2))) continue;
        auto &low = ships[i];
        Craft high = low;
        float separation = sign * (i == 5 ? 6.25f : -6.25f);
        low.base.x += separation;
        high.base.x -= separation;
        high.base.y += 5.46f;
        high.style = -1;
        high.climb = 2;
        // The tenth flight sheds the elevated load. The low lane and the
        // merge keep their normal spacing, motion and mission placement.
        high.breakaway = stage == 10 && i == 5;
        ships.insert(ships.begin() + i, high);
    }
    // Refresh spawn, finish distance and panel placement after every insertion.
    g.retry();
}
} // namespace formation
