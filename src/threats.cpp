#include "threats.hpp"
#include "render.hpp"
#include <cstring>
#include <stdexcept>

INCLUDE_ASSET(threatData, "threats.bin");
namespace {
// The order matches tooling/threats.py. Hull variants flash on hit, and
// boarding stripes change from paper to signal orange under the rider.
enum Part { Quad, Blade, Charge, Rack, Wing, Pusher, WingMark, Rocket, RocketMark, Burn, Count };
struct ThreatMeshes {
    Mesh normal[Count], alternate[Count];

    ThreatMeshes() {
        static_assert(sizeof(Vertex) == 36);
        const auto *ptr = threatData;
        std::vector<Vertex> tint;
        for (int i = 0; i < Count; ++i) {
            uint32_t n = 0;
            if (threatData_end - ptr < 4)
                throw std::runtime_error("Missing threat mesh");
            std::memcpy(&n, ptr, 4);
            ptr += 4;
            if (!n || n % 3 || n > 100000 || size_t(threatData_end - ptr) < n * sizeof(Vertex))
                throw std::runtime_error("Invalid threat mesh");
            normal[i].upload(ptr, n);
            tint.resize(n);
            std::memcpy(tint.data(), ptr, n * sizeof(Vertex));
            ptr += n * sizeof(Vertex);
            for (auto &v : tint)
                v.ink = i == WingMark || i == RocketMark ? vec3{2, 3, 0} : vec3{3, 5, .06f};
            alternate[i].upload(tint.data(), n);
        }
        if (ptr != threatData_end)
            throw std::runtime_error("Wrong threat mesh count");
    }
};
} // namespace

void drawThreat(Renderer &r, const Enemy &e, float t, bool ridden) {
    static ThreatMeshes models;
    const auto base = T(e.pos) * Y(e.yaw) * X(e.pitch) * Z(e.bank);
    Mesh *mesh = !ridden && e.hit > .038f ? models.alternate : models.normal;
    Mesh *paint = ridden ? models.alternate : models.normal;
    if (e.kind == Kite) {
        r.draw(mesh[Wing], base);
        r.draw(paint[WingMark], base);
        r.draw(mesh[Pusher], base * T({0, .037f, 1.971f}) * Z(t * (ridden ? 134.f : 92.f)));
    } else if (e.kind == Dart) {
        r.draw(mesh[Rocket], base);
        r.draw(paint[RocketMark], base);
        float length = (ridden ? 1.84f : 1.04f) + .22f * sinf(t * 73.f) + .16f * sinf(t * 51.f);
        r.draw(mesh[Burn], glm::scale(base * T({0, 0, 2.117f}), {1, 1, length}));
    } else {
        auto quad = [&](const mat4 &frame, float spin) {
            r.draw(mesh[Quad], frame);
            for (float x : {-1.f, 1.f})
                for (float z : {-1.f, 1.f}) {
                    float phase = spin * x * z + .24f * z + .63f * x;
                    r.draw(mesh[Blade], frame * T({x * .541f, .16654f, z * .56286f}) * Y(phase));
                }
        };
        if (e.kind == Hornet) {
            quad(base, t * 139.f);
            r.draw(mesh[Charge], base);
        } else {
            auto carrier = glm::scale(base, vec3(1.59f));
            quad(carrier, t * 103.f);
            r.draw(mesh[Rack], carrier);
            const float launch = ease((2.13f - e.remaining()) / .28f);
            for (float s : {-1.f, 1.f}) {
                mat4 arm =
                    base * T({s * (.848f + .25f * launch), -.566f - .2f * launch, 0}) * Z(s * launch * .21f);
                auto child = glm::scale(arm, vec3(.78f + .14f * launch));
                quad(child, t * 89.f + 4.5f * launch + s);
                r.draw(mesh[Charge], child);
            }
        }
    }
}
