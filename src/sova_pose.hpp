#pragma once
#include "flight.hpp"

// Third-person contacts in the player's yaw frame. Read the fixed-step
// snapshot only. Pausing, rewinding or switching cameras must pose the
// same frame without a second animation clock.
namespace sova {
constexpr vec3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, -1};
constexpr float tau = 6.28318531f;

// Use the shot's fixed-step age even on a tap shorter than a frame.
// The return finishes just before the next barrel fires.
inline float rotaryKick(const Game &g) {
    if (g.rotorHeat <= .01f || g.shotFX <= 0 || g.shotFX > .071f)
        return 0.f;
    float age = .071f - g.shotFX;
    return (.56f + .44f * ease(age / .009f)) * (1.f - ease((age - .009f) / .046f));
}

inline float cutProgress(const Game &g) {
    return g.katanaFX > 0 && g.mantle < 0 && g.ride < 0 && !g.dead && !g.won &&
           !g.summon && !g.rocketFX && !g.spinning
               ? sat(1.f - g.katanaFX / Game::katanaTime) : 1.f;
}

struct Side {
    vec3 hip{}, ankle{}, kneePole{}, shoulder{}, wrist{}, fingers{}, knuckles{}, elbowPole{};
    vec3 wingTip{}, support = up;
    float pitch = 0, toeYaw = 0;
};
struct Pose {
    vec3 hips{}, chest{}, across{}, sailNormal{};
    mat3 head{1};
    Side left{}, right{};
};

// Smooth turnarounds at either end of the swing. During stance the sole
// travels backwards by exactly the distance covered on deck. The shorter
// lateral plant keeps the boots on opposite sides in a sidestep.
inline float step(float p, float plant, float extension) {
    constexpr float cycle = 5.9f; // two 2.95 m Foot intervals
    float t = min(p, 1.f - p);
    float distance = cycle * t;
    // Match the derivative of the contact segment at release and
    // reach zero velocity at the furthest point of the swing.
    float end = 2 * extension / cycle - plant;
    if (t > plant) {
        float a = min(1.f, (t - plant) / (end - plant));
        distance = cycle * plant + (extension - cycle * plant) * a * (2 - a);
        distance *= 1 - ease((t - end) / (.5f - end));
    }
    return p < .5f ? -distance : distance;
}

// Work in the support's local frame. A detached foil can be metres
// from its former owner, at a completely different bank. In a long
// Endless run, add the boot offset only after subtracting the origin.
struct Contact {
    vec3 point{}, normal = up;
    bool found = false;
};
inline Contact footprint(const Game &g, const mat3 &inverse, vec3 at) {
    if (g.floor < 0 || g.floor >= int(g.fleet.size()))
        return {};
    const auto &craft = g.fleet[g.floor];
    if (g.section >= int(g.sections.size()))
        return {};
    const Section *piece = g.section >= 0 ? &g.sections[g.section] : nullptr;
    const auto &m = piece ? piece->pose : craft.pose;
    const mat3 deck = inverse * m.rot;
    const vec3 base = m.local(g.p);
    vec3 offset = glm::transpose(deck) * vec3(at.x, 0, at.z);
    const vec3 vertical = glm::transpose(deck) * up;
    offset -= vertical * (offset.y / max(.45f, vertical.y));
    if (piece) {
        if (piece->owner != g.floor || !piece->landable() || !piece->contains(base + offset, .035f))
            return {};
        return {deck * (offset - up * base.y), deck[1], true};
    }
    const int kind = craft.hull();
    // Pick the continuous skin under the runner. A carrier roof above
    // one's head and the wing over a nacelle are not footholds.
    auto surface = [&](vec3 q) {
        const auto c = profile(kind, q.x, q.z);
        float h = -100.f;
        for (int k = 0; k < c.n; ++k)
            if (c.parts[k].hi > h && c.parts[k].hi < base.y + .8f)
                h = c.parts[k].hi;
        return h;
    };
    vec3 q = base + offset;
    float h = surface(q);
    if (abs(h - base.y) > .53f)
        return {};
    // Fit a tangent over the tread width. Ignore gaps and sharp steps
    // on either side of the footprint instead of pitching into a hole.
    auto slope = [&](vec3 axis) {
        constexpr float radius = .072f;
        const float a = surface(q - radius * axis), b = surface(q + radius * axis);
        const bool left = abs(a - h) < .165f, right = abs(b - h) < .165f;
        if (!left && !right)
            return 0.f;
        return clamp(((right ? b : h) - (left ? a : h)) / (radius * (left + right)), -1.65f, 1.65f);
    };
    const vec3 normal = glm::normalize(vec3(-slope(right), 1, slope(forward)));
    q.y = h;
    return {deck * (q - base), deck * normal, true};
}

// Height of the bottom of the pitched heel, tread, ball and toe in
// suit.cpp. Roll the ankle about the contact instead of burying the toe.
inline float soleHeight(float pitch) {
    const float s = sinf(pitch), c = cosf(pitch);
    return max({.082f * c + .08f * s, .095f * c + .015f * s, .091f * c - .058f * s,
                .09f * c - .17f * s, .07f * c - .22f * s, .045f * c - .239f * s});
}

// Unload the sail before the feet hit. Sample the descent in the moving
// craft's frame so passing a gap does not trigger a landing at its edge.
inline float landing(const Game &g) {
    if (g.floor >= 0)
        return ease(g.airborne);
    if (g.velocity.y >= 0 || g.ride >= 0 || g.mantle >= 0)
        return 0;
    float blend = 0;
    for (const auto &craft : g.fleet) {
        const auto &m = craft.pose;
        const vec3 p = m.local(g.p);
        if (craft.wreck >= 0 || abs(p.z) > 42 || abs(p.x) > 24 || p.y > 14)
            continue;
        const auto v = glm::transpose(m.rot) *
                       (g.velocity + wind + vec3(g.carry.x, 0, g.carry.z) - m.v);
        if (v.y >= -.1f)
            continue;
        for (float dt : {0.f, .06f, .12f, .18f}) {
            const vec3 at = p + v * dt;
            const float top = roof(craft.hull(), at.x, at.z);
            const float hit = (top - p.y) / v.y;
            if (top > -20 && hit >= -.01f && abs(hit - dt) < .055f)
                blend = max(blend, 1 - ease(hit / .18f));
        }
    }
    // Predict actual contact with a moving fragment, including its
    // rotation about the centre. Do not flare over an expired section.
    const vec3 velocity = g.velocity + wind + vec3(g.carry.x, 0, g.carry.z);
    for (const auto &s : g.sections) {
        if (!s.landable() || abs(g.p.z - s.pose.p.z) > 16.f)
            continue;
        const auto &m = s.pose;
        const vec3 p = m.local(g.p);
        if (p.y < -.012f || p.y > 9.f)
            continue;
        const vec3 v = glm::transpose(m.rot) * (velocity - m.v);
        const float descent = s.spin.x * p.z - s.spin.z * p.x + v.y;
        if (descent < -.1f) {
            const float hit = max(0.f, -p.y / descent);
            if (s.age + hit < s.stall && hit < .18f && s.contains(p + v * hit))
                blend = max(blend, 1 - ease(hit / .18f));
        }
    }
    return blend;
}

inline bool changesRail(const Game &g) {
    return g.mantle >= 0 && g.stepUp && g.stepHand && g.lastLip.z > 4.f && g.lastLip.y < g.lip.y - 1.f;
}

// Both the steering linkage and the fingers use the same local frame.
// The pilot can look through a side window without turning the column.
struct Controls {
    mat3 seat, wheel;
    vec3 hub;
    vec3 grip(float side) const { return hub + wheel[0] * (.203f * side); }
};
inline Controls controls(const Game &g, const mat3 &inverse) {
    const auto &seat = g.team.seat;
    mat3 mount = inverse * seat.rotation();
    return {mount, mount * mat3(Z(1.38f * seat.bank()) * X(.012f * seat.v.y)),
            mount * vec3(0, 1.314f + .003f * seat.v.y, -.561f + .007f * seat.v.y)};
}

inline Pose mountedPose(const Game &g, const mat3 &inverse) {
    const bool pilot = g.flyingLift();
    const auto yoke = controls(g, inverse);
    const vec3 normal = yoke.seat[1];
    const vec3 across = glm::normalize(glm::cross(forward, normal));
    const mat3 stance = pilot ? yoke.seat : mat3(across, normal, glm::cross(across, normal));
    const float kick = pilot ? 0.f : rotaryKick(g);
    const float brace = pilot ? 0.f : g.rotorHeat;
    const float bank = g.team.seat.bank();
    const mat3 torso = stance * mat3(Z(-.48f * bank) * X(-.135f - .15f * brace + .075f * kick));
    Pose p;
    p.hips = stance * vec3(.24f * bank, .875f - .043f * brace, .037f);
    p.chest = p.hips + torso[1] * (.46f + .004f * sinf(g.time * 2.91f));
    p.head = mat3(X(.73f * g.pitch) * Z(.38f * bank));
    p.across = torso[0];
    p.sailNormal = torso[2];
    for (float s : {-1.f, 1.f}) {
        auto &arm = s < 0 ? p.left : p.right;
        arm.hip = p.hips + stance[0] * (.105f * s);
        arm.kneePole = stance * vec3(.31f * s, 0, -1);
        arm.ankle = stance * vec3(.19f * s, .096f, pilot ? -.207f : .141f * s);
        arm.support = normal;
        arm.toeYaw = pilot ? -g.yaw : 0;
        arm.shoulder = p.chest + torso * vec3(.207f * s, -.043f, .046f * kick);
        arm.elbowPole = stance * vec3(.51f * s, -.94f, .42f);
        arm.wrist = yoke.grip(s) + yoke.wheel * vec3(s * .043f, 0, .057f);
        arm.fingers = -yoke.wheel[2];
        arm.knuckles = s * yoke.wheel[0];
    }
    return p;
}

inline Pose solve(const Game &g, const mat3 &inverse, float wing, float slide, float touchdown) {
    if (g.flyingLift() || g.onRail())
        return mountedPose(g, inverse);
    Pose pose;
    const bool hanging = g.mantle >= 0;
    const bool mounted = g.ride >= 0 && !g.clinging;
    const float climb = g.pulling ? sat(g.grip / max(.02f, g.gripDuration)) : 0;
    // The mantle path is already on its way over the rim when gravity
    // resumes. Lead with the boot and carry the landing through the exit.
    touchdown = max(touchdown, ease((climb - .29f) / .42f));
    // The reaching hand takes the strain before the rest of the body.
    const float catchUp = ease((g.gripAge + g.grip) / .092f);
    const float hold = hanging ? catchUp * (1 - ease((climb - .29f) / .64f)) : 0;
    const float stepUp = g.rung ? sinf(tau * .5f * g.shiftTime / Game::handTime) : 0;
    const float hand = g.hands == 1 ? -1.f : g.hands == 2 ? 1.f : 0.f;
    // The winding shoulder leads the weight transfer. In a one-handed
    // climb the weapon stays on the same side throughout.
    const bool transfer = changesRail(g) && !g.weapon;
    const float shift = g.pulling ? climb * 2.45f : 1 - g.shiftTime / Game::handTime;
    const float active = transfer ? hand * (2 * ease(shift * 1.26f) - 1) : hand;
    const float mount = g.ride >= 0 ? ease(g.rideTime / .135f) : 0;
    const float ride = mounted ? mount : 0;
    const float caught = g.clinging ? mount : 0;
    const float breath = sinf(g.time * 2.91f);
    const float flutter = sinf(g.time * 7.7f + .44f);
    const float idle = sinf(g.time * 1.31f);
    const float pace = ease(g.speed / 10.f);
    const float air = ease(g.airborne);
    const float stride = (1 - air) * pace;
    const float phase = g.gait * (tau / 5.9f);
    const float load = cosf(phase);
    const float sweep = cosf(phase + 1.22f);
    const float impact = g.weight * (1 - hold);
    const float burst = g.rush * (1 - slide);
    const float rise = ease(g.tuck) * (1 - touchdown);
    const float fall = ease((-g.velocity.y - 1.f) / 10.f);
    const float dive = ease((-g.velocity.y - 13.f) / 15.f) * (1 - touchdown);
    // Gait stops at liftoff. Commit to one takeoff foot even at the
    // passing pose. Fade the choice out before the next running stride.
    const float lead = g.floor >= 0 ? 0.f : sweep >= 0 ? 1.f : -1.f;
    const float sway = sinf(g.rideTime * 10.f) * (1 - sat(g.rideTime / max(.01f, g.rideLength)));

    vec3 travel = inverse * vec3(g.velocity.x, 0, g.velocity.z);
    const float speed = glm::length(travel);
    travel = speed > .1f ? travel / speed : forward;
    const float lateral = abs(travel.x);
    const float drive = -travel.z;
    // Sink onto the loaded foot and let the pelvis lead the shoulders.
    // The helmet counters the pack's twist to keep the gaze on target.
    const float dip = cosf(2 * phase - .24f);
    vec3 hips{.026f * idle * (1 - pace) + .043f * load * stride,
              .92f - stride * (.042f + .046f * dip) - .13f * impact - .085f * burst - .057f * air,
              .032f + .069f * impact};
    hips += travel * (.041f * stride);
    float twist = -(.26f * sweep * drive + .38f * travel.x) * stride + .045f * idle * (1 - pace);
    float pelvis = (.27f * sweep * drive - .51f * travel.x) * stride;
    float pitch = -.062f - (.213f * drive + .055f) * stride - .19f * impact
                  - .24f * burst - air * (.24f * rise + .09f * fall + .57f * dive);
    float bank = -.23f * g.lean - .052f * load * stride;
    twist += air * (.18f * lead * rise + .046f * flutter);
    pelvis -= air * lead * .22f * (1 - touchdown);
    if (g.rotorHeat > .01f && !hanging && g.ride < 0) {
        // Lean against the continuous drive. The left shoulder yields
        // briefly with each shot, even with both normal guns stowed.
        const float kick = rotaryKick(g);
        pitch += .068f * kick - .144f * g.rotorHeat;
        twist -= .13f * g.rotorHeat + .082f * kick;
    } else if (g.weapon) {
        const float recoil = g.rightOnly() ? -g.recoil() : g.recoil() - ease(g.altShotFX / .16f);
        twist = .56f * twist - .109f * recoil;
        pitch += .061f * abs(recoil);
    }

    // Drop the bracing shoulder and open the firing side.
    const float brace = g.rightOnly() ? -1.f : 1.f;
    float skid = .006f * sinf(47.f * g.time);
    hips = glm::mix(hips, vec3(.049f + .038f * g.lean, .213f + skid, -.141f), slide);
    pitch = std::lerp(pitch, .39f + .04f * g.lean, slide);
    twist = std::lerp(twist, -.56f * brace, slide);
    bank = std::lerp(bank, -.32f * brace - .11f * g.lean, slide);
    pelvis = std::lerp(pelvis, .38f, slide);
    // Air pressure takes the weight. Bank the entire span around the spine.
    hips = glm::mix(hips, vec3(.053f * g.lean, .996f + .014f * flutter, .159f), wing);
    pitch = std::lerp(pitch, -1.16f + .034f * breath + .074f * g.pitch, wing);
    bank = std::lerp(bank, -.44f * g.lean + .027f * idle, wing);
    twist = std::lerp(twist, -.11f * g.lean, wing);
    pelvis = std::lerp(pelvis, -.046f * g.lean, wing);

    mat3 edge{1};
    if (hanging) {
        vec3 aim = g.haul - g.lip;
        aim.y = 0;
        aim = glm::length(aim) > .001f ? glm::normalize(aim) : forward;
        const mat3 rail = inverse * g.fleet[g.mantle].pose.rot;
        edge = rail * mat3(glm::cross(aim, up), up, -aim);
        const float pull = sinf(climb * tau * .5f);
        hips = glm::mix(hips, edge * vec3(.077f * active - .053f * stepUp * active,
                         .693f + .047f * stepUp - .065f * g.weight - .12f * pull,
                         .106f + .037f * breath - .125f * pull), hold);
        bank = std::lerp(bank, active * (.165f + .18f * stepUp), hold);
        pitch = std::lerp(pitch, -.234f - .64f * pull, hold);
        twist = std::lerp(twist, .15f * active, hold);
        pelvis = std::lerp(pelvis, -.19f * active, hold);
    }
    mat3 deck{1};
    if (g.ride >= 0) {
        const auto &e = g.foes[g.ride];
        deck = inverse * mat3(Y(e.yaw) * X(e.pitch) * Z(e.bank));
        hips = glm::mix(hips, vec3(.089f * sway + .082f * e.bank, .716f - .041f * abs(sway), .042f), ride);
        bank = std::lerp(bank, -.51f * e.bank + .12f * sway, ride);
        pitch = std::lerp(pitch, -.32f - .4f * e.pitch, ride);
        twist = std::lerp(twist, .46f - .15f * sway, ride);
        hips += caught * vec3(-.133f * e.bank - .094f * sway, .062f, .125f);
        bank += .32f * caught * sway;
        pitch -= .38f * caught;
    }

    // Wind the right shoulder toward the opposite hip, drive the cut
    // through the hips first, and let the shoulders follow through.
    const float slash = cutProgress(g);
    if (slash < 1.f) {
        const float amount = ease(slash / .11f) * (1 - ease((slash - .59f) / .37f));
        twist += amount * (.76f - 1.53f * ease((slash - .142f) / .39f));
        pelvis += amount * (.34f - .74f * ease((slash - .086f) / .35f));
        bank += amount * (-.29f + .47f * ease((slash - .22f) / .34f));
        pitch -= amount * (.51f - .65f * ease((slash - .267f) / .283f));
    }

    // Turn the full figure toward the rail even if the player looks aside.
    const float facing = atan2f(edge[2].x, edge[2].z) * hold;
    const mat3 spine = mat3(Y(facing) * Z(bank) * X(pitch) * Y(twist));
    const mat3 belt = mat3(Y(facing + pelvis) * Z(.68f * bank + .044f * stride * load));
    vec3 chest = hips + spine[1] * (.456f + .008f * breath);
    float focus = g.panelFocus();
    if (focus && !g.clinging) {
        vec3 to = inverse * (g.missilePanel() - g.p);
        hips = glm::mix(hips, vec3(0, .448f, .036f), focus);
        chest = glm::mix(chest, hips + .435f * glm::normalize(vec3(to.x, .13f, to.z)), focus);
    }
    pose.hips = hips;
    pose.chest = chest;
    pose.across = spine[0];
    pose.sailNormal = spine[2];
    pose.head = mat3(Y(facing - clamp(facing, -.88f, .88f) + .038f * idle * (1 - pace)) *
                     X(.52f * g.pitch + .17f * pitch + .064f * hold + .014f * breath) *
                     Z(.37f * bank + .011f * idle));

    for (float s : {-1.f, 1.f}) {
        Side &side = s < 0 ? pose.left : pose.right;
        side.hip = hips + belt[0] * (.105f * s);
        float p = g.gait / 5.9f + (s < 0 ? .5f : 0.f);
        p -= floorf(p);
        // Heel passes close under the seat before the shin unfolds. Lift
        // the toe ahead of contact, then lay the whole sole on the deck.
        const float lift = ease((p - .049f) / .232f) * (1 - ease((p - .286f) / .66f));
        const float toe = ease((p - .049f) / .187f) * (1 - ease((p - .32f) / .4f));
        const float heel = ease((p - .61f) / .175f) * (1 - ease((p - .791f) / .155f));
        vec3 running{s * (.122f + lateral * .148f),
                     .096f + lift * (.471f - .227f * lateral),
                     .086f * s * travel.x};
        vec3 ankle = glm::mix(vec3(s * .157f, .096f, -.041f + .095f * s), running, pace);
        // A slow jog still covers the full planted distance. Slowing
        // down changes swing height and leaves the stance velocity alone.
        const float moving = ease(g.speed / 1.35f);
        ankle.x += moving * travel.x * step(p, .024f, .197f);
        ankle.z += moving * travel.z * step(p, .053f, .465f);
        float angle = pace * (.172f * heel - toe * (.937f - .48f * lateral));
        const float high = .5f + .5f * s * lead;
        // Thrust off one boot, drive the other knee, and extend into
        // descent. A burst trails both legs instead of freezing a stride.
        vec3 leap{s * (.164f + .063f * fall),
                  .212f + (.218f + .219f * high) * (1 - fall) - .107f * fall,
                  .31f - .531f * high + .225f * rise * (1 - high)};
        leap.z += .19f * dive + .199f * burst + .033f * s * flutter;
        leap.y += .093f * high * fall + .123f * burst;
        const float freeLeg = g.floor < 0 ? air : 0.f;
        ankle = glm::mix(ankle, leap, freeLeg);
        angle = std::lerp(angle, -.82f + .61f * high + .28f * fall - .39f * burst, freeLeg);
        // Keep a stagger through touchdown even as the stride clock starts
        // advancing again. The existing landing spring absorbs the weight.
        ankle = glm::mix(ankle, vec3(s * .197f, .096f, -.041f + .163f * s), touchdown);
        angle *= 1 - touchdown;
        const float extend = ease(slide * (s > 0 ? 1.21f : 1.f));
        vec3 heelOut = s > 0 ? vec3(.33f, .112f, -.991f) : vec3(-.338f, .114f, -.694f);
        heelOut.y += skid * s + (.078f + .037f * s) * sinf(slide * tau * .5f);
        ankle = glm::mix(ankle, heelOut, extend);
        angle = std::lerp(angle, (s > 0 ? 1.18f : .91f) + 2 * skid, extend);
        ankle = glm::mix(ankle, hips + spine * vec3(s * (.309f - .037f * s * g.lean),
                          -.818f + .03f * s * flutter, -.076f + .028f * s * breath), wing);
        angle = std::lerp(angle, -1.32f + .069f * flutter * s, wing);

        vec3 pole = glm::mix(forward + right * s * (.165f + lateral * .34f),
                             up + right * s * .32f, slide);
        pole = glm::mix(pole, -spine[2] + right * s * .31f, wing);
        if (hanging) {
            // Brace the opposite boot on the next rail down. Swing the
            // free knee over the lip before extending out of the vault.
            const float brace = .5f - .5f * s * (hand ? active : 1.f);
            float liftKnee = ease(climb * 4.f) * (1 - ease((climb - .54f) * 2.4f));
            const vec3 tread(s * .234f, .12f + .077f + .092f, -.309f);
            vec3 tucked = glm::mix(vec3(s * .192f, .082f, .212f + .051f * breath), tread, brace);
            tucked.y += .188f * stepUp + (.336f - .101f * brace) * liftKnee;
            tucked.z += .178f * stepUp - .253f * liftKnee;
            if (g.rung) {
                // A lower bar supports the ball of the foot 77 mm above
                // its centre. At the bottom rung there is only free air.
                const int lowest = g.fleet[g.mantle].climb;
                const bool bar = g.rung < lowest;
                const float weight = bar ? brace * ease((shift - .34f) / .56f) : 0.f;
                tucked = glm::mix(tucked, tread, weight);
                // Sweep the toe behind the next bar on the way up.
                const bool leftBottom = changesRail(g) && g.rung + 1 == lowest;
                const float free = leftBottom ? 1 - ease(shift * 1.85f) : bar ? 0.f : 1.f;
                tucked.z += .196f * stepUp + free * .122f * brace;
                side.support = glm::normalize(glm::mix(up, edge[1], hold));
            }
            side.toeYaw = facing;
            ankle = glm::mix(ankle, edge * tucked, hold);
            angle = std::lerp(angle, -.56f * (1 - brace) + .2f * liftKnee, hold);
            pole = glm::mix(pole, edge * vec3(s * .61f, .24f, -.77f), hold);
        }
        if (g.ride >= 0) {
            ankle = glm::mix(ankle, deck * vec3(s * .108f, .096f, -.04f + .218f * s), ride);
            ankle += caught * (deck[0] * (.32f * g.foes[g.ride].bank + .193f * sway) + .21f * deck[2]);
            angle = std::lerp(angle, 0.f, ride);
        }
        side.ankle = ankle;
        side.kneePole = pole;
        side.pitch = angle;

        const float arm = -s * cosf(phase + .95f);
        side.shoulder = chest + spine * vec3(.207f * s, -.043f, 0);
        // Fold the elbow through the passing pose and allow the fist to
        // clear the hip at the back. The two arms answer the opposite knee.
        vec3 rest{s * (.095f + .014f * idle), -.571f + .018f * breath, -.092f + .026f * s * idle};
        vec3 pump{s * (.091f - .044f * arm + .143f * lateral),
                  -.404f + .254f * arm * arm + .076f * arm,
                  -.087f - .411f * arm * drive + .084f * lateral * s};
        vec3 reach = glm::mix(rest, pump, pace);
        vec3 balance{s * (.234f + .228f * fall), -.198f + (.33f - .437f * high) * rise + .139f * fall,
                     -.043f + (.61f * high - .345f) * (1 - fall) + .045f * flutter};
        balance = glm::mix(balance, vec3(s * .197f, -.106f, .452f - .102f * s), max(burst, dive));
        balance = glm::mix(balance, vec3(s * .402f, -.236f, .08f + .156f * s), touchdown);
        reach = glm::mix(reach, balance, air);
        reach += impact * vec3(s * .199f, -.079f, .114f);
        reach = glm::mix(reach, vec3(s * .465f, -.15f + .151f * sway * s, .174f * s), ride);
        reach = glm::mix(reach, edge * vec3(s * .175f, -.293f + .213f * stepUp, -.236f), hold);
        const float span = glm::length(reach);
        if (span > .632f)
            reach *= .632f / span;
        side.wrist = side.shoulder + reach;
        side.fingers = glm::normalize(reach + forward * .228f);
        side.knuckles = glm::normalize(right * s + up * (.22f + .42f * fall));
        side.elbowPole = glm::mix(right * s * .54f - up * .61f - forward, -up - forward * .47f, wing);
        side.wingTip = side.shoulder + spine * vec3(s * .618f, -.108f, .015f + .026f * flutter * s);
    }
    if (g.floor >= 0) {
        float sink = 0;
        for (auto *limb : {&pose.left, &pose.right}) {
            auto ground = footprint(g, inverse, limb->ankle);
            if (!ground.found)
                continue;
            const float height = limb->ankle.y;
            const float plant = 1 - ease((height - .12f) / .32f);
            const float clearance = soleHeight(limb->pitch) + .001f;
            // Keep the slide's heel down even as the upturned toe clears.
            const float lift = max(0.f, height - std::lerp(.096f, .113f, slide));
            const vec3 target = ground.point + ground.normal * max(height, clearance);
            limb->support = glm::normalize(glm::mix(up, ground.normal, plant));
            limb->ankle = glm::mix(limb->ankle, target, plant);
            if (slide > 0)
                limb->ankle += ground.normal * ((clearance + lift - max(height, clearance)) * slide * plant);
            const vec3 leg = limb->hip - limb->ankle;
            const float horizontal = leg.x * leg.x + leg.z * leg.z;
            // Meet the downhill boot with both hips. A hard drop is a
            // free foot, never a stretched leg pulling the rig apart.
            if (leg.y > 0)
                sink = max(sink, min(.18f, leg.y - sqrtf(max(0.f, .885f * .885f - horizontal))));
        }
        const vec3 drop = up * sink;
        pose.hips -= drop;
        pose.chest -= drop;
        for (auto *limb : {&pose.left, &pose.right}) {
            limb->hip -= drop;
            limb->shoulder -= drop;
            limb->wrist -= drop;
            limb->wingTip -= drop;
            const vec3 delta = limb->ankle - limb->hip;
            const float reach = glm::length(delta);
            if (reach > .89f)
                limb->ankle = limb->hip + delta * (.89f / reach);
        }
    }
    return pose;
}
} // namespace sova
