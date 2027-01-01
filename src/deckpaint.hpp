#pragma once
#include "flight.hpp"
#include <initializer_list>

// Paint belongs to the skin. Subdivide the planar face once, at mesh creation,
// instead of stacking nearly coincident sheets. The first outline is the deck
// boundary. Later stencils take priority, including at crossed strokes.
class DeckPaint {
    struct Edge {
        vec2 a, b;
        size_t layer;
        float z(float x) const {
            return std::lerp(a.y, b.y, (x - a.x) / (b.x - a.x));
        }
    };
    std::vector<Edge> edges;
    std::vector<vec3> tones;

  public:
    void panel(std::initializer_list<vec2> points, vec3 tone) {
        vec2 a = *(points.end() - 1);
        for (auto b : points) {
            if (a.x != b.x)
                edges.push_back(a.x < b.x ? Edge{a, b, tones.size()} : Edge{b, a, tones.size()});
            a = b;
        }
        tones.push_back(tone);
    }
    void stripe(float x, float z, float w, float h, vec3 tone) {
        panel({{x, z}, {x + w, z}, {x + w, z + h}, {x, z + h}}, tone);
    }
    void deck(float w, float d, float bevel, vec3 tone) {
        float a = w - bevel, b = d - bevel;
        panel({{-a, -d}, {a, -d}, {w, -b}, {w, b}, {a, d}, {-a, d}, {-w, b}, {-w, -b}}, tone);
    }
    template <class Builder, class Project> void bake(Builder &mesh, Project point) const {
        // Split at vertices and edge crossings. Between cuts the front-to-back
        // order of edges cannot change, so each painted span is a trapezoid.
        std::vector<float> cuts;
        for (auto &a : edges) {
            cuts.push_back(a.a.x);
            cuts.push_back(a.b.x);
            for (auto &b : edges) {
                if (b.layer >= a.layer)
                    break;
                float l = max(a.a.x, b.a.x), r = min(a.b.x, b.b.x);
                if (r <= l)
                    continue;
                float u = a.z(l) - b.z(l), v = a.z(r) - b.z(r);
                if (u * v < 0)
                    cuts.push_back(std::lerp(l, r, u / (u - v)));
            }
        }
        std::sort(cuts.begin(), cuts.end());
        // Merge neighbouring strips sharing both edges. This keeps small
        // details from subdividing unrelated surfaces across the whole wing.
        struct Tile {
            float l, r;
            const Edge *from, *to;
            size_t layer;
        };
        std::vector<Tile> tiles;
        std::vector<const Edge *> hits;
        std::vector<bool> inside(tones.size());
        for (size_t i = 1; i < cuts.size(); ++i) {
            float l = cuts[i - 1], r = cuts[i], mid = (l + r) * .5f;
            if (mid <= l || mid >= r)
                continue;
            hits.clear();
            for (auto &e : edges)
                if (e.a.x < mid && mid < e.b.x)
                    hits.push_back(&e);
            std::sort(hits.begin(), hits.end(), [mid](auto a, auto b) { return a->z(mid) < b->z(mid); });
            std::fill(inside.begin(), inside.end(), false);
            for (size_t j = 1; j < hits.size(); ++j) {
                auto from = hits[j - 1], to = hits[j];
                inside[from->layer].flip();
                if (!inside[0] || from->z(mid) == to->z(mid))
                    continue;
                size_t layer = tones.size() - 1;
                while (!inside[layer])
                    --layer;
                auto last = std::find_if(tiles.rbegin(), tiles.rend(), [&](auto &t) {
                    return t.r == l && t.from == from && t.to == to && t.layer == layer;
                });
                if (last == tiles.rend())
                    tiles.push_back({l, r, from, to, layer});
                else
                    last->r = r;
            }
        }
        for (auto [l, r, from, to, layer] : tiles) {
            auto a = point(l, from->z(l)), b = point(r, from->z(r));
            auto c = point(r, to->z(r)), d = point(l, to->z(l));
            mesh.tri(a, b, c, tones[layer]);
            mesh.tri(a, c, d, tones[layer]);
        }
    }
};
