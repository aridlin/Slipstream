// Inspect the procedural surfaces before upload. A mirror operation once
// placed both halves of the chin (and six vane panels) on identical faces.
#include "suit.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <set>

namespace {
void inspect(Suit &suit) {
    using Position = std::array<float, 3>;
    using Face = std::array<Position, 3>;
    std::set<Face> faces;
    const auto &mesh = suit.triangles;
    assert(!mesh.empty() && mesh.size() % 3 == 0);
    for (size_t i = 0; i < mesh.size(); i += 3) {
        Face face;
        for (size_t j = 0; j < 3; ++j) {
            const Vertex &v = mesh[i + j];
            for (int k = 0; k < 3; ++k) {
                assert(std::isfinite(v.p[k]) && std::isfinite(v.n[k]) && std::isfinite(v.ink[k]));
                face[j][k] = v.p[k];
            }
        }
        // The last ring of a loft can close to one point.
        std::sort(face.begin(), face.end());
        if (face[0] == face[1] || face[1] == face[2]) continue;
        const bool unique = faces.insert(face).second;
        if (!unique) throw std::runtime_error("Coincident faces in suit " + std::to_string(suit.design));
    }
    suit.triangles.clear();
}
}
int main() {
    Suit suit;
    Renderer r;
    sova::Pose pose;
    pose.chest = {.02f, .51f, -.06f};
    pose.across = right;
    for (int id = 0; id <= 3; ++id) {
        r.suitDesign = id;
        r.avatar = Avatar::Sova;
        suit.dress(r);
        assert(suit.design == id);
        suit.flightRig(pose, 1);
        inspect(suit);
        for (float side : {-1.f, 1.f}) {
            suit.glove({{}, side * right, up, forward}, .14f, .8f, side);
            inspect(suit);
            suit.sleeve({side * .2f,.5f,0}, {side * .4f,.3f,-.2f}, {side * .5f,.2f,-.45f}, side);
            inspect(suit);
            suit.airfoil(pose.chest, {side*.8f,.45f,0}, pose.hips,
                         {side*.3f,-.82f,.02f}, -forward, 1, .6f, side, true);
            inspect(suit);
        }
        r.avatar = Avatar::Peregrine;
        suit.dress(r);
        assert(suit.design == Suit::Sova);
    }
    puts("All four suit prints have finite vertices and no duplicate panel faces");
}
