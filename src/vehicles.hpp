#pragma once
#include "flight.hpp"

struct Renderer;
void drawJetTrim(Renderer &renderer, const Craft &craft, vec3 feet);
void drawVehicle(Renderer &renderer, const Craft &craft, float time);

namespace vehicles {
// The section keys control both the airfoil loft and walkable planform.
struct Station {
    float x, leading, trailing, y, depth;
};
inline constexpr Station stations[] = {{0, -13.6f, 12.35f, 0, 1.86f},
                                       {2.35f, -11.2f, 11.25f, 0, 1.50f},
                                       {4.85f, -8.0f, 7.05f, -.34f, 1.13f},
                                       {8.5f, -3.2f, 7.05f, -.64f, .67f},
                                       {14.f, 4.f, 9.25f, -.85f, .29f}};
inline Station sample(float x) {
    for (unsigned i = 1; i < std::size(stations); ++i) {
        auto a = stations[i - 1], b = stations[i];
        if (x <= b.x) {
            float u = (x - a.x) / (b.x - a.x);
            return {x, std::lerp(a.leading, b.leading, u), std::lerp(a.trailing, b.trailing, u),
                    std::lerp(a.y, b.y, u), std::lerp(a.depth, b.depth, u)};
        }
    }
    return stations[std::size(stations) - 1];
}
} // namespace vehicles

inline Column vehicleProfile(int style, float x, float z) {
    Column c;
    x = abs(x);
    if (style == 6) {
        if (x <= 3.30f && abs(z) <= 3.90f && x + abs(z) <= 6.86f)
            c.add(-4.83f,0);
        else if (x < 2.71f*(1.f-sat((abs(z)-4.f)*.25f)))
            c.add(-4.52f,-1.02f,false);
    } else if (style == 4) {
        if (x <= 3.3f && abs(z) <= 3.9f && x + abs(z) <= 6.86f)
            c.add(-2.51f, 0);
        if (x > 3.3f && x < 5.95f && abs(abs(z) - 2.68f) < .46f)
            c.add(-1.37f, -.79f, false);
    } else if (style == 3 && x <= 14.f) {
        auto s = vehicles::sample(x);
        if (z >= s.leading && z <= s.trailing)
            c.add(s.y - s.depth, s.y);
        float dx = x - 4.85f;
        if (abs(dx) < 1.17f && z >= -6.3f && z <= 9.23f) {
            float r = 1.17f - .16f * sat((z - 6.6f) / 2.63f);
            if (abs(dx) < r) {
                float half = sqrtf(r * r - dx * dx);
                c.add(-1.99f - half, -1.99f + half, false);
            }
        }
    }
    return c;
}
