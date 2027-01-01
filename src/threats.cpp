#include "packed.hpp"
#include "threats.hpp"
#include "airbattle.hpp"
#include "render.hpp"
#include "itemgeometry.hpp"
#include <cstring>
#include <stdexcept>

MESH_DATA(threatData, "threats.xz");
namespace {
// The order matches tooling/threats.py. Hull variants flash on hit, and
// boarding stripes change from paper to signal orange under the rider.
enum Part { Quad, Blade, Charge, Rack, Wing, Pusher, WingMark, Rocket, RocketMark, Burn, Count };

// Bolt-on field dressing for the original quadcopter. The harness and the
// buckled pack stay on the carcass when the propellers break away.
Mesh fieldKit() {
    std::vector<Vertex> vertices;
    auto quad = [&](vec3 a, vec3 b, vec3 c, vec3 d, float ink) {
        vec3 n = glm::normalize(glm::cross(b - a, c - a));
        for (auto p : {a, b, c, a, c, d})
            vertices.push_back({p, n, {ink, 4, .22f}});
    };
    using Ring = std::array<vec3, 8>;
    auto join = [&](Ring a, Ring b, float ink) {
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            quad(a[i], a[j], b[j], b[i], ink);
        }
    };
    // Worn shrink-wrap, a pair of cloth straps and chipped borders.
    auto pack = [](float z, float offset) {
        float w = .144f + offset, h = .102f + offset, bevel = .024f;
        Ring ring = {vec3{-w + bevel, -h, z}, {w - bevel, -h, z}, {w, -h + bevel, z}, {w, h - bevel, z},
                     {w - bevel, h, z},       {-w + bevel, h, z}, {-w, h - bevel, z}, {-w, -h + bevel, z}};
        for (auto &p : ring)
            p.y += .248f;
        return ring;
    };
    Ring last = pack(-.276f, -.017f);
    auto slice = [&](float z, float t, float ink) {
        Ring next = pack(z, t);
        join(last, next, ink);
        last = next;
    };
    for (float side : {-1.f, 1.f}) {
        Ring edge = pack(.276f * side, -.017f);
        quad(edge[0], edge[1], edge[4], edge[5], .16f);
        quad(edge[1], edge[2], edge[3], edge[4], .34f);
        quad(edge[5], edge[6], edge[7], edge[0], .72f);
    }
    slice(-.264f, 0, 1.42f);
    slice(-.235f, 0, .12f);
    slice(-.22f, 0, 2.95f);
    for (float z : {-.126f, .136f}) {
        slice(z - .035f, 0, 1.28f);
        slice(z - .034f, .009f, 0);
        slice(z - .024f, .009f, 2.35f);
        slice(z + .024f, .009f, .17f);
        slice(z + .034f, .009f, 2.35f);
        slice(z + .035f, 0, 0);
    }
    slice(.236f, 0, 1.28f);
    slice(.26f, 0, .18f);
    slice(.276f, -.017f, .68f);
    for (int j = 0; j < 4; j++) {
        float z = j * .033f - .059f;
        quad({-.092f, .351f, z}, {.045f, .351f, z - .015f}, {.021f, .351f, z + .003f},
             {-.087f, .351f, z + .021f}, j == 3 ? .1f : 3.f);
    }
    // Sweep each continuous loop separately. Splitting the light and
    // dark bands along the curve avoids intersecting cylinders at bends.
    auto loop = [&](vec3 a, vec3 b, vec3 c, vec3 d, vec3 axis, float width, float ink) {
        Ring prev{};
        for (int i = 0; i <= 20; i++) {
            float t = i * .05f, s = 1 - t;
            vec3 p = a * s * s * s + 3.f * t * s * (s * b + t * c) + d * t * t * t;
            vec3 tangent = glm::normalize((b - a) * s * s + 2.f * (c - b) * s * t + (d - c) * t * t);
            vec3 u = glm::normalize(glm::cross(tangent, axis)), v = glm::cross(u, tangent);
            Ring here;
            bool wrap = i >= 8 && i < 12;
            for (int j = 0; j < 8; j++) {
                float angle = .78539816f * j;
                here[j] = p + width * (wrap ? 1.18f : 1.f) * (u * cosf(angle) + v * sinf(angle));
            }
            if (i)
                join(prev, here, wrap ? (i == 10 ? .18f : 3.f) : ink);
            prev = here;
        }
    };
    for (float s : {-1.f, 1.f}) {
        loop({.08f * s, .217f, .218f}, {.37f * s, .26f, .2f}, {.31f * s, .036f, .02f},
             {.036f * s, .08f, -.01f}, {0, 0, 1}, .015f, s == 1 ? 2.45f : .35f);
        loop({.091f * s, .05f, -.28f}, {.211f * s, -.369f, -.29f}, {.198f * s, -.369f, .29f},
             {.08f * s, .064f, .25f}, {1, 0, 0}, .022f, .26f);
    }
    loop({.037f, .267f, .24f}, {.061f, .535f, .614f}, {.013f, .164f, .674f}, {-.06f, .112f, .35f}, {1, 0, 0},
         .018f, 2.22f);
    // The braided sleeve stands out against the pale sky when the
    // player is hanging underneath. Stagger the tape around the arms.
    loop({.02f, .107f, .278f}, {.314f, .16f, .566f}, {.333f, -.21f, .377f}, {.045f, .004f, .17f}, {0, 0, 1},
         .015f, 1.66f);
    for (float side : {-1.f, 1.f})
        for (float end : {-1.f, 1.f}) {
            auto arm = [=](float along, float w) {
                Ring a;
                for (int j = 0; j < 8; ++j) {
                    float angle = .78539816f * j;
                    a[j] = vec3(side * (along + cosf(angle) * w), .075f + .061f * sinf(angle),
                                end * (along + .062f - cosf(angle) * w));
                }
                return a;
            };
            float f = .29f + .021f * side * end;
            join(arm(f, .049f), arm(f + .014f, .051f), 3);
            join(arm(f + .014f, .051f), arm(f + .043f, .051f), .08f);
            join(arm(f + .043f, .051f), arm(f + .049f, .048f), 1.85f);
        }
    Mesh mesh;
    mesh.upload(vertices.data(), int(vertices.size()));
    return mesh;
}

struct ThreatMeshes {
    Mesh kit = fieldKit();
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
            tint.resize(n);
            std::memcpy(tint.data(), ptr, n * sizeof(Vertex));
            ptr += n * sizeof(Vertex);
            if (i == Quad) {
                // Dark graphite in place of the glossy white shell and
                // short motor feet instead of the long civilian skids.
                for (auto &v : tint) {
                    if (abs(v.p.x) > .45f && v.p.y < 0)
                        v.p.y *= .19f;
                    if (v.ink.x > 2.65f && abs(v.p.x) < .45f)
                        v.ink = {.53f, 5, .44f};
                }
            }
            normal[i].upload(tint.data(), n);
            for (auto &v : tint)
                v.ink = i == WingMark || i == RocketMark ? vec3{2, 3, 0} : vec3{3, 5, .06f};
            alternate[i].upload(tint.data(), n);
        }
        if (ptr != threatData_end)
            throw std::runtime_error("Wrong threat mesh count");
    }
};
ThreatMeshes &threats() {
    static ThreatMeshes models;
    return models;
}
#include "gunship.inc"
#include "arrival.inc"
#include "raidmodels.inc"
#include "heavymodels.inc"
#include "coredeck.inc"
} // namespace

void drawLift(Renderer &r, const Game &g, float t) {
    const bool drive = g.flyingLift();
    if (!drive && ((!g.peerLive && !g.team.bridge) || g.team.other.role != Game::Team::Pilot))
        return;
    auto &art = gunship();
    const auto &s = drive ? g.team.seat : g.team.other;
    const auto pilot = drive ? g.p : g.peerPos;
    const mat4 frame = T(pilot) * mat4(s.rotation()) * T({0, 1.19f, 1.45f});
    const mat4 kit = glm::scale(frame, {s.side > 0 ? -1.f : 1.f, 1, 1});
    if (drive) {
        // The officer and the empty chair don't share the player's seat.
        r.draw(art.interior, kit);
    } else {
        r.rotorcraft(frame, t);
        r.draw(art.bay, kit);
        r.draw(art.lamps, kit);
    }
    const bool manned = drive ? g.team.other.role == Game::Team::Gunner && g.team.other.id == s.id
                              : g.onRail();
    if (!manned) {
        const mat4 cradle = kit * T({1.82f, -.02f, -.32f}) * Y(2.62f);
        r.draw(art.cannon, cradle);
        r.draw(art.barrels, cradle);
    }
}

void drawThreat(Renderer &r, const Enemy &e, float t, bool ridden, const Game &g) {
    auto &models = threats();
    const float scale = e.arrival > 0 ? max(.001f, ease((e.arrivalLength - e.arrival) / .23f)) : 1.f;
    const auto base = glm::scale(T(e.pos) * Y(e.yaw) * X(e.pitch) * Z(e.bank), vec3(scale));
    Mesh *mesh = !ridden && e.hit > .038f ? models.alternate : models.normal;
    Mesh *paint = ridden ? models.alternate : models.normal;
    if(e.kind==Cathedral) drawCoreDeck(r,g,e,base);
    if(e.kind>=Relay)drawHeavy(r,e,base,t);
    else if(e.kind>=Harrier)drawRaid(r,e,base,t);
    else if (e.kind == Gunship) {
        if (e.boarded)
            drawGunshipInterior(r, e, base, t);
        else
            drawGunship(r, e, base, t);
    } else if (e.kind == Kite) {
        r.draw(mesh[Wing], base);
        r.draw(paint[WingMark], base);
        r.draw(mesh[Pusher], base * T({0, .037f, 1.971f}) * Z(t * (ridden ? 134.f : 92.f)));
    } else if (e.kind == Dart) {
        r.draw(mesh[Rocket], base);
        r.draw(paint[RocketMark], base);
        if(ridden) drawHatch(r,g,base);
        if (e.mounted())
            return;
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
            auto fpv = glm::scale(base, vec3(.69f));
            quad(fpv, t * 139.f);
            r.draw(models.kit, fpv);
            r.draw(mesh[Charge], fpv);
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
                r.draw(models.kit, child);
                r.draw(mesh[Charge], child);
            }
        }
    }
}

// The same aircraft parts appear in live enemies, torn-off salvage and
// the small player projectile. Their size, motion and markers distinguish
// a rotating recovery core from an incoming attack.
void drawSalvage(Renderer &r, const Game &g) {
    for (const auto &e : g.foes)
        if (e.flyTime > 0)
            drawInterceptor(r, e, g.time);
    auto &mesh = threats().normal;
    const auto &rocket = g.rocket;
    const auto axes = glm::transpose(r.vp);
    vec3 right = glm::normalize(vec3(axes[0])), up = glm::normalize(vec3(axes[1]));
    auto quad = [&](vec3 a, vec3 b, vec3 c, vec3 d, float tone) {
        for (auto v : {a, b, c, a, c, d})
            r.strip.push_back({v, {0, 1, 0}, {tone, 3, 0}});
    };
    auto arc = [&](vec3 centre, float radius, float width, float angle, float span, float tone) {
        vec3 prev = cosf(angle) * right + sinf(angle) * up;
        for (int j = 1; j <= 10; ++j) {
            float a = angle + span * j / 10.f;
            vec3 next = cosf(a) * right + sinf(a) * up;
            quad(centre + prev * (radius - width), centre + prev * (radius + width),
                 centre + next * (radius + width), centre + next * (radius - width), tone);
            prev = next;
        }
    };
    if (rocket.active) {
        vec3 axis = g.rocketHeading;
        float yaw = atan2f(-axis.x, -axis.z), pitch = atan2f(axis.y, glm::length(vec2(axis.x, axis.z)));
        auto base = glm::scale(T(rocket.pos) * Y(yaw) * X(pitch) * Z(g.time * 33.f), {.33f, .33f, .196f});
        r.draw(mesh[Rocket], base);
        r.draw(mesh[RocketMark], base);
        r.draw(mesh[Burn],
               glm::scale(base * T({0, 0, 2.117f}), {1.27f, 1.27f, 9.f + 1.25f * sinf(g.time * 72.f)}));
        // Older points retain their actual location through the steering arc.
        // Taper and break up the exhaust as the pressure falls away.
        for (int j = 1; j < rocket.count; ++j) {
            float u = float(j) / rocket.path.size();
            vec3 a = rocket.path[j - 1], b = rocket.path[j];
            vec3 w = glm::cross(b - a, r.eye - a);
            w *= (.059f + .047f * u) * (1 - u * u) / max(.0001f, glm::length(w));
            quad(a - w, a + w, b + w * .79f, b - w * .79f, j < 3 ? 2 : j % 3 ? 3 : 1);
        }
    }
    for (const auto &part : g.parts) {
        if (part.age >= 3.f)
            continue;
        float age = part.age;
        float scale = 1 - ease((age - 2.6f) / .4f);
        mat4 pose = glm::scale(T(part.pos) * Y(2.94f * age) * X(-3.92f * age) * Z(.64f), vec3(scale));
        if (part.kind == Hornet) {
            auto remains = glm::scale(pose, vec3(.69f));
            r.draw(mesh[Quad], remains);
            r.draw(threats().kit, remains);
            r.draw(mesh[Blade], pose * T({.373f, .114f, .388f}) * Y(7.f * age));
        } else if (part.kind == Kite) {
            r.draw(mesh[Pusher], pose * Z(5.4f * age));
        } else if (part.kind == Dart) {
            r.draw(mesh[Rocket], glm::scale(pose, {.78f, .78f, .27f}));
        } else if (part.kind == Gunship) {
            r.draw(gunship().cannon, pose * T({0, 0, -.38f}));
            r.draw(gunship().barrels, pose * T({0, 0, -.38f}) * Z(9.f * age));
        } else {
            r.draw(mesh[Rack], pose);
        }
        r.draw(mesh[Charge], pose * T({0, .175f, 0}));
        // Open arcs stay visible when the part is edge-on, with a second
        // highlight on the inside as soon as the hand can reach it.
        bool near = g.recoverable(part);
        float radius = (.69f + .042f * sinf(9.f * age)) * scale;
        for (int j = 0; j < 3; ++j) {
            float a = age * 1.52f + 2.0943951f * j;
            arc(part.pos, radius, .043f * scale, a, 1.44f, 0);
            arc(part.pos, radius, .026f * scale, a, 1.44f, near ? 3 : 2);
            if (near)
                arc(part.pos, radius - .088f * scale, .016f * scale, a, .86f, 2);
        }
    }
    if (g.lootFX > 0) {
        float t = ease((.42f - g.lootFX) / .225f);
        const float side = g.leftReach() ? -1.f : 1.f;
        vec3 hand = g.p + mat3(Y(g.yaw) * X(g.pitch)) * vec3(.26f * side, -.21f, -.6f) +
                    vec3(0, g.eyeHeight(), 0);
        vec3 at = glm::mix(g.lootPoint, hand, t) + vec3(0, .27f * sinf(t * 3.14159f), 0);
        if (t < 1) {
            auto m = glm::scale(T(at) * Y(8.f * t) * Z(5.f * t), vec3(1 - t));
            r.draw(mesh[Charge], m * T({0, .175f, 0}));
        }
    }
}

#include "blast.inc"
#include "airbattle_render.inc"
