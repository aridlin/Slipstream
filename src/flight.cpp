#include "flight.hpp"
#include "vehicles.hpp"
#include <random>

// All aircraft follow differentiable world-space paths. Heading and pitch
// follow the tangent. The acceleration determines the sign of the bank.
Pose Craft::at(float t) const {
    const float a = freq * t + phase, b = .72f * freq * t + phase * .57f, c = .60f * freq * t + phase * 1.41f;
    float s = sinf(a), q = cosf(a), rise = sinf(b), sur = sinf(c);
    Pose m;
    m.p = base + wind * t + vec3(side * s, heave * rise, surge * sur);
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
    m.rot = mat3(Y(m.yaw) * X(m.pitch) * Z(m.roll));
    return m;
}
mat4 Craft::chopper(float t) const {
    // Let the sling swing below the hook. Pivot the cabin and its rotor mast
    // about the belly attachment, independently of the cargo's slower roll.
    float a = t * freq + phase;
    float swing = .105f * sinf(a - .8f) + .034f * sinf(2.4f * t + phase);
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
            alt += up;
            z -= reach + gap;
        }
        d.base = {lane, alt, z};
        d.side = j ? rnd(1.05f, 2.05f) + .90f * level + f : .87f;
        d.heave = j ? rnd(.45f, .97f) + .3f * level : .61f;
        d.surge = j ? rnd(.74f, 1.45f) + .39f * level : .66f;
        d.phase = rnd(0, 6.28318f);
        d.freq = rnd(.74f, 1.03f) + (cargo ? .25f : 0);
        fleet.push_back(d);
    }
    retry();
}
void Game::retry() {
    auto keep = std::move(fleet);
    auto s = seed;
    int l = difficulty, n = attempt;
    *this = Game{};
    fleet = std::move(keep);
    seed = s;
    difficulty = l;
    attempt = n;
    for (auto &d : fleet) {
        d.wreck = -1;
        d.old = d.pose = d.at(0);
    }
    p = fleet[0].pose.world({0, 0, 4.85f});
    dist = -fleet.back().base.z;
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
constexpr float clearance = 6.115f, bodyHeight = 1.79f, radius = .245f;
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
    if (hull == 5 && at.y < 5.8f && at.z > bulkhead && at.z <= aft && abs(at.x) > doorway - radius)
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
bool insideHold(vec3 q) {
    return q.z <= 1.5f && q.z >= bulkhead + radius && abs(q.x) <= doorway - radius && q.y >= -.025f &&
           q.y + bodyHeight <= clearance + .01f;
}
} // namespace

// Intersect the actual loft sections and wing chords in aircraft coordinates.
// Multiple vertical intervals distinguish engine, skin, wing, tail and fin.
Column profile(int kind, float x, float z) {
    Column c;
    if (kind == 5)
        return carrierColumn(x, z);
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
    if (x < .15f && z > 6.65f && z < 13.55f) {
        float h = -1.26f + 5.23f * min(1.f, (z - 6.65f) / 4.92f);
        c.add(-1.26f, h, false);
    }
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
void Game::land(int id, float y) {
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
            perfectFX = .32f;
            if (flow > .99f && !extra) {
                extra = true;
                flow = 0;
                reserves++;
                flags |= Boost;
            }
        }
        if (id > last)
            chain++;
        else
            chain = 0;
    }
    floor = id;
    last = max(last, id);
    p.y = y;
    velocity.y = 0;
    carry = {};
    gliding = diving = false;
}
bool Game::nearBox() const {
    if (fleet.empty() || (run.completed & Run::Power) || fleet[0].wreck >= 0)
        return false;
    vec3 q = fleet[0].pose.local(p);
    return floor == 0 && q.x > .55f && abs(q.z - boxZ) < 1.32f && q.x < 2.1f;
}
namespace {
// Snap the hands to the rail on the cabinet, then ease the body out
// beneath it. Reaching the hatch from the side uses the same pose.
bool panelInReach(const Game &g) {
    return g.mantle == 0 && g.lip.x > 1.3f && abs(g.lip.z - Game::boxZ) < 1.3f &&
           !(g.run.completed & Run::Power);
}
vec3 panelLip() {
    return {2.11f, -.24f, Game::boxZ};
}
vec3 panelFloor() {
    return {1.13f, roof(0, 1.13f, Game::boxZ), Game::boxZ};
}
void holdPanel(Game &g) {
    g.atBox = g.panelLatch = true;
    g.anchor = g.hook;
    g.lip = panelLip();
    g.haul = panelFloor();
    g.gripAge = 0;
    g.yaw = 1.57079633f + g.fleet[0].pose.yaw;
    g.pitch = -.62f;
    g.inertia = {};
}
} // namespace
void Game::detach() {
    auto &m = fleet[mantle].pose;
    carry = m.v - wind;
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

void Game::edgeTick(Input i) {
    auto &d = fleet[mantle];
    auto &m = d.pose;
    if (!pulling) {
        releaseGrace = max(0.f, releaseGrace - timestep);
        repairGrace = max(0.f, repairGrace - timestep);
        int requested = (i.grab ? 2 : 0) | (i.fire ? 1 : 0);
        if (requested)
            hands = requested;
        gripAge += timestep * (hands == 3 ? .6f : 1.f);
        if ((requested == 0 && !i.jump && releaseGrace <= 0 && repairGrace <= 0) || gripAge > 6.f || i.dive ||
            d.wreck >= 0) {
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
            float y = roof(d.hull(), edge.x, edge.z), z = roof(d.hull(), top.x, top.z);
            if (abs(y - lip.y) < .12f && abs(z - haul.y) < .13f) {
                anchor += change + vec3(0, y - lip.y, 0);
                lip = {edge.x, y, edge.z};
                haul = {top.x, z, top.z};
                hook += change;
                if (panelInReach(*this)) {
                    holdPanel(*this);
                    forward = {-1, 0, 0};
                }
            }
        }
        vec3 to = lip - forward * (atBox ? .51f : .43f);
        to.y = lip.y - 1.54f;
        hook = glm::mix(anchor, to, ease(gripAge / (atBox ? .3f : .21f)));
        p = m.world(hook);
        speed *= .985f;
        inertia *= .988f;
        // A second hand pulls up. Space vaults, with an early press keeping
        // more arrival momentum. Holding a single button never auto-climbs.
        if (!i.jump && requested != 3)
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
    hook = anchor = a;
    atBox = pulling = false;
    gripAge = repairGrace = 0;
    releaseGrace = .06f;
    hands = 2;
    haul = b;
    lip = edge;
    mantle = id;
    floor = -1;
    grip = 0;
    float depth = clamp(b.y - a.y, 0.f, 2.4f);
    gripDuration = clamp(.065f + .084f * depth - .0008f * speed, .064f, .254f);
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
void Game::contacts(vec3 from, Input input) {
    // At 144 Hz maximum relative displacement is smaller than the 26 cm
    // body radius. Sweep the feet, shoulders and reach ahead in deck space.
    int oldFloor = floor;
    floor = -1;
    vec3 horizontal = {p.x - from.x, 0, p.z - from.z + cruise * timestep};
    float len = glm::length(horizontal);
    vec3 dir = len > .001f ? horizontal / len : vec3(-sinf(yaw), 0, -cosf(yaw));
    for (int i = 0; i < int(fleet.size()); i++) {
        Craft &d = fleet[i];
        if (d.wreck >= 0)
            continue;
        auto &m = d.pose;
        if (abs(p.z - m.p.z) > (d.style == 5 ? 35.f : 17.f) || abs(p.x - m.p.x) > 17)
            continue;
        vec3 b = m.local(p), a = d.old.local(from);
        vec3 f = glm::transpose(m.rot) * dir;
        f.y = 0;
        f = glm::normalize(f);
        int heli = d.hull();
        float h = footSurface(heli, b);
        bool fin =
            d.finned() && abs(b.x) < .38f && b.z > 7.5f && b.z < 13.72f && b.y < 3.96f && b.y + 1.7f > -1.26f;
        bool on = oldFloor == i;
        // Place both horizontal and vertical coordinates in deck space.
        // Adjusting world Y alone on a bank moves the feet sideways into
        // the next section of the curved hull, sometimes off it entirely.
        auto support = [&](vec3 foot) {
            if (on)
                floor = i;
            p = m.world(foot);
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
                mid.y = footSurface(heli, mid);
                if (abs(mid.y - a.y) <= step) {
                    foot = mid;
                    lo = t;
                } else {
                    hi = t;
                }
            }
            if (lo > 0) {
                support(foot);
                return;
            }
        }
        if ((input.grab || (!weapon && input.fire)) && !on && grace <= 0 && velocity.y < 3.6f && !fin &&
            glm::dot(dir, vec3(-sinf(yaw), 0, -cosf(yaw))) > -.3f) {
            for (float reach : {.03f, .25f, .48f, .72f, .91f}) {
                vec3 edge = b + f * reach;
                float top = footSurface(heli, edge);
                if (heli == 5 && top == 0 && edge.z <= 4.6f)
                    continue;
                float delta = top - b.y;
                if (delta < .10f || delta > 2.04f)
                    continue;
                vec3 inside = edge + f * clamp(.38f + speed * .032f, .53f, 1.14f);
                if (d.finned() && abs(inside.x) < .46f && inside.z > 7.2f)
                    continue;
                float upper = footSurface(heli, inside);
                if (upper < top - .48f || upper > top + .81f)
                    continue;
                edge.y = top;
                inside.y = upper;
                // Do not grab the underside as the jumper passes under a wing.
                if (a.y + 2.05f < top || (delta > 1.92f && velocity.y < -15))
                    continue;
                attach(i, b, inside, edge);
                hands = (input.grab ? 2 : 0) | (input.fire ? 1 : 0);
                if (panelInReach(*this))
                    holdPanel(*this);
                return;
            }
        }
        bool wall = fin;
        vec3 gradient{};
        // Offset probes form the sides of the player cylinder, so even a
        // shoulder strike at an oblique angle cannot slip through the shell.
        for (vec2 q : {vec2(0), vec2(.245f, 0), vec2(-.245f, 0), vec2(0, .245f), vec2(0, -.245f)}) {
            auto col = profile(heli, b.x + q.x, b.z + q.y);
            for (int k = 0; k < col.n; k++) {
                auto part = col.parts[k];
                if (part.hi < b.y + .035f || part.lo > b.y + 1.79f)
                    continue;
                if (part.walk && on && part.hi - b.y < .64f)
                    continue;
                if (part.walk && b.y >= part.hi - .105f && velocity.y >= 0)
                    continue;
                if (a.y + 1.79f <= part.lo + .04f && velocity.y > 0) {
                    p = m.world({b.x, part.lo - 1.81f, b.z});
                    velocity.y = -1;
                    flags |= Bump;
                    return;
                }
                wall = true;
                float depth = min(part.hi - b.y, b.y + 1.79f - part.lo);
                gradient -= vec3(q.x, 0, q.y) * min(depth, .245f);
            }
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
            // A glancing impact slides along the aircraft. Correct only
            // penetration, never add an impulse for a persistent overlap.
            float normalStep = glm::dot(n, b - a);
            vec3 fix = b + n * max(0.f, .028f - normalStep);
            if (fin)
                fix.x = n.x * .405f;
            p = m.world(fix);
            vec3 norm = m.rot * n;
            norm.y = 0;
            norm = glm::normalize(norm);
            velocity -= norm * min(0.f, glm::dot(norm, velocity));
            flags |= Bump;
            bounce = .16f;
            dashLeft = 0;
            float top = footSurface(heli, fix);
            if (on && abs(a.y - top) <= .145f)
                support({fix.x, top, fix.z});
            return;
        }
    }
}

void Game::tick(Input i) {
    flags = 0;
    if (dead || won)
        return;
    constexpr float dt = timestep;
    vec3 from = p;
    time += dt;
    for (Craft &d : fleet)
        d.update(time);
    for (auto &d : fleet)
        if (d.wreck >= 0)
            d.wreck += dt;
    if (ride >= 0)
        return;
    if (i.jump || i.dash || abs(i.x) + abs(i.f) > .05f)
        started = true;
    if (started)
        elapsed += dt;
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
    if (i.jump && run.has(JumpJets) && !kicked && mantle < 0 && floor < 0 && hang == 0 && takeoffFX < .15f) {
        kicked = true;
        velocity.y = 9.6f;
        flags |= Spring;
        padFX = .60f;
        gliding = diving = false;
    } else if (i.jump)
        buffer = .145f;
    if (!i.grab)
        panelLatch = false;
    if (mantle >= 0) {
        edgeTick(i);
        if (mantle < 0 || !pulling)
            return;
        auto &m = fleet[mantle].pose;
        grip += dt;
        if (i.jump)
            buffer = .34f;
        float u = sat(grip / gripDuration);
        // Keep moving through the grab, lift over the edge and blend the
        // runner's current strafe into the exit velocity.
        float lift = 1.f - std::pow(1.f - sat(u * 1.23f), 2.f);
        vec3 path = glm::mix(hook, haul, u * (.62f + .38f * u));
        path.y = std::lerp(hook.y, haul.y, lift) + .055f * sinf(u * 3.141593f);
        p = m.world(path);
        speed = std::lerp(speed, glm::length(inertia), .19f);
        if (u >= 1) {
            int id = mantle;
            vec3 wish = vec3(cosf(yaw), 0, -sinf(yaw)) * i.x + vec3(-sinf(yaw), 0, -cosf(yaw)) * i.f;
            velocity = inertia;
            if (glm::length(wish) > .01f)
                velocity = glm::mix(inertia, glm::normalize(wish) * speed, .25f);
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
        vec3 adv = d.pose.world(d.old.local(p)) - p;
        p += adv;
        carry = adv / dt - wind;
        hang = .105f;
        if (i.grab && !i.jump && !panelLatch && nearBox()) {
            attach(0, d.pose.local(p), panelFloor(), panelLip());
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
    if (buffer > 0 && hang > 0) {
        float spring = landingAge < .17f && chain > 0 ? 1.f : 0.f;
        float boost = 2.3f * spring + (dashLeft > 0 ? 1.25f : 0.f);
        velocity += intent * boost;
        velocity.y = 10.4f + spring * .7f + carry.y;
        flags |= Leap;
        takeoffFX = .24f;
        if (floor >= 0 && (fleet[floor].style == 4 || fleet[floor].style == 6)) {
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
    if (i.dash && (charged || extra) && dashLeft <= 0) {
        if (!charged)
            extra = false;
        vec3 ray = len > .01f ? glm::normalize(intent) : forward;
        float power = grounded ? 22.f : 31.f;
        velocity = ray * power + vec3(0, grounded ? 0.f : max(velocity.y, 1.35f), 0);
        dashLeft = grounded ? .35f : .185f;
        dashFX = .35f;
        charged = false;
        flags |= Burst;
        dashes++;
    }
    gliding = !grounded && i.hold && velocity.y < 0 && !i.dive;
    diving = !grounded && i.dive;
    if (!dashLeft) {
        float goal = 15.5f + min(chain, 5) * .51f;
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
        if (mag > .00001f)
            velocity += change * (min(mag, dt * acc) / mag);
        if (grounded && landingAge > .9f)
            charged = true;
        if (grounded && landingAge > .42f && glm::length(h) < 3.0f)
            chain = 0;
    }
    if (!grounded) {
        velocity.y -= dt * (diving ? 77.f : gliding ? 8.2f : 23.f);
        velocity.y = max(velocity.y, diving ? -29.f : gliding ? (run.has(Sails) ? -3.815f : -5.45f) : -25.f);
        p += dt * (wind + vec3(carry.x, 0, carry.z));
    }
    p += dt * velocity;
    if (grounded)
        velocity.y = 0;
    contacts(from, i);
    speed = glm::length(vec2(velocity.x, velocity.z));
    roll = std::lerp(roll, clamp(-glm::dot(velocity, right) * .0042f, -.095f, .095f), .085f);
    if (floor >= 0) {
        gait += speed * dt;
        if (fleet[floor].style == 3 && !boostUsed && speed > 14 && fleet[floor].pose.local(p).z < .1f) {
            boostUsed = true;
            extra = true;
            flags |= Boost;
            padFX = .46f;
        }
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
    if (end.style == 5 && end.wreck < 0 && mantle < 0 && insideHold(here)) {
        won = true;
        last = int(fleet.size()) - 1;
        return;
    }
    if (p.y < fleet[last].pose.p.y - 10.f || here.z < (end.style == 5 ? nose - 2.f : -18.f))
        dead = true;
}
