#include "flight.hpp"
#include "formation.hpp"
#include "threats.hpp"
#include "airflow.inc"
#include "thermal.inc"
#include "blackout.inc"
#include "vehicles.hpp"
#include <random>

// All aircraft follow differentiable world-space paths. Heading and pitch
// follow the tangent. The acceleration determines the sign of the bank.
Pose Craft::at(float t) const {
    float clock = t + orbit;
    const float a = freq * clock + phase, b = .72f * freq * clock + phase * .57f,
                c = .60f * freq * clock + phase * 1.41f;
    float s = sinf(a), q = cosf(a), rise = sinf(b), sur = sinf(c);
    Pose m;
    m.p = base + helm + wind * t + vec3(side * s, heave * rise, surge * sur);
    m.v = wind + vec3(side * freq * q, .72f * freq * heave * cosf(b), .60f * freq * surge * cosf(c));
    m.yaw = atan2f(-m.v.x, -m.v.z);
    float climb = atan2f(m.v.y, -m.v.z);
    m.pitch = climb + (heli() ? 0.f : .012f + .024f * cosf(b));
    float lateral = side * freq * freq * s;
    m.roll = clamp(atanf(lateral / 10.f), -.44f, .44f);
    if (heli()) {
        m.roll *= .26f;
        m.pitch *= .4f;
    }
    m.turn = clamp(side * freq * freq * freq * q * .023f, -.2f, .2f);
    m.flap = .065f + .16f * max(0.f, cosf(b)) + .065f * abs(s);
    m.throttle = clamp(.51f + .22f * cosf(b) - .18f * cosf(c), .05f, .98f);
    if (sheared || stress > 0) {
        const float damage = sheared ? 1.f : ease(stress);
        m.roll -= .19f * tear * damage;
        m.pitch -= .048f * damage;
        m.throttle *= 1.f - (mounting || sheared ? .48f : .88f) * damage;
        if (mounting || sheared) {
            // Unbalanced thrust slews the nose toward the failed engine.
            m.yaw -= .058f * tear * damage;
            m.turn += .1f * tear * damage;
        }
    }
    m.rot = mat3(Y(m.yaw) * X(m.pitch) * Z(m.roll));
    return m;
}
mat4 Craft::chopper(float t) const {
    // Let the sling swing below the hook. Pivot the cabin and its rotor mast
    // about the belly attachment, independently of the cargo's slower roll.
    float a = (t + orbit) * freq + phase;
    float swing = .105f * sinf(a - .8f) + .034f * sinf(2.4f * (t + orbit) + phase);
    vec3 hook = pose.world({0, 7.84f, 0});
    return T(hook) * Y(pose.yaw + .026f * sinf(a)) * X(-.115f + .045f * cosf(.72f * a)) *
           Z(swing + pose.roll) * T({0, 2.16f, 0});
}
void Game::generate(uint32_t s, int mode) {
    seed = s;
    difficulty = clamp(mode, 0, 2);
    attempt = 1;
    std::mt19937 gen(seed);
    auto rnd = [&](float lo, float hi) { return lo + (hi - lo) * float(gen() >> 8) / 16777216.f; };
    fleet.clear();
    float level = difficulty;
    int count = 10 + difficulty * 4;
    float lane = 0, alt = 0, z = 0;
    for (int j = 0; j < count; j++) {
        Craft d;
        float f = float(j) / (count - 1);
        bool cargo = j > 0 && j != count - 1 &&
                     ((j == 1 && s % 2 == 0) || j % 5 == 3 ||
                      (j > 1 && rnd(0, 1) < .39f && !(fleet[j - 1].heli() && fleet[j - 2].heli())));
        d.style = cargo ? -1 : j ? (j + gen() % 2) % 3 : 0;
        // Alternate narrow transfers and longer running surfaces. All seeds
        // contain a spring deck, a launch wing, a slung load and the airlift.
        if (j == count - 1)
            d.style = 5;
        else if (j == 3)
            d.style = -1;
        else if (j != 2 && j > 0 && ((j + int(s % 4)) % 5 == 1 || j == 5))
            d.style = 4;
        else if (j == 2 || (j > 2 && j % 4 == 0))
            d.style = 3;
        // Reserve an uphill transfer in each group of four.
        bool raised = j >= 3 && j % 4 == 3 && j + 1 < count;
        if (raised) {
            d.style = -1;
            d.climb = j == 3 && !difficulty ? 2 : 3;
        }
        cargo = d.compact();
        if (j) {
            bool prev = fleet.back().compact();
            float reach = (prev ? 2.45f : 10.45f) + (cargo ? 2.4f : 10.4f);
            float gap = rnd(10.3f, 14.f) + 1.55f * level + 1.4f * f;
            if (j % 4 == 2)
                gap += 2.4f + level * 3.65f;
            if (j == 1)
                gap = 11.2f + level;
            float offset = rnd(2, 4.6f) + 1.3f * level + 1.6f * f;
            if (j == 1)
                offset *= .65f;
            if (j % 4 == 2)
                offset *= .75f;
            if (j % 4 == 0)
                offset += level * 1.45f;
            lane += (lane > 9 ? -1 : lane < -9 ? 1 : rnd(0, 1) > .5f ? 1 : -1) * offset;
            float up = rnd(-2.f, 1.35f) + .14f * level;
            if (j % 4 == 2)
                up = -.9f;
            if (j % 4 == 3)
                up -= .62f * level;
            if (j % 4 == 0)
                up += .56f * level;
            if (alt < -4.f)
                up = max(.65f, up);
            if (alt > 3.f)
                up = min(-.6f, up);
            if (raised) {
                up = (d.climb == 2 ? 4.55f : 5.38f) + .27f * level + .31f * (s >> (j % 16) & 1);
                gap = min(gap, 13.4f + level);
            } else if (fleet.back().climb)
                up = -3.2f - .5f * level;
            alt += up;
            z -= reach + gap;
        }
        d.base = {lane, alt, z};
        d.side = j ? rnd(1.05f, 2.05f) + .90f * level + f : .87f;
        d.heave = j ? rnd(.45f, .97f) + .3f * level : .61f;
        d.surge = j ? rnd(.74f, 1.45f) + .39f * level : .66f;
        d.phase = rnd(0, 6.28318f);
        d.freq = rnd(.74f, 1.03f) + (cargo ? .25f : 0);
        if (raised) {
            d.heave *= .45f;
            d.side *= .71f;
        }
        fleet.push_back(d);
    }
    retry();
}
void Game::retry() {
    auto keep = std::move(fleet);
    auto s = seed;
    int l = difficulty, n = attempt;
    auto chosen = rules;
    *this = Game{};
    rules = chosen;
    rules.clamp();
    fleet = std::move(keep);
    seed = s;
    difficulty = l;
    attempt = n;
    for (auto &d : fleet) {
        d.wreck = -1;
        d.stress = d.stressRate = 0;
        d.tear = d.sheared = d.mounting = 0;
        d.boltTime = 0;
        d.old = d.pose = d.at(0);
    }
    p = fleet[0].pose.world({0, 0, 4.85f});
    dist = -fleet.back().base.z;
    placeBox();
}
vec3 Game::target(int id, float ahead) const {
    auto &d = fleet[id];
    float offset = id ? fleet[id - 1].base.x - d.base.x : 0;
    if (d.compact())
        return d.at(time + ahead).world({0, 0, 0});
    return d.at(time + ahead).world({offset > 0 ? 1.18f : -1.18f, -.38f, 8.2f});
}

namespace {
// Match the floor, mouth, lintel and closed forward bulkhead in carrier.cpp.
// The baked outer fuselage extends well beyond the back of the cargo hold.
constexpr float doorway = 4.09f, aft = 4.46f, bulkhead = -6.81f, nose = -33.05f;
constexpr float clearance = 6.115f, bodyHeight = 1.79f, bodyRadius = .245f;
constexpr float finStart = 6.65f, finEnd = 13.55f, finBase = -1.26f, finWidth = .15f;
float finTop(float z) {
    return finBase + 5.23f * sat((z - finStart) / 4.92f);
}
bool touchesFin(vec3 foot) {
    // The highest point under the shoulders is on the aft side of the slope.
    return abs(foot.x) < finWidth + bodyRadius && foot.z + bodyRadius > finStart &&
           foot.z - bodyRadius < finEnd && foot.y < finTop(foot.z + bodyRadius) && foot.y + bodyHeight > finBase;
}

// Use the full horizontal reach in the moving frame for both the glove
// marker and the actual catch. An empty-handed Grapnel reaches past 18 m
// from the centre of a flying wing even on Standard.
bool nearHull(const Craft &d, vec3 q, float reach) {
    return abs(q.x) <= 14.f + reach && q.z <= 13.61f + reach &&
           q.z >= (d.style == 5 ? nose : -13.61f) - reach;
}
Column carrierColumn(float x, float z) {
    Column c;
    x = abs(x);
    if (z < nose || z > 12.55f || x > 5.33f)
        return c;
    float taper = sat((-z - 23.f) / 10.05f);
    float crown = 7.55f + 1.04f * sat(1.f - abs(z + 9.f) / 5.f) + .36f * max(z - 5.f, 0.f);
    if (z <= bulkhead) {
        float width = 4.86f * sqrtf(max(0.f, 1.f - taper * taper));
        if (x < width)
            c.add(-1.84f + 2.6f * taper * taper, crown - 5.8f * taper * taper * taper);
        return c;
    }
    if (z <= aft && x >= doorway) {
        if (x <= (z > 4.12f ? 5.12f : 4.85f))
            c.add(-1.0f, 6.62f, false);
    } else if (x <= 4.5f) {
        c.add(-.62f, 0);
    }
    if (z >= 4.12f && z <= 4.6f)
        c.add(5.865f, 7.215f, false);
    if (x <= 4.25f - .085f * max(z - 5.f, 0.f))
        c.add(clearance + .083f * max(z - 4.65f, 0.f), crown, false);
    return c;
}
// The same local column has a cargo floor under the canopy and an exterior
// roof above it. Keep the two separate even when clipping the last stride.
float footSurface(int hull, vec3 at) {
    // Do not let a valid foot-only contact bypass a shoulder touching
    // the inner wall. The body probe resolves the wall before grounding.
    if (hull == 5 && at.y < 5.8f && at.z > bulkhead && at.z <= aft && abs(at.x) > doorway - bodyRadius)
        return -100;
    if (hull != 5 || at.y < 5.8f || at.z <= bulkhead)
        return roof(hull, at.x, at.z);
    const auto c = carrierColumn(at.x, at.z);
    float top = -100;
    for (int k = 0; k < c.n; k++)
        if (c.parts[k].hi > 5.f)
            top = max(top, c.parts[k].hi);
    return top;
}

// Solid tops of exposed nacelles and outriggers can support boots. Keep
// those separate from the handholds the manual grip search can reach.
float supportSurface(int hull, vec3 foot) {
    float h = footSurface(hull, foot);
    if (hull == 5 || h > -20 || ((!hull || hull == Craft::cutLeft || hull == Craft::cutRight) && abs(foot.x) < 4.f))
        return h;
    auto c = profile(hull, foot.x, foot.z);
    for (int k = 0; k < c.n; ++k)
        h = max(h, c.parts[k].hi);
    return h;
}

struct Strike {
    vec3 clear;
    Slab solid;
};

bool intersects(int hull, vec3 foot, Slab &part) {
    auto c = profile(hull, foot.x, foot.z);
    for (int k = 0; k < c.n; ++k) {
        auto slab = c.parts[k];
        if (foot.y < slab.hi - .001f && foot.y + bodyHeight > slab.lo + .001f) {
            part = slab;
            return true;
        }
    }
    return false;
}

// Find the first interior interval along a step in the moving frame.
// Refine the entry instead of pushing from a possibly unrelated surface
// at the endpoint (a nacelle and a wing can share a column).
bool sweepBody(int hull, vec3 a, vec3 b, Strike &hit) {
    int count = clamp(int(ceilf(glm::distance(a, b) / .05f)), 1, 64);
    vec3 clear = a;
    for (int j = 1; j <= count; j++) {
        vec3 test = glm::mix(a, b, float(j) / count);
        Slab solid;
        if (!intersects(hull, test, solid)) {
            clear = test;
            continue;
        }
        if (j == 1 && intersects(hull, a, solid))
            return false; // allow an old overlap to separate
        for (int k = 0; k < 8; ++k) {
            vec3 mid = .5f * (clear + test);
            if (intersects(hull, mid, solid))
                test = mid;
            else
                clear = mid;
        }
        // A world/deck round trip near a vertical cut can round back
        // inside, especially far along the route. Leave 2 mm of skin.
        const float gap = glm::distance(clear, a);
        if (gap > .0001f)
            clear = glm::mix(clear, a, min(1.f, .002f / gap));
        hit = {clear, solid};
        return true;
    }
    return false;
}

// At long travel distances converting a point back to world coordinates
// can round it past a sharp step, e.g. from a nacelle into the wing wall.
// Prefer the neighbouring representable point on the clear side.
vec3 worldContact(const Pose &pose, int hull, vec3 foot, bool grounded = false) {
    vec3 out = pose.world(foot);
    auto valid = [&](vec3 world) {
        vec3 local = pose.local(world);
        Slab part;
        // A rounded point just off a wing is clear too, but cannot
        // support the runner. Stay on the same side of the step.
        return !intersects(hull, local, part) &&
               (!grounded || abs(supportSurface(hull, local) - local.y) < .002f);
    };
    if (!valid(out)) {
        // A flat ledge or ceiling needs a vertical correction. Otherwise
        // the next sweep may treat a rounded contact as an old overlap.
        for (vec3 delta : {vec3(0, 0, .001f), vec3(0, 0, -.001f), vec3(.001f, 0, 0), vec3(-.001f, 0, 0),
                           vec3(0, .001f, 0), vec3(0, -.001f, 0)}) {
            auto n = pose.world(foot + delta);
            if (valid(n))
                return n;
        }
    }
    return out;
}

// A grip moves the hands independently of the boots. Stop at the hull
// while the hands settle, and allow the vertical part of a pull-up to
// continue even when the boots aren't high enough to move forward yet.
vec3 gripMotion(int hull, vec3 from, vec3 to, bool vault = false) {
    Strike hit;
    if (!sweepBody(hull, from, to, hit))
        return to;
    vec3 clear = hit.clear;
    // A straight chord between two clear boot positions can cut through
    // a rounded crown. Try a short step over it, sweeping all three legs.
    // An ordinary hang cannot step up, and a fin is never a foothold.
    if (vault && (hit.solid.walk || hull == 5) && hit.solid.hi - min(from.y, to.y) <= .145f) {
        float y = min(from.y, to.y) + .145f;
        vec3 up(from.x, y, from.z), across(to.x, y, to.z);
        if (y >= max(from.y, to.y) && !sweepBody(hull, from, up, hit) &&
            !sweepBody(hull, up, across, hit) && !sweepBody(hull, across, to, hit))
            return to;
    }
    if (to.y > clear.y) {
        vec3 up{clear.x, to.y, clear.z};
        if (!sweepBody(hull, clear, up, hit))
            return up;
    }
    return clear;
}

bool insideHold(vec3 q) {
    return q.z <= 1.5f && q.z >= bulkhead + bodyRadius && abs(q.x) <= doorway - bodyRadius && q.y >= -.025f &&
           q.y + bodyHeight <= clearance + .01f;
}

// Clip against the inside walls and the aft faces of the door posts
// before testing floor support. A shoulder can hit a post while the boot
// is still over the ramp. The horizontal normal must come from the face
// that was crossed, not from the floor underneath it.
vec3 clipBay(vec3 a, vec3 &b) {
    constexpr float skin = .002f;
    constexpr float side = doorway - bodyRadius - skin;
    constexpr float front = bulkhead + bodyRadius + skin;
    constexpr float rear = aft + bodyRadius + skin;
    if (b.y >= 5.8f || b.y + bodyHeight <= -1.f || b.z >= rear || abs(b.x) > 5.12f + bodyRadius)
        return {};
    if (b.z < front && a.z > bulkhead && abs(a.x) < doorway && b.z < a.z) {
        b.z = front;
        return {0, 0, 1};
    }
    if (b.z <= bulkhead)
        return {};
    if (a.z > aft && b.z < a.z) {
        float entry = sat((a.z - rear) / (a.z - b.z));
        if (abs(std::lerp(a.x, b.x, entry)) > side) {
            b.z = rear;
            return {0, 0, 1};
        }
    }
    if (abs(b.x) <= side)
        return {};
    if (abs(a.x) <= side + skin || (abs(a.x) < doorway && a.z <= aft)) {
        b.x = std::copysign(side, b.x);
        return {b.x > 0 ? -1.f : 1.f, 0, 0};
    }
    return {};
}

bool clearVault(const Craft &d, vec3 edge, vec3 top) {
    Slab part;
    if (intersects(d.hull(), top, part))
        return false;
    if (d.hull() == 5 && edge.y == 0)
        return clipBay(edge, top) == vec3(0);
    if (!d.finned())
        return true;
    // Both endpoints can be clear when a diagonal vault cuts across the fin.
    for (int j = 0; j <= 4; ++j)
        if (touchesFin(glm::mix(edge, top, j * .25f)))
            return false;
    return true;
}
} // namespace

// Intersect the actual loft sections and wing chords in aircraft coordinates.
// Multiple vertical intervals distinguish engine, skin, wing, tail and fin.
Column profile(int kind, float x, float z) {
    Column c;
    if (kind == Craft::cutLeft || kind == Craft::cutRight) {
        // Keep the elevator and the full opposite side. All boot, hand,
        // reach and missile tests consume this same clipped profile.
        if (z < 6.f && (kind == Craft::cutLeft ? -x : x) > 3.1f)
            return c;
        kind = 0;
    }
    if (kind == 5)
        return carrierColumn(x, z);
    if (kind >= 7) {
        if (abs(x) <= 3.17f && z >= -3.69f && z <= 3.78f)
            c.add(Craft::bottom(kind - 6), .025f);
        return c;
    }
    if (kind >= 3)
        return vehicleProfile(kind, x, z);
    bool heli = kind == 1;
    x = abs(x);
    if (heli) {
        if (x <= 3.17f && abs(z) <= 3.69f)
            c.add(-2.02f, .025f);
        return c;
    }
    if (x > 14 || abs(z) > 13.61f)
        return c;
    constexpr float rings[][3] = {
        {-13.6f, 0, -2.35f},      {-13.43f, .46f, -2.32f},  {-13.08f, .83f, -2.25f},
        {-12.55f, 1.15f, -2.17f}, {-12.05f, 1.36f, -2.12f}, {-11.36f, 1.63f, -2.04f},
        {-10.60f, 1.82f, -1.98f}, {-9.5f, 1.94f, -1.94f},   {7, 1.94f, -1.94f},
        {8.6f, 1.81f, -1.87f},    {10, 1.48f, -1.72f},      {11.8f, .89f, -1.44f},
        {13.35f, .15f, -1.15f},   {13.4f, 0, -1.15f}};
    if (x <= 1.94f && z >= -13.6f && z <= 13.4f) {
        int i = 0;
        while (i < 12 && z > rings[i + 1][0])
            i++;
        auto a = rings[i], b = rings[i + 1];
        float f = (z - a[0]) / (b[0] - a[0]);
        float r = std::lerp(a[1], b[1], f), mid = std::lerp(a[2], b[2], f);
        if (x <= r) {
            float h = sqrtf(max(0.f, r * r - x * x));
            c.add(mid - h, mid + h);
        }
    }
    if (z >= -4.95f && z <= 3.5f) {
        float u = min(x / 8, 1.f), v = max((x - 8) / 6, 0.f);
        float a = -4.95f + 3.3f * u + 2.55f * v, b = 3.20f + .15f * (u + v);
        float h = -1.15f + .21f * u + .19f * v, thick = .56f - .22f * u - .18f * v;
        if (z >= a && z <= b)
            c.add(h - thick, h);
    }
    if (x <= 5.8f && z >= 7.8f + 3.3f * x / 5.8f && z <= 11.9f + 1.3f * x / 5.8f) {
        float h = -.60f + .16f * x / 5.8f;
        c.add(h - .26f, h);
    }
    if (x < finWidth && z > finStart && z < finEnd)
        c.add(finBase, finTop(z), false);
    if (abs(x - 5.28f) < 1.16f && z >= -5.52f && z <= -.65f) {
        float r = 1.16f * min(1.f, (-z - .65f) / 1.6f);
        if (abs(x - 5.28f) <= r) {
            float h = sqrtf(max(0.f, r * r - (x - 5.28f) * (x - 5.28f)));
            c.add(-2.89f - h, -2.89f + h, false);
        }
    }
    return c;
}
float roof(int heli, float x, float z) {
    auto c = profile(heli, x, z);
    float hi = -100;
    for (int k = 0; k < c.n; k++)
        if (c.parts[k].walk)
            hi = max(hi, c.parts[k].hi);
    return hi;
}
#include "fracture.inc"
#include "airbattle.hpp"
#include "airbattle.inc"
#include "refuel.inc"

void Game::land(int id, float y) {
    section = -1;
    fallGrace = recoveryFX = 0;
    if (floor < 0) {
        kicked = false;
        slam = sat(-velocity.y / 14.f);
        flags |= Touch;
        landingAge = 0;
        charged = true;
        landingFX = .34f;
        boostUsed = false;
        if (id > last && slam > .01f && speed > 14.2f && mantle < 0 && grip == 0 && bounce == 0) {
            flow = sat(flow + .35f);
            flags |= Perfect;
            perfects++;
            if (run.kit == Run::Dynamo)
                run.hearts = min(run.capacity, run.hearts + 1);
            perfectFX = .32f;
            if (flow > .99f && !extra) {
                extra = true;
                flow = 0;
                reserves++;
                flags |= Boost;
            }
        }
        if (id > last) {
            chain++;
            if (run.kit == Run::Afterburner && !extra) {
                extra = true;
                reserves++;
                flags |= Boost;
            }
            coilTicks = 0;
            if (rigActive(Flywheel)) {
                if (flags & Perfect) {
                    yb = 1.f;
                    pulseCD = 0;
                }
            } else
                yb = sat(yb + ((flags & Perfect) || mantle >= 0 ? .50f : .25f));
            echoReady = run.stage > interval;
        } else
            chain = 0;
    }
    // A real landing beyond both forks banks the loose skin at the crest.
    // last advances below, so walking back cannot farm the same payout.
    if (updraft.crest && floor < 0 && last == 4 && id == 7 && hasUpdraft())
        collect(p, 3);
    updraft = {};
    floor = id;
    // Either lane completes the same row. Keep floor on the actual support.
    last = max(last, formation::rowEnd(fleet, id));
    p.y = y;
    velocity.y = 0;
    carry = {};
    slowed = gliding = diving = false;
}
#include "panel.inc"
#include "climbing.inc"
void Game::detach() {
    resetClimb();
    auto &d = fleet[mantle];
    auto &m = d.pose;
    // This tick already advanced the fleet. Release at the current grip,
    // inheriting the motion of the actual contact point including bank.
    vec3 from = p;
    p = worldContact(m, d.hull(), d.old.local(from));
    carry = (p - from) / timestep - wind;
    vec3 outward = lip - haul;
    outward.y = 0;
    velocity = m.rot * glm::normalize(outward) * 1.75f;
    velocity.y = -1.05f;
    grace = .21f;
    mantle = -1;
    hands = 0;
    atBox = pulling = false;
    grip = hang = buffer = releaseGrace = repairGrace = 0;
}

// A ride follows a scripted arc. Keep the rider on the clear side of a
// fin, deck or lintel even if the player jumps off halfway through it.
vec3 Game::rideContact(vec3 goal) const {
    // Bound the catch-up step after a blocked arc. Leave room for the
    // initial pull from a long-range grab onto the moving chassis.
    vec3 drift = p + wind * timestep;
    float step = .52f;
    if (inCabin() || aboard()) {
        // The cabin moves incrementally with the runner. Its side hatch
        // can be more than two metres from the floor on a bailout.
        step = glm::distance(goal, drift);
    } else if (rideTime < .14f) {
        vec3 seat = foes[ride].entry - (clinging ? tether : vec3(0, -.4f, 0));
        step += min(1.08f, glm::distance(seat, mountPoint) * .08f);
    }
    if (glm::distance(goal, drift) > step)
        goal = drift + glm::normalize(goal - drift) * step;
    for (const auto &d : fleet) {
        if (d.wreck >= 0)
            continue;
        auto b = d.pose.local(goal);
        if (!nearHull(d, b, step + .25f))
            continue;
        auto a = d.old.local(p);
        int hull = d.hull();
        Strike hit;
        if (!sweepBody(hull, a, b, hit))
            continue;
        vec3 safe = hit.clear;
        // Slide along the underside of an overhang. Its height can vary
        // across the step, particularly at the cargo bay roof.
        if (safe.y + bodyHeight <= hit.solid.lo + .01f) {
            vec3 slide{b.x, hit.solid.lo - bodyHeight - .005f, b.z};
            auto c = profile(hull, b.x, b.z);
            for (int k = 0; k < c.n; ++k)
                if (c.parts[k].lo > safe.y)
                    slide.y = min(slide.y, c.parts[k].lo - bodyHeight - .005f);
            if (abs(slide.y - safe.y) < .15f && !sweepBody(hull, safe, slide, hit))
                safe = slide;
        } else if (safe.y >= hit.solid.hi - .006f) {
            // A fin is not a landing pad. Move across its top until
            // the rest of the descent is clear.
            vec3 slide{b.x, hit.solid.hi + .003f, b.z};
            if (!sweepBody(hull, safe, slide, hit))
                safe = slide;
        } else {
            // Rise beside the deck before trying to cross the edge.
            vec3 slide{safe.x, b.y, safe.z};
            if (!sweepBody(hull, safe, slide, hit))
                safe = slide;
        }
        goal = worldContact(d.pose, hull, safe);
    }
    return goal;
}

void Game::edgeTick(Input i) {
    auto &d = fleet[mantle];
    auto &m = d.pose;
    if (rung && !pulling) {
        climbTick(i);
        return;
    }
    if (!pulling) {
        releaseGrace = max(0.f, releaseGrace - timestep);
        repairGrace = max(0.f, repairGrace - timestep);
        int requested = grabHands(i);
        if (requested) {
            hands = requested;
            if (weapon && !atBox)
                releaseGrace = .16f;
        }
        gripAge += timestep * (hands == 3 ? .6f : 1.f);
        if ((requested == 0 && !i.jump && releaseGrace <= 0 && repairGrace <= 0) || gripAge > 6.f ||
            (i.dive && !slideLatch) || d.wreck >= 0) {
            detach();
            return;
        }
        // Arrest the fall over a few frames. Both points stay in deck space,
        // including the sideways traverse while the hull banks.
        vec3 forward = haul - lip;
        forward.y = 0;
        forward = glm::normalize(forward);
        vec3 side = glm::cross(forward, vec3(0, 1, 0));
        if (abs(i.x) > .05f && !atBox) {
            vec3 change = side * (i.x * 2.7f * timestep);
            vec3 edge = lip + change, top = haul + change;
            edge.y = footSurface(d.hull(), edge);
            top.y = footSurface(d.hull(), top);
            vec3 rest = edge - forward * .43f - vec3(0, 1.54f, 0);
            Slab part;
            if (abs(edge.y - lip.y) < .12f && abs(top.y - haul.y) < .13f &&
                clearVault(d, edge, top) && !intersects(d.hull(), rest, part)) {
                anchor += edge - lip;
                lip = edge;
                haul = top;
                if (panelInReach(*this)) {
                    holdPanel(*this);
                    forward = {-1, 0, 0};
                }
            }
        }
        vec3 to = lip - forward * (atBox ? .51f : .43f);
        to.y = lip.y - 1.54f;
        if (atBox && anchor.x < lip.x) {
            // Step off the crown before lowering onto the service rail.
            float t = gripAge / .33f;
            hook = glm::mix(anchor, to, ease(t * 1.65f));
            hook.y = std::lerp(anchor.y, to.y, ease((t - .45f) / .55f));
        } else
            hook = glm::mix(anchor, to, ease(gripAge / .21f));
        hook = gripMotion(d.hull(), d.old.local(p), hook);
        p = worldContact(m, d.hull(), hook);
        speed *= .985f;
        inertia *= .988f;
        // A second hand pulls up. Space vaults, with an early press keeping
        // more arrival momentum. Holding a single button never auto-climbs.
        if (!i.jump && !gripPressed(i) && requested != 3)
            return;
        pulling = true;
        if (gripAge > .18f)
            gripDuration = max(gripDuration, clamp(.065f + .084f * (haul.y - hook.y), .064f, .254f));
        if (i.jump)
            buffer = .34f;
    }
}

void Game::attach(int id, vec3 a, vec3 b, vec3 edge) {
    // Start from the precise contact point. Never drop or pull the body back
    // to a canned hanging pose. A low lip takes only a fraction of a stride.
    resetClimb();
    stepUp = fleet[id].climb > 0;
    hook = anchor = a;
    atBox = pulling = false;
    gripAge = repairGrace = 0;
    releaseGrace = weapon ? .16f : .06f;
    hands = rightOnly() ? 1 : 2;
    haul = b;
    lip = edge;
    mantle = id;
    floor = -1;
    grip = 0;
    float depth = clamp(b.y - a.y, 0.f, 2.4f);
    gripDuration = clamp(.065f + .084f * depth - .0008f * speed, .064f, .254f);
    float span = glm::length(vec2(edge.x - a.x, edge.z - a.z));
    gripDuration = max(gripDuration, min(.21f, .064f + .071f * max(0.f, span - .6f)));
    inertia = velocity * std::lerp(.98f, .77f, sat(depth / 2.f));
    inertia.y = 0;
    velocity.y = 0;
    carry = {};
    flags |= Catch;
    grabs++;
    if (gripDuration > .15f) {
        chain = 0;
        flow *= .6f;
    }
    dashLeft = 0;
    charged = false;
    gliding = diving = false;
    hang = 0;
}
void Game::contacts(vec3 from, Input input, const Hold *shown) {
    // Sweep the feet, shoulders and reach ahead in deck space.
    int oldFloor = section >= 0 ? -1 : floor;
    int oldSection = floor >= 0 ? section : -1;
    section = -1;
    const float margin = grabHands(input) ? rules.reach(holdRadius()) : bodyRadius;
    floor = -1;
    vec3 horizontal = {p.x - from.x, 0, p.z - from.z + cruise * timestep};
    float len = glm::length(horizontal);
    vec3 dir = len > .001f ? horizontal / len : vec3(-sinf(yaw), 0, -cosf(yaw));
    for (int i = 0; i < int(fleet.size()); i++) {
        Craft &d = fleet[i];
        if (d.wreck >= 0)
            continue;
        auto &m = d.pose;
        vec3 b = m.local(p);
        bool visible = shown && shown->craft == i && shown->ready;
        if (!visible && !nearHull(d, b, margin))
            continue;
        vec3 a = d.old.local(from);
        vec3 f = glm::transpose(m.rot) * dir;
        f.y = 0;
        f = glm::normalize(f);
        int heli = d.hull();
        auto block = [&](vec3 normal) {
            vec3 norm = m.rot * normal;
            norm.y = 0;
            norm = glm::normalize(norm);
            velocity -= norm * min(0.f, glm::dot(norm, velocity));
            flags |= Bump;
            bounce = .16f;
            dashLeft = 0;
        };
        if (heli == 5) {
            vec3 normal = clipBay(a, b);
            if (normal != vec3(0)) {
                block(normal);
                p = m.world(b);
            }
        }
        float h = supportSurface(heli, b);
        bool fin = d.finned() && touchesFin(b);
        bool on = oldFloor == i;
        // Place both horizontal and vertical coordinates in deck space.
        // Adjusting world Y alone on a bank moves the feet sideways into
        // the next section of the curved hull, sometimes off it entirely.
        auto support = [&](vec3 foot) {
            if (on)
                floor = i;
            p = worldContact(m, heli, foot, true);
            land(i, p.y);
        };
        bool crossing = a.y >= h - .095f && b.y <= h + .014f && b.y <= a.y + .002f;
        if (!fin && h > -20 && ((on && h - b.y < .56f && b.y - h < .81f) || (!on && crossing))) {
            vec3 foot{b.x, h, b.z};
            // Maintain a bounded stride over the steep radius where wing
            // and fuselage meet. Do not step up a discontinuous wall.
            float step = min(.145f, .012f + 1.15f * glm::length(vec2(b.x - a.x, b.z - a.z)));
            if (!on || abs(h - a.y) <= step) {
                support(foot);
                return;
            }
            float lo = 0, hi = 1;
            for (int k = 0; k < 6; ++k) {
                float t = (lo + hi) * .5f;
                vec3 mid = glm::mix(a, b, t);
                mid.y = supportSurface(heli, mid);
                if (abs(mid.y - a.y) <= step) {
                    foot = mid;
                    lo = t;
                } else {
                    hi = t;
                }
            }
            if (lo > 0) {
                // Leave room for the world-space round trip at a sharp
                // step, e.g. the higher wing behind an exposed nacelle.
                float stride = glm::length(vec2(b.x - a.x, b.z - a.z));
                foot = glm::mix(a, b, max(0.f, lo - .002f / max(stride, .002f)));
                foot.y = supportSurface(heli, foot);
                if (abs(foot.y - a.y) <= step) {
                    support(foot);
                    return;
                }
            }
        }
        if (grabHands(input) && !on && !fin) {
            Hold h = findHold(i, b, f);
            // The input was sampled at a, before gravity and the fleet
            // advanced. Honour that exact grip for this step only.
            bool atStart = !h.ready && visible && velocity.y < 3.6f;
            if (atStart)
                h = *shown;
            if (h.ready) {
                vec3 contact = atStart ? a : gripMotion(heli, a, b);
                p = worldContact(m, heli, contact);
                attach(i, contact, h.top, h.edge);
                hands = grabHands(input);
                if (h.rung) {
                    rung = h.rung;
                    lastButtons = hands;
                    stepHand = (hands & 2) ? 2 : 1;
                    hands = stepHand;
                    lastLip = lip;
                    shiftTime = handTime;
                    releaseGrace = .11f;
                }
                if (panelInReach(*this))
                    holdPanel(*this);
                return;
            }
        }
        // A shoulder can contact the aircraft even if the boots miss it.
        // Gather the whole cross-section before resolving the response.
        bool wall = fin;
        vec3 gradient{};
        float ceiling = 1e5f;
        for (vec2 q : {vec2(0), vec2(.245f, 0), vec2(-.245f, 0), vec2(0, .245f), vec2(0, -.245f)}) {
            auto col = profile(heli, b.x + q.x, b.z + q.y);
            for (int k = 0; k < col.n; k++) {
                auto part = col.parts[k];
                if (part.hi < b.y + .035f || part.lo > b.y + bodyHeight)
                    continue;
                if (part.walk && on && part.hi - b.y < .64f)
                    continue;
                if (part.walk && b.y >= part.hi - .105f && velocity.y >= 0)
                    continue;
                if (a.y + bodyHeight <= part.lo + .04f && b.y > a.y) {
                    ceiling = min(ceiling, part.lo);
                    continue;
                }
                wall = true;
                float depth = min(part.hi - b.y, b.y + bodyHeight - part.lo);
                gradient -= vec3(q.x, 0, q.y) * min(depth, .245f);
            }
        }
        vec3 fix = b;
        if (ceiling < 1e5f) {
            fix.y = ceiling - bodyHeight - .005f;
            velocity.y = min(velocity.y, -.35f);
            flags |= Bump;
        }
        if (wall) {
            vec3 n = -f;
            if (fin)
                n = {a.x < 0 ? -1.f : 1.f, 0, 0};
            else if (glm::length(gradient) > .001f)
                n = glm::normalize(gradient);
            else if (d.compact())
                n = abs(a.x) - 3.17f > abs(a.z) - 3.69f ? vec3(a.x < 0 ? -1 : 1, 0, 0)
                                                        : vec3(0, 0, a.z < 0 ? -1 : 1);
            else if (abs(a.x) < 2.4f && abs(a.z) < 10)
                n = {a.x < 0 ? -1.f : 1.f, 0, 0};
            float normalStep = glm::dot(n, b - a);
            fix += n * max(0.f, .028f - normalStep);
            if (fin)
                fix.x = n.x * .405f;
            block(n);
            float top = supportSurface(heli, fix);
            if ((on && abs(a.y - top) <= .145f) ||
                (!on && a.y >= top - .095f && fix.y <= top + .014f && fix.y <= a.y + .002f)) {
                support({fix.x, top, fix.z});
                return;
            }
        }
        Strike hit;
        if (sweepBody(heli, a, fix, hit)) {
            vec3 safe = hit.clear;
            float top = supportSurface(heli, safe);
            if (abs(safe.y - top) < .006f && top - a.y <= .145f && safe.y <= a.y + .002f) {
                support({safe.x, top, safe.z});
                return;
            }
            if (fin && safe.y >= hit.solid.hi - .006f) {
                // First clear the narrow crown sideways. A diagonal move
                // down and out would immediately strike the same fin.
                safe.x = fix.x;
            } else if (safe.y + bodyHeight <= hit.solid.lo + .006f) {
                velocity.y = min(velocity.y, -.35f);
                safe.y = min(safe.y, hit.solid.lo - bodyHeight - .003f);
            } else {
                // A vertical edge blocks the body but must not pin the
                // player in midair. Preserve the fall when clear below.
                vec3 slide{safe.x, fix.y, safe.z};
                Slab unused;
                if (!intersects(heli, slide, unused))
                    safe = slide;
                dashLeft = 0;
            }
            p = worldContact(m, heli, safe);
            flags |= Bump;
            return;
        }
        if (wall || ceiling < 1e5f) {
            p = worldContact(m, heli, fix);
            return;
        }
    }
    sectionContact(from, oldSection);
}

// Follow the centre of mass at the physics rate, independent of render FPS.
// Only the view and rig consume these values. They never steer a jump.
void Game::poseTick(bool holdReady) {
    if (flags & Touch)
        weightSpeed += clamp(slam, .15f, 1.f) * 25.f;
    if (flags & Catch)
        weightSpeed += 7.f;
    weightSpeed += (-301.f * weight - 24.f * weightSpeed) * timestep;
    weight = clamp(weight + weightSpeed * timestep, -.22f, 1.05f);
    slidePose = std::lerp(slidePose, sliding() ? 1.f : 0.f, sliding() ? .145f : .115f);
    if (slidePose < .001f)
        slidePose = 0;
    lean = std::lerp(lean, clamp(-roll / .095f, -1.f, 1.f), .107f);
    // Inflate in the airstream and dump pressure quickly for contact. The
    // pose belongs to the fixed step so replays and rewinds follow the rig.
    const bool spread = gliding && floor < 0 && mantle < 0 && ride < 0 && !dead;
    wingPose = moveTo(wingPose, spread ? 1.f : 0.f, timestep * (spread ? 4.7f : 8.5f));
    airborne = moveTo(airborne, floor < 0 ? 1.f : 0.f, timestep * 8.6f);
    rush = std::lerp(rush, ease(dashFX / .33f), .18f);
    tuck = std::lerp(tuck, (floor < 0 && mantle < 0) ? sat(velocity.y / 9.f) : 0.f, .097f);
    readyHand = moveTo(readyHand, holdReady ? 1.f : 0.f, 12.f * timestep);
}
void Game::tick(Input i) {
    moveRunner(i);
    checkFall();
}
void Game::moveRunner(Input i) {
    if (harpoonFX && (ride >= 0 || mantle >= 0 || won || dead || harpoonFX <= harpoonTail))
        releaseHarpoon();
    if (harpoonFX > harpoonTail) {
        // Input.fire follows the only weapon in a right-only layout. With
        // both hands occupied, only the matching trigger owns the cable.
        const bool held = harpoonRight ? run.rightGun() == Harpoon && (rightOnly() ? i.fire : i.altFire)
                                       : run.leftGun() == Harpoon && i.fire;
        // A single tap with a queued board/grip still completes its approach.
        // Once the trigger has been held, releasing it always cuts the line.
        if (held) winchHeld = true;
        else if (winchHeld || (!i.grab && !i.board && rideBuffer <= 0)) {
            releaseHarpoon();
            rideBuffer = 0;
        }
    }
    currentFX = max(0.f, currentFX - timestep);
    washLock = max(0.f, washLock - timestep);
    if (!currentFX)
        current = Still;
    heat = max(0.f, heat - timestep * .38f);
    draft = max(0.f, draft - timestep * 1.4f);
    const Hold shown = floor < 0 ? nextHold() : Hold{};
    poseTick(shown.ready);
    rocketCarry = floor < 0 ? max(0.f,rocketCarry-timestep) : 0.f;
    if (run.rotary && i.board && (run.scrap || run.belt))
        i.hold = false;
    flags = 0;
    if (dead || won)
        return;
    constexpr float dt = timestep;
    vec3 from = p;
    time += dt;
    if (linked)
        crewMotion();
    if (racing)
        raceDraft();
    // Between two network samples the other pilot still travels with the
    // formation. Otherwise a 30 Hz frame can lose two metres of rope.
    if (peerLive || team.bridge)
        peerPos += wind * dt;
    for (Craft &d : fleet)
        d.update(time);
    advanceSections();
    airbattle::advance(*this);
    slideCooldown = max(0.f, slideCooldown - dt);
    slideTime = (floor >= 0 && i.dive) ? max(0.f, slideTime - dt) : 0.f;
    if (!i.dive)
        slideLatch = false;
    if (ride >= 0 || mantle >= 0)
        fallGrace = recoveryFX = 0;
    if (i.jump || i.dash || abs(i.x) + abs(i.f) > .05f)
        started = true;
    if (started)
        elapsed += dt;
    if (aboard()) {
        fallGrace = recoveryFX = 0;
        liftTick(i);
        return;
    }
    if (ride >= 0)
        return;
    auto fade = [&](float &a) { a = max(0.f, a - dt); };
    fade(buffer);
    fade(hang);
    fade(dashLeft);
    fade(bounce);
    fade(dashFX);
    fade(grace);
    fade(vaultFX);
    fade(padFX);
    fade(perfectFX);
    fade(landingFX);
    fade(takeoffFX);
    if (started && speed < 10.f && mantle < 0)
        flow = max(0.f, flow - dt * .3f);
    slam *= .91f;
    landingAge += dt;
    if (refuelTick(i))
        return;
    if (reel.releaseJump)
        i.hold = false;
    if (i.jump && run.has(JumpJets) && !kicked && mantle < 0 && floor < 0 && hang == 0 && takeoffFX < .15f) {
        kicked = true;
        velocity.y = 9.6f;
        flags |= Spring;
        padFX = .60f;
        gliding = diving = false;
    } else if (i.jump)
        buffer = (rules.bufferMs + 20 * run.rank(JumpMemory)) / 1000.f;
    if (!grabHands(i))
        panelLatch = false;
    if (mantle >= 0) {
        edgeTick(i);
        if (mantle < 0 || !pulling)
            return;
        auto &d = fleet[mantle];
        auto &m = d.pose;
        grip += dt;
        if (i.jump)
            buffer = .34f;
        float u = sat(grip / gripDuration);
        // Keep moving through the grab, lift over the edge and blend the
        // runner's current strafe into the exit velocity.
        float lift = 1.f - std::pow(1.f - sat(u * 1.51f), 2.f);
        // Get the boots clear before crossing the face of a tall load.
        float delay = .53f * ease((haul.y - hook.y) / .72f);
        vec3 path = glm::mix(hook, haul, ease((u - delay) / (1 - delay)));
        // A sloping wing or rounded fuselage can be higher than the
        // landing point. Lift to the lip first, then follow the crown.
        // Leave larger obstacles to the body sweep.
        float height = max(lip.y, haul.y);
        float deck = footSurface(d.hull(), {path.x, height, path.z});
        if (deck >= min(lip.y, haul.y) - .02f && deck <= height + .145f)
            height = max(haul.y, deck);
        path.y = std::lerp(hook.y, height, lift) + .055f * sinf(u * 3.141593f);
        path = gripMotion(d.hull(), d.old.local(from), path, true);
        p = worldContact(m, d.hull(), path, u >= 1);
        speed = std::lerp(speed, glm::length(inertia), .19f);
        if (u >= 1) {
            // Never report a landing on the wrong side of an obstruction.
            if (glm::distance(path, haul) > .005f) {
                p = from;
                detach();
                return;
            }
            int id = mantle;
            vec3 wish = vec3(cosf(yaw), 0, -sinf(yaw)) * i.x + vec3(-sinf(yaw), 0, -cosf(yaw)) * i.f;
            velocity = inertia;
            if (glm::length(wish) > .01f)
                velocity = glm::mix(inertia, glm::normalize(wish) * speed, .25f);
            if (stepUp && id > last)
                ++climbed;
            resetClimb();
            land(id, p.y);
            mantle = -1;
            pulling = atBox = false;
            hands = 0;
            grip = 0;
            vaultFX = .26f;
            grace = .115f;
            slam = .075f;
        }
        return;
    }
    if (floor >= 0) {
        auto &d = fleet[floor];
        vec3 adv = deckMotion(floor, p, false);
        p += adv;
        carry = adv / dt - wind;
        hang = rules.coyoteMs / 1000.f;
        if (grabHands(i) && !i.jump && !panelLatch && nearBox()) {
            attach(boxCraft, d.pose.local(p), panelFloor(*this), panelLip(*this));
            hands = grabHands(i);
            holdPanel(*this);
            started = true;
            return;
        }
    }
    vec3 forward(-sinf(yaw), 0, -cosf(yaw)), right(cosf(yaw), 0, -sinf(yaw));
    vec3 intent = forward * i.f + right * i.x;
    float len = glm::length(intent);
    if (len > 1)
        intent /= len;
    bool grounded = floor >= 0;
    // Holding Dive through touchdown starts a slide on the first grounded
    // step. Releasing it at contact still gives a normal precision landing.
    if (grounded && i.dive && !slideLatch && !slideCooldown && !i.dash) {
        float pace = glm::length(vec2(velocity.x, velocity.z));
        if (pace >= 9.f) {
            // Carry the current line across the moving deck. A fast arrival
            // keeps its speed, but can't stack a second boost on an air burst.
            float launch = max(pace, clamp(pace + 6.f, 18.f, 23.f));
            velocity = vec3(velocity.x, 0, velocity.z) * (launch / pace);
            slideTime = .60f;
            slideCooldown = .94f;
            slideLatch = true;
            dashLeft = stride = 0;
            flags |= Slide;
        }
    }
    const int launchDeck = grounded ? floor : last;
    // A zero buffer disables early presses, never the current input.
    if ((i.jump || buffer > 0) && (grounded || hang > 0)) {
        float spring = landingAge < .17f && chain > 0 ? 1.f : 0.f;
        float boost = 2.3f * spring + (dashLeft > 0 ? 1.25f : 0.f);
        velocity += intent * boost;
        velocity.y = 10.4f + spring * .7f + carry.y;
        flags |= Leap;
        takeoffFX = .24f;
        if (grounded && (section >= 0 ? sections[section].kind != Section::Cargo
                                      : fleet[floor].style == 4 || fleet[floor].style == 6)) {
            velocity.y += 1.55f;
            padFX = .60f;
            springs++;
            flags |= Spring;
        }
        // The airborne integrator below already includes this tick's
        // deck motion via wind and carry. Start the jump at the old foot
        // position or the plane's full speed is applied twice on lift-off.
        if (grounded)
            p = from;
        floor = -1;
        grounded = false;
        hang = buffer = 0;
    }
    bool echo = !charged && !extra && echoReady && slowed && yb >= .25f && !grounded;
    if (i.dash && (charged || extra || echo) && dashLeft <= 0) {
        if (echo) {
            yb -= .25f;
            echoReady = false;
            vaultFX = .25f;
        } else if (!charged)
            extra = false;
        vec3 ray = len > .01f ? glm::normalize(intent) : forward;
        float power = grounded ? 22.f : 31.f;
        if (!grounded && rocketCarry > 0)
            power = max(power, glm::length(vec2(velocity.x, velocity.z)));
        velocity = ray * power + vec3(0, grounded ? 0.f : max(velocity.y, 1.35f), 0);
        dashLeft = grounded ? .35f : .185f;
        dashFX = .35f;
        charged = false;
        slideTime = 0;
        flags |= Burst;
        dashes++;
    }
    // A normal jump and dash in either order. The gate never consumes
    // an extra charge, makes a second jump or penalizes a missed window.
    if (weather == Weather::Blackout && !grounded && dashLeft > 0 && takeoffFX > .025f &&
        ((flags & Leap) || (i.dash && (flags & Burst))))
        relayJump(launchDeck, intent);
    if (grounded || !i.hold || i.dive)
        relayHold = false;
    // The press that started a slide cannot also force a dive on takeoff.
    diving = !grounded && i.dive && !slideLatch;
    gliding = !grounded && i.hold && velocity.y < 0 && !diving && !relayHold;
    if (sliding()) {
        vec3 h(velocity.x, 0, velocity.z);
        float pace = glm::length(h);
        if (pace > 1.f) {
            vec3 heading = h / pace;
            // Only steer across the slide, so reversing the stick can't
            // instantly reverse the runner or add another burst of speed.
            vec3 turn = intent - heading * glm::dot(intent, heading);
            velocity = glm::normalize(heading + turn * (1.45f * dt)) * (pace - 7.6f * dt);
        } else
            slideTime = 0;
    } else if (!dashLeft) {
        float goal = 15.5f + min(chain, 5) * .51f + 6.f * draft;
        float acc = grounded ? 77.f : (len > .01f ? 32.f : 6.f);
        vec3 h = {velocity.x, 0, velocity.z}, target = intent * goal;
        vec3 change = target - h;
        float mag = glm::length(change);
        if (!grounded && glm::dot(change, h) < 0 && glm::length(h) > goal + .1f && len > .01f) {
            // Keep excess airspeed through a turn, bleed it gradually.
            vec3 along = glm::normalize(h);
            change -= along * min(0.f, glm::dot(change, along) + 2.f);
            mag = glm::length(change);
            acc = min(acc, 14.f);
        }
        if (!grounded && (rocketCarry > 0 || spinning)) {
            const float pace = glm::length(h);
            if (pace > .1f)
                change -= h * (min(0.f,glm::dot(h,change))/(pace*pace));
            mag = glm::length(change);
            if (spinning) acc = min(acc, 7.f);
        }
        // Scale deliberate horizontal steering after the high-speed
        // limits. Coasting drag, jumps and the active dash stay unchanged.
        if (!grounded && len > .01f)
            acc *= rules.airControlPct / 100.f;
        if (mag > .00001f)
            velocity += change * (min(mag, dt * acc) / mag);
        if (grounded && landingAge > .9f)
            charged = true;
        if (grounded && landingAge > .42f && glm::length(h) < 3.0f)
            chain = 0;
    }
    if (!grounded) {
        if (!rideUpdraft(i)) {
            velocity.y -= dt * (diving ? 77.f : gliding ? 8.2f : 23.f);
            velocity.y = max(velocity.y, diving ? -29.f : gliding ? (run.has(Sails) ? -3.815f : -5.45f) : -25.f);
            airflow();
        }
        if (team.pull > 0 && peerLive) {
            // Keep the lift on the exposed side of the lip until boots
            // clear the wing. Re-enter through the ordinary body sweep.
            vec3 delta = peerPos - p;
            float radius = glm::length(vec2(delta.x, delta.z));
            vec3 v(delta.x, 0, delta.z);
            if (radius > .01f)
                v *= min(42.f, radius * 10.f) / radius;
            if (delta.y > -.32f && radius < 5 && peerFloor >= 0)
                v *= .24f;
            velocity = v + vec3(0, clamp((delta.y + .72f) * 11, -9.f, 32.f), 0);
            carry = {};
            fallGrace = 0;
        }
        p += dt * (wind + vec3(carry.x, 0, carry.z));
    }
    p += dt * velocity;
    if (grounded)
        velocity.y = 0;
    contacts(from, i, &shown);
    if (floor < 0 || (flags & Bump))
        slideTime = 0;
    speed = glm::length(vec2(velocity.x, velocity.z));
    roll = std::lerp(roll, clamp(-glm::dot(velocity, right) * .0042f, -.095f, .095f), .085f);
    if (floor >= 0) {
        if (!sliding())
            gait += speed * dt;
        if (section < 0 && fleet[floor].style == 3 && !boostUsed && speed > 14 && fleet[floor].pose.local(p).z < .1f) {
            boostUsed = true;
            extra = true;
            flags |= Boost;
            padFX = .46f;
        }
        if (!sliding())
            stride += speed * dt;
        if (stride >= 2.95f) {
            stride -= 2.95f;
            flags |= Foot;
        }
    }
    // A leap or air dash through the open bay is a delivery too. Require
    // the whole player inside the hold, not just a point past the stripe.
    const auto &end = fleet.back();
    auto here = end.pose.local(p);
    if (end.style == 5 && end.wreck < 0 && mantle < 0 && insideHold(here) && !lockout()) {
        won = true;
        last = int(fleet.size()) - 1;
    }
}

// 'last' is the furthest completed row, even when skipping decks, doubling
// back or switching lanes. Only horizontal distance picks the local deck so
// the reference cannot change just because the runner is losing altitude.
float Game::localDeckY() const {
    float distance = 1e30f, height = fleet.back().pose.p.y;
    for (const auto &d : fleet) {
        if (d.wreck >= 0)
            continue;
        const vec2 gap(d.pose.p.x - p.x, d.pose.p.z - p.z);
        const float sq = glm::dot(gap, gap);
        if (sq < distance) {
            distance = sq;
            height = d.pose.p.y;
        }
    }
    return height;
}

void Game::checkFall() {
    if (floor < 0)
        section = -1;
    if (dead || won)
        return;
    // Flying past the nose is recoverable. Only a drop below the formation
    // counts, including when turning back for a missed cargo ramp.
    const float depth = localDeckY() - p.y;
    if (floor >= 0 || mantle >= 0 || ride >= 0 || aboard() || depth <= 10.f) {
        fallGrace = 0;
        return;
    }
    // A low crate can be over ten metres below the nearest surviving
    // deck. Preserve the remaining window only while directly above it.
    for (const Section &s : sections) {
        if (!s.landable())
            continue;
        vec3 foot = s.pose.local(p);
        if (foot.y >= 0 && foot.y < 6.f && s.contains(foot))
            return;
    }
    // Suspend, never refresh, the remaining simulation-time window during
    // a committed double tap or a climb back out of the drop.
    if (airburstQueued || velocity.y > 0)
        return;
    fallGrace = fallGrace > 0 ? max(0.f, fallGrace - timestep) : fallWindow;
    if (!fallGrace || depth > 22.f)
        dead = true;
}
