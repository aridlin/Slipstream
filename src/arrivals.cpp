#include "flight.hpp"
#include "threats.hpp"

namespace {
constexpr float runIn = .96f;
constexpr float separation = .33f;
constexpr float pass = .39f;
constexpr float sweep = 2.64f;
constexpr float pi = 3.14159265f;

// Flight in formation coordinates. The interceptor closes head-on, then
// crosses the route and pulls away. Its nose follows the world velocity.
vec3 crossing(float t, float side) {
    return {side * (1.f - 64.f * t), 5.9f - 6.f * t + 10.f * t * t, -14.f + 152.f * t};
}
mat4 attitude(float t, float side) {
    float yaw = atan2f(side * 64.f, cruise - 152.f);
    float pitch = atan2f(20.f * t - 6.f, glm::length(vec2(64, 152.f - cruise)));
    float bank = side * (.42f - .96f * ease((t + .13f) / .72f));
    return Y(yaw) * X(pitch) * Z(bank);
}
float passTime(const Enemy &e) {
    return sweep - e.flyTime - runIn;
}
vec3 rack(float side) {
    return {side * 3.1f, -.65f, 1.12f};
}
} // namespace

mat4 interceptor(const Enemy &e, float behind) {
    float t = passTime(e) - behind;
    vec3 at = e.source + crossing(t, e.side) - wind * behind;
    at.y += e.flybyLift;
    return T(at) * attitude(t, e.side);
}
float interceptorScale(const Enemy &e) {
    return ease((sweep - e.flyTime) / .23f) * ease(e.flyTime / .45f);
}

void Game::approach(Enemy &e) {
    if (e.kind == Dart) {
        e.arrival = e.arrivalLength = runIn + separation;
        e.flyTime = sweep;
        e.source = e.start;
        e.fighter = e.source + crossing(-runIn, e.side);
        e.pos = vec3(interceptor(e) * glm::vec4(rack(e.side), 1));
        return;
    }
    // A ground-skimming FPV, distant fixed wing, diving carrier and an
    // outboard gunship have different entry silhouettes and timings.
    vec3 offset;
    switch (e.kind) {
    case Hornet:
        e.arrivalLength = .95f;
        offset = {13.f, -34.f, -36.f};
        break;
    case Kite:
        e.arrivalLength = 1.58f;
        offset = {59.f, 18.f, -154.f};
        break;
    case Harrier:
        e.arrivalLength=1.48f;
        offset={73,28,-130};
        break;
    case Winch:
        e.arrivalLength=1.21f;
        offset={56,-35,-16};
        break;
    case Scythe:
        e.arrivalLength=1.05f;
        offset={12,-13,-91};
        break;
    case Gunship:
        e.arrivalLength = 1.45f;
        offset = {51.f, -22.f, -43.f};
        break;
    default:
        e.arrivalLength = 1.24f;
        offset = {28.f, 54.f, -72.f};
        break;
    }
    e.arrival = e.arrivalLength;
    offset.x *= e.side;
    e.pos = e.source = e.start + offset;
}

void Game::flybyTick(Enemy &e) {
    float before = passTime(e);
    e.flyTime = max(0.f, e.flyTime - timestep);
    e.source += wind * timestep;
    float t = passTime(e);
    e.fighter = e.source + crossing(t, e.side);
    // Climb clear after launch without moving the missile's release point.
    if (t > 0) {
        float rise = max(0.f, p.y + 18.f - e.fighter.y);
        e.flybyLift = max(e.flybyLift, rise * ease(t / .25f));
        e.fighter.y += e.flybyLift;
    }
    if (before < pass && t >= pass)
        flags |= Flyby;
}

void Game::arrivalTick(Enemy &e) {
    e.arrival = max(0.f, e.arrival - timestep);
    e.hit = max(0.f, e.hit - timestep);
    if (e.kind == Dart) {
        float t = passTime(e);
        // Keep the live round fixed to its moving rail. After separation
        // it drops away and curves toward the runner before pursuit begins.
        mat4 pose = attitude(min(t, 0.f), e.side);
        vec3 rail = e.source + crossing(min(t, 0.f), e.side) + mat3(pose) * rack(e.side);
        vec3 axis = -vec3(pose[2]);
        if (t > 0) {
            vec3 aim = glm::normalize(p + vec3(0, .84f, 0) - rail);
            float u = sat(t / separation);
            rail += axis * (11.f * t * (1.f - u)) + aim * (18.f * t * u);
            rail.y -= 2.55f * ease(u);
            axis = glm::normalize(glm::mix(axis, aim, ease(u)) - vec3(0, .38f * sinf(pi * u), 0));
            e.entry = axis;
        }
        e.bank = e.side * (.42f - .96f * ease((min(t, 0.f) + .13f) / .72f)) * (1 - ease(t / separation));
        e.yaw = atan2f(-axis.x, -axis.z);
        e.pitch = asinf(clamp(axis.y, -1.f, 1.f));
        e.pos = e.start = rail;
        return;
    }
    e.source += wind * timestep;
    e.start += wind * timestep;
    float u = 1 - e.arrival / e.arrivalLength, v = 1 - u;
    vec3 line = e.start - e.source;
    vec3 spool = vec3(-e.side * 6.2f, e.kind == Hornet ? 9.f : 6.f, 3.f);
    vec3 bend = e.kind == Gunship ? vec3(-e.side * 11.f, 6.f, 16.f) : vec3(e.side * 1.6f, 0, 14.f);
    // Cubic with a fast descent from the horizon and bounded speed at
    // handoff. The ordinary attack timer is untouched during the entry.
    vec3 next = e.start - line * (v * v) + spool * (4 * u * v * v) - bend * (u * u * v);
    vec3 travel = next - e.pos - wind * timestep;
    float settle = ease((u - .7f) / .3f);
    if (e.kind == Gunship) {
        vec3 lag = p + vec3(e.side * 15.f, 5.9f, -14.5f) - next;
        e.yaw = e.side * (.16f + .84f * (1 - settle));
        e.bank = std::lerp(-e.side * .48f, clamp(.032f * lag.x, -.31f, .31f), settle);
        e.pitch = std::lerp(-.22f, clamp(.013f * lag.z, -.24f, .18f), settle);
        e.shot = e.aim = p;
    } else {
        vec3 exit = p + vec3(0, .82f, 0) - e.start +
                    vec3(e.side * 5.7f * pi,
                         (e.kind == Kite     ? -1.6f
                          : e.kind == Hornet ? 1.7f
                                             : 0.f) *
                             pi,
                         0);
        vec3 aim = glm::mix(travel / max(.0001f, glm::length(travel)), exit / max(.0001f, glm::length(exit)),
                            settle);
        e.yaw = atan2f(-aim.x, -aim.z);
        e.pitch = clamp(atan2f(aim.y, glm::length(vec2(aim.x, aim.z))), -.6f, .6f);
        e.bank = e.side * (e.kind == Kite ? .82f : .36f) * sinf(u * pi);
    }
    e.pos = next;
}
