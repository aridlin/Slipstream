#include "flight.hpp"
#include "formation.hpp"

void Game::stage(Run campaign, int mode) {
    generate(campaign.nextSeed(), mode);
    formation::arrange(*this, campaign.stage);
    run = campaign;
    run.peaceful = rules.peaceful;
    run.quietFlight = rules.enemiesPct < 50;
    weather = forecast(run.stage);
    run.newLeg();
    // Vary the rounding phase between later legs. At 1% density, a
    // short route should still see occasional threats across a campaign.
    // The first three combat introductions keep the midpoint phase.
    if (run.stage > 5 && run.stage < stages)
        enemyFraction = (50 + 37 * (run.stage - 5)) % 100;
    if (run.sideJob() != Run::Rewire)
        boxCraft = -1;
    if (run.stage >= 4) {
        int count = 0;
        for (auto &ship : fleet)
            if (ship.style == 4 && count++ < run.stage - 3)
                ship.style = 6;
    }
    syncHands();
    extra = run.has(Booster);
    echoReady = run.stage > interval;
}
void Game::explode(vec3 at, float scale) {
    sparks[shard++ % sparks.size()] = {at, 0, scale};
    flags |= Blast;
    if (scale >= 1.6f)
        flags |= Detonation;
}
Enemy *Game::spawn(int type, float side, float seconds, bool incoming) {
    if (rules.peaceful)
        return nullptr;
    for (auto &e : foes)
        if (!e.hp && e.flyTime <= 0) {
            if (rocket.target >= 0 && &foes[rocket.target] == &e)
                rocket.target = -1;
            // Never transfer a cable to a replacement craft.
            if (harpoonTarget >= 0 && &foes[harpoonTarget] == &e)
                releaseHarpoon();
            // A new hull in a recycled slot can enter an existing burst.
            flakHits &= ~(1u << (&e - foes.data()));
            e = {};
            e.kind = type;
            e.side = side;
            e.duration = type == Kite      ? max(4.24f, seconds)
                         : type == Dart    ? 5.4f
                         : type == Gunship ? 2.72f
                                           : seconds;
            e.hp = e.plating();
            e.start = e.pos = p + vec3(side * (type == Dart ? 10.f : 14.f),
                                       type == Kite       ? 3.5f
                                       : type == Splitter ? 8.f
                                                          : 6.f,
                                       -(type == Dart ? 59.f : 39.f));
            e.yaw = 3.14159f;
            if (type == Gunship) {
                e.start = e.pos = p + vec3(side * 24.f, 10.f, -32.f);
                e.yaw = side * .16f;
                e.shot = e.aim = p;
            }
            if (incoming)
                approach(e);
            return &e;
        }
    return nullptr;
}
namespace {
bool clearReach(const Game &g, vec3 point);
}
bool Game::inReach(const Enemy &e) const {
    return e.hp > 0 && !e.mounted() && e.mountable() && ride < 0 && mantle < 0 && floor < 0 &&
           glm::distance(p, e.pos) < radius() && p.y > e.pos.y - (e.kind == Dart ? 1.4f : .58f) &&
           clearReach(*this, e.pos);
}
namespace {
// A fast-moving target should still be catchable as it crosses the reticle.
// Inside a metre, accept a glancing pass without a last-frame camera snap.
bool canSnag(const Game &g, vec3 point, float reach) {
    if (g.dead || g.won || g.floor >= 0 || g.mantle >= 0 || g.ride >= 0)
        return false;
    vec3 hand = point - g.p - vec3(0, 1.41f, 0);
    float d = glm::length(hand);
    return d < reach && (d < 1.25f || glm::dot(hand, g.sight()) > d * .51f) && clearReach(g, point);
}
} // namespace

bool Game::grabbable(const Enemy &e) const {
    if (!canClimb() || e.pattern == Enemy::Pursuer) return false;
    if (e.kind == Gunship)
        return e.hp > 0 && e.pilot && !e.stolen && unhook <= 0 && e.arrival <= 0 &&
               canSnag(*this, e.pos + mat3(Y(e.yaw)) * vec3(-1.7f * e.side, -.24f, .48f), radius(1.65f));
    return e.hp > 0 && !e.mounted() && (e.kind == Hornet || e.mountable()) && canSnag(*this, e.pos, radius());
}
bool Game::recoverable(const Wreckage &part) const {
    if (!canClimb() || part.age >= 3.f || floor >= 0 || mantle >= 0 || ride >= 0 || dead || won)
        return false;
    return part.catchWindow > 0 || canSnag(*this, part.pos, scrapReach());
}

// Several drops can cross a free hand on the same pass. Only the popup
// accumulates. Each wreck pays once, even across an automatic RPG refill.
static void creditScrap(Game &g, vec3 at, int amount) {
    g.lootAmount = amount + (g.lootFX > .20f ? g.lootAmount : 0);
    if (g.run.salvage(amount))
        g.reloadFX = 1.1f;
    g.lootPoint = at;
    g.lootFX = .42f;
}

void Game::collect(vec3 at, int amount) {
    creditScrap(*this, at, amount + int(run.has(Bloodhound)));
    flags |= Board;
}
void Game::mergeHits() {
    for (auto &e : foes) {
        int id = e.encounter;
        // Never pull the floor out from under a boarding player.
        if (id < 0 || !allyHits[id] || e.hp <= 0 || (ride >= 0 && &foes[ride] == &e))
            continue;
        int remaining = max(0, e.plating() - inflicted[id] - allyHits[id]);
        if (remaining >= e.hp) continue;
        e.hp = remaining;
        e.hit = .12f;
        if (!remaining) {
            // Clear the threat without awarding another kill or spawning
            // another local pickup for a kill made by our partner.
            if (team.other.role == Team::Pilot && team.other.id == id && e.kind == Gunship)
                continue;
            explode(e.pos, e.kind == Cathedral ? 4.f : 1.2f);
            if (e.kind == Cathedral) {
                wreckBoss=e;
                bossDown = true;
                finaleFX = 2.15f;
            }
        }
    }
}
void Game::destroy(Enemy &e, bool inHand) {
    if (linked && e.encounter >= 0)
        inflicted[e.encounter] = e.plating();
    if(e.kind==Cathedral) {
        wreckBoss=e;
        bossDown=true;
        finaleFX=2.15f;
        for(int k=-3;k<=3;k++) explode(e.pos+vec3(k*2.f,cosf(k*2.f),.6f*k*k),k?2.45f:4.f);
    }
    ++run.kills;
    if (run.kit == Run::BlackBox)
        pulseCD = 0;
    if (e.kind != Dart && e.kind != Gunship && e.kind != Cathedral)
        ++run.drones;
    e.hp = 0;
    hitFX = .19f;
    flags |= Kill;
    explode(e.pos, e.kind == Gunship ? 2.75f : inHand ? .38f : e.kind == Hornet ? .74f : 1.04f);
    if (inHand) {
        collect(grabPoint, 3 + int(run.kit == Run::Leech));
        return;
    }
    if (run.kit == Run::Leech)
        creditScrap(*this, e.pos, 1);
    // Engines break free with some lateral momentum, then descend through
    // the oncoming flight path. Cash never drops from a wreck.
    vec3 drift = (p - e.pos) * .32f;
    drift.y = 3.65f;
    parts[nextPart++ % parts.size()] = {e.pos, drift, 0, e.kind};
}
void Game::scavenge(Input i) {
    lootFX = max(0.f, lootFX - timestep);
    lootPoint += wind * timestep;
    const bool bareLeft = !weapon && i.fire && !i.grab;
    const bool reaching = grabHands(i) != 0;
    Wreckage *nearest = nullptr;
    float distance = 1e5f;
    for (auto &part : parts) {
        if (part.age >= 3.f)
            continue;
        part.age += timestep;
        part.drift.y -= 4.65f * timestep;
        part.pos += (part.drift + wind) * timestep;
        if (reaching && recoverable(part)) {
            collect(part.pos, part.kind == Gunship ? 3 : part.kind == Hornet ? 1 : 2);
            part.age = 3.f;
            float d = glm::distance(p + vec3(0, 1.4f, 0), part.pos);
            if (d < distance) {
                distance = d;
                nearest = &part;
            }
        }
    }
    if (nearest) {
        leftSnag = bareLeft;
        lootPoint = nearest->pos;
        return;
    }
    if (!reaching || ride >= 0 || lootFX > .25f)
        return;
    // Prefer the closest approach to the centre of the screen when two
    // live chassis overlap. Holding the free hand through a leap buffers the catch.
    int target = -1;
    float score = 1e5f;
    for (int k = 0; k < int(foes.size()); ++k) {
        const auto &e = foes[k];
        if (!grabbable(e))
            continue;
        vec3 delta = e.pos - p - vec3(0, 1.4f, 0);
        float cost = glm::length(delta) - .72f * glm::dot(delta, sight());
        if (cost < score) {
            score = cost;
            target = k;
        }
    }
    if (target < 0)
        return;
    auto &e = foes[target];
    clinging = true;
    leftSnag = bareLeft;
    tearing = !bareLeft && i.fire && e.kind == Hornet;
    const float side = leftReach() ? -1.f : 1.f;
    tether = mat3(Y(yaw)) * (e.kind == Hornet ? vec3(side * .32f, 1.81f, -.71f)
                                              : vec3(side * .23f, e.kind == Kite ? 2.16f : 2.06f, -.74f));
    grabPoint = e.pos - vec3(0, .24f, 0);
    rideOn(target);
}

void Game::wreckCraft(int id) {
    auto &d = fleet[id];
    if (d.style == 5 || d.wreck >= 0)
        return;
    d.wreck = 0;
    shed(id);
    explode(d.pose.p, 2.4f);
    if ((floor != id || section >= 0) && mantle != id)
        return;
    resetClimb();
    floor = mantle = -1;
    slideTime = 0;
    atBox = pulling = false;
    hands = 0;
    hang = .24f;
    grace = .22f;
    charged = true;
    velocity.y = max(velocity.y, 3.25f);
    carry = {};
    grip = 0;
}

namespace {
// Sweep a segment in the aircraft's frame. Hands and newly fired rounds
// start in the current pose. In-flight rounds start in the previous one.
float hullContact(const Craft &d, const Pose &start, vec3 from, vec3 to, float padding) {
    vec3 a = start.local(from);
    vec3 b = d.pose.local(to);
    if (min(a.z, b.z) > 14 || max(a.z, b.z) < (d.style == 5 ? -34.f : -14.f) ||
        min(a.x, b.x) > 14 || max(a.x, b.x) < -14)
        return 2;
    auto inside = [&](float t) {
        auto q = glm::mix(a, b, t);
        auto c = profile(d.hull(), q.x, q.z);
        for (int j = 0; j < c.n; ++j)
            if (q.y >= c.parts[j].lo - padding && q.y <= c.parts[j].hi + padding)
                return true;
        return false;
    };
    int steps = clamp(int(ceilf(glm::distance(a, b) / .04f)), 1, 64);
    float lo = 0;
    for (int j = 0; j <= steps; ++j) {
        float hi = float(j) / steps;
        if (inside(hi)) {
            for (int k = 0; k < 7; ++k) {
                float mid = (lo + hi) * .5f;
                if (inside(mid)) hi = mid;
                else lo = mid;
            }
            return hi;
        }
        lo = hi;
    }
    return 2;
}

bool clearSegment(const Game &g, vec3 hand, vec3 point) {
    for (const auto &d : g.fleet)
        if (d.wreck < 0 && hullContact(d, d.pose, hand, point, 0) < 1.f)
            return false;
    return true;
}

bool clearReach(const Game &g, vec3 point) {
    return clearSegment(g, g.p + vec3(0, 1.41f, 0), point);
}

// Test the deck, wing, rail and fuselage in the banking hull's local frame.
// A burst beside a wingtip can still break the spar.
bool blastTouches(const Craft &d, vec3 at) {
    vec3 q = d.pose.local(at);
    float radius = d.weak() ? 4.1f : 2.2f;
    if (abs(q.z) > 24.f || abs(q.x) > 25.f || abs(q.y) > 14.f)
        return false;
    auto covered = [&](float x, float z, float height) {
        auto sections = profile(d.hull(), x, z);
        for (int j = 0; j < sections.n; ++j)
            if (q.y + height >= sections.parts[j].lo && q.y - height <= sections.parts[j].hi)
                return true;
        return false;
    };
    if (covered(q.x, q.z, radius))
        return true;
    for (float r : {.33f, .66f, .96f})
        for (int i = 0; i < 16; ++i) {
            float a = i * .39269908f;
            if (covered(q.x + radius * r * cosf(a), q.z + radius * r * sinf(a), radius * sqrtf(1 - r * r)))
                return true;
        }
    return false;
}
} // namespace

void Game::detonate(bool manual, Input input) {
    airburstQueued = false;
    if (manual)
        airburstFX = .38f;
    // The impact can destroy the supporting deck and eject a hanging player.
    // Remember how we approached before wreckCraft changes those states.
    const int deck = floor;
    const bool freeToJump = ride < 0 && mantle < 0;
    const bool rising = deck < 0 && velocity.y > 0;
    rocket.active = false;
    rocketJumpWindow = 0;
    blastFX = .32f;
    blastPoint = rocket.pos;
    explode(rocket.pos, 1.65f);
    for (int k = 0; k < int(foes.size()); k++) {
        auto &e = foes[k];
        if (e.hp > 0 && !e.mounted() && k != ride && glm::distance(e.pos, rocket.pos) < blastRadius) {
            if(e.kind==Cathedral) primaryHit(e,10,false);
            else destroy(e);
        }
    }
    for (int i = 0; i < int(fleet.size()); ++i) {
        const auto &d = fleet[i];
        if (d.wreck < 0 && d.style != 5 && blastTouches(d, rocket.pos)) {
            if (!d.tear)
                fleet[i].tear = d.pose.local(rocket.pos).x < 0 ? -1 : 1;
            wreckCraft(i);
        }
    }
    // A close impact at the boots launches vertically. Offset the shot to
    // steer away from the blast, keeping the run or slide already in progress.
    vec3 delta = p - rocket.pos;
    const float range = glm::length(delta);
    const bool airborneBurst = manual && deck < 0 && range < blastRadius;
    const bool quick = airborneBurst && rocket.age <= .075f;
    const float power = quick ? 1.f : 1.f - ease((range - .55f) / (airborneBurst ? blastRadius - .55f : 4.75f));
    if (!freeToJump || (!quick && delta.y < -.35f) || power < .08f)
        return;
    if (deck >= 0) {
        const auto &d = fleet[deck];
        carry = (time > 0 ? deckMotion(deck, p, true) / timestep : d.pose.v) - wind;
        if (power > .70f)
            rocketJumpWindow = .083f * power;
    }
    delta.y = 0;
    const float offset = glm::length(delta);
    const float sprint = glm::length(vec2(velocity.x, velocity.z));
    if (quick) {
        // A fast second press vents the blast under the runner. A held
        // direction aims the kick. With the keys up, follow the existing
        // trajectory, even when the camera is looking the other way.
        vec3 aim = mat3(Y(yaw)) * vec3(input.x, 0, -input.f);
        if (glm::length(aim) < .05f)
            aim = vec3(velocity.x, 0, velocity.z);
        if (glm::length(aim) > .05f) {
            aim = glm::normalize(aim) * (sprint + 10.f);
            velocity.x = aim.x;
            velocity.z = aim.z;
        }
        dashLeft = 0;
        slideLatch = input.dive;
        recoveryFX = .65f;
        if (fallGrace > 0)
            fallGrace = recoveryFX;
    } else {
        if (sprint > 3.f) {
            float boost = power * min(13.f, sprint * .62f) / sprint;
            velocity.x += boost * velocity.x;
            velocity.z += boost * velocity.z;
        }
        if (offset > .30f)
            velocity += delta * (19.8f * power * ease((offset - .30f) / .95f) / offset);
    }
    rocketCarry = .98f * power;
    // Launching as a jump leaves the deck adds its rising impulse. An early
    // jump at the beginning of the draw will already be near its apex.
    const float boost = rising ? min(7.5f, velocity.y + 1.4f) * ease(takeoffFX / .045f) : 0;
    float lift = 14.8f * sqrtf(power) + boost * power;
    if (quick) {
        // At 23 m/s², clear the local deck by five metres even from the end
        // of the fall window. No teleport or automatic steering to a target.
        const float depth = max(0.f, localDeckY() - p.y);
        lift = max(18.5f + boost, sqrtf(46.f * (depth + 5.f)));
    }
    velocity.y = max(velocity.y, lift * (run.kit == Run::JumpCoil ? 1.25f : 1.f));
    speed = glm::length(vec2(velocity.x, velocity.z));
    hang = buffer = slideTime = 0;
    floor = -1;
    grace = max(grace, .12f);
    gliding = diving = false;
    charged = true;
    dashFX = .28f;
    takeoffFX = .24f;
    flags |= Leap | Boost;
}
void Game::missileTick(Input i) {
    constexpr float dt = timestep;
    // A press just after impact can still catch the pressure front once.
    // Finish this grace period before Jump Jets can take a second press.
    if (rocketJumpWindow > 0) {
        if (floor >= 0 || mantle >= 0 || ride >= 0 || velocity.y <= 0)
            rocketJumpWindow = 0;
        else if (i.jump) {
            velocity.y += (run.kit == Run::JumpCoil ? 7.5f : 6.f) * ease(rocketJumpWindow / .065f);
            buffer = rocketJumpWindow = 0;
            flags |= Boost;
        } else
            rocketJumpWindow = max(0.f, rocketJumpWindow - dt);
    }
    rocketFX = max(0.f, rocketFX - dt);
    airburstFX = max(0.f, airburstFX - dt);
    recoveryFX = max(0.f, recoveryFX - dt);
    if (blastFX > 0) {
        blastFX = max(0.f, blastFX - dt);
        blastPoint += wind * dt;
    }
    if (clinging || mantle >= 0) {
        summon = 0;
        airburstQueued = false;
    }
    if (i.rocket && run.airburst && ride < 0 && mantle < 0) {
        if (rocket.active) {
            rocket.pos += wind * dt;
            detonate(true, i);
            return;
        }
        // Two taps during the portal draw are intentional. Finish the
        // catch briskly and burst at release, spending just the one round.
        if (summon > 0 && !airburstQueued) {
            airburstQueued = true;
            if (summon > .18f)
                flags |= Snap;
            summon = min(summon, .048f);
        }
    }
    if (i.rocket && !rocket.active && run.loaded && mantle < 0 && !clinging && !summon &&
        rocketFX < .18f) {
        summon = summonTime;
        started = true;
    }
    if (summon > 0) {
        if (summon > .18f && summon - dt <= .18f)
            flags |= Snap;
        summon = max(0.f, summon - dt);
        if (summon > 0)
            return;
        // The last frame of the catch fixes the aim. Interrupting the
        // gesture earlier to save a fall leaves the round in reserve.
        rocket = {};
        rocket.active = started = true;
        run.loaded = false;
        if (run.salvage(0))
            reloadFX = 1.1f;
        rocketFX = .42f;
        flags |= Fire | Burst;
        vec3 eye = p + vec3(0, eyeHeight(), 0);
        const auto axes = mat3(Y(yaw) * X(pitch));
        // Converge steep shots on the reticle so the left-hand tube never
        // shoves a vertical jump sideways. Keep low flying enemies from
        // stealing a deliberate shot at the deck.
        const bool feet = pitch < -1.02f && (floor >= 0 || takeoffFX > 0);
        const float spread = 1.f - ease((-pitch - .90f) / .46f);
        rocket.pos = eye + axes * vec3(-.205f * spread, -.15f * spread, -.69f);
        rocketHeading = sight();
        // A thin fin or wing can fit entirely between the eye and the
        // muzzle. Check that space before starting the first flight step.
        float obstruction = 2.f;
        for (const auto &d : fleet)
            if (d.wreck < 0)
                obstruction = min(obstruction, hullContact(d, d.pose, eye, rocket.pos, .14f));
        if (obstruction <= 1.f) {
            rocket.pos = glm::mix(eye, rocket.pos, obstruction);
            detonate(airburstQueued, i);
            return;
        }
        // Keep deliberate off-target shots free for airbursts. Only guide
        // launches placed over an incoming enemy's silhouette.
        float best = 1e5f;
        for (int k = 0; !feet && k < int(foes.size()); ++k) {
            const auto &e = foes[k];
            if (e.hp <= 0 || e.mounted() || k == ride)
                continue;
            vec3 delta = e.pos - eye;
            float depth = glm::dot(delta, rocketHeading);
            float miss = glm::length(delta - rocketHeading * depth);
            float cost = miss + .022f * depth;
            if (depth > 0 && depth < 96 && miss < (e.kind == Gunship ? 3.9f : 1.11f) + depth * .095f &&
                cost < best) {
                rocket.target = k;
                best = cost;
            }
        }
    }
    if (!rocket.active)
        return;
    const auto at = rocket.pos;
    const bool launched = rocket.age == 0;
    rocket.age += dt;
    if (rocket.target >= 0) {
        const auto &e = foes[rocket.target];
        vec3 delta = e.pos - at;
        if (!e.hp || rocket.target == ride || glm::dot(delta, rocketHeading) <= .1f)
            rocket.target = -1;
        else
            rocketHeading = glm::normalize(glm::mix(rocketHeading, glm::normalize(delta), .19f));
    }
    vec3 motion = rocketHeading * (dt * 76.f);
    // The muzzle already travelled with the fleet in this tick. A second
    // wind step would put a downward shot half a metre in front of our feet.
    if (!launched)
        rocket.pos += wind * dt;
    rocket.pos += motion;
    rocket.count = min(rocket.count + 1, int(rocket.path.size()));
    for (int k = rocket.count - 1; k > 0; --k)
        rocket.path[k] = rocket.path[k - 1] + wind * dt;
    rocket.path[0] = rocket.pos;
    if (airburstQueued) {
        detonate(true, i);
        return;
    }
    // Compare every candidate against the original segment. Shortening it
    // in the loop can shift the next hull test behind the previous tick.
    float impact = rocket.age >= 1.37f ? 1.f : 2.f;
    for (int k = 0; k < int(foes.size()); ++k) {
        auto &e = foes[k];
        if (e.hp <= 0 || e.mounted() || k == ride)
            continue;
        // The module fuses on entering the damage sphere. A grazing pass
        // may cross both sides of that sphere within a single physics tick.
        const float radius = run.airburst ? blastRadius : (e.kind == Gunship ? 3.2f : 1.64f);
        const float back = clamp(glm::dot(rocket.pos - e.pos, rocketHeading), 0.f, dt * 76.f);
        const vec3 nearest = rocket.pos - rocketHeading * back;
        if (glm::distance(e.pos, nearest) < radius)
            impact = min(impact, 1.f - back / (dt * 76.f));
    }
    for (const auto &d : fleet)
        if (d.wreck < 0)
            impact = min(impact, hullContact(d, launched ? d.pose : d.old, at, rocket.pos, .14f));
    if (impact <= 1.f) {
        rocket.pos -= (1.f - impact) * motion;
        rocket.path[0] = rocket.pos;
        detonate();
    }
}
#include "missile.inc"

void Game::rideOn(int index) {
    reel = {};
    ride = index;
    rideTime = panelPose = panelProgress = 0;
    rideGoal = min(int(fleet.size()) - 1, last + 1);
    // Take the first intact aircraft still ahead, even after a late grab.
    while (rideGoal < int(fleet.size()) - 1 &&
           (fleet[rideGoal].wreck >= 0 || fleet[rideGoal].pose.p.z > p.z - 4))
        rideGoal++;
    Enemy &e = foes[ride];
    e.entry = e.pos;
    mountPoint = p;
    const float gap = p.z - fleet[rideGoal].pose.p.z;
    // The short route still leaves a half-second reaction window once
    // hands settle. The clock keeps running for the whole missile ride.
    rideLength = e.kind == Dart ? clamp(gap / 17.f, 1.82f, 2.14f) : clamp(gap / 31.f, .63f, 1.65f);
    if (e.kind == Dart || e.kind == Gunship) {
        rideBuffer = summon = 0;
        airburstQueued = false;
    }
    if (e.kind == Gunship) {
        e.boarded = true;
        e.muzzle = e.volley = e.detachTime = e.stagger = 0;
        e.locked = false;
        e.pistol = .84f;
        tether = vec3(e.yaw + std::remainder(yaw - e.yaw, 6.283185f), pitch, 0);
        started = true;
        ++run.rides;
    }
    if (e.mountable()) {
        ++run.rides;
        extra = true;
    }
    flags |= Board;
    charged = true;
    hang = buffer = 0;
    gliding = diving = false;
    dashLeft = 0;
    floor = mantle = -1;
    velocity = {};
    carry = {};
    kicked = false;
}
#include "cathedral.inc"
void Game::rideTick(Input i) {
    rideTime += timestep;
    auto &e = foes[ride];
    if (e.kind == Cathedral) {
        coreTick(e, i);
        return;
    }
    if (e.kind == Gunship) {
        cabinTick(e, i);
        return;
    }
    if (e.kind == Dart)
        extractModule(i);
    float u = sat(rideTime / rideLength);
    auto &deck = fleet[rideGoal];
    float h = e.kind == Kite ? .39f : .34f;
    // Approach a conventional tail to one side of the fin.
    float lane = deck.finned() ? e.side * .95f : 0.f;
    vec3 end = deck.pose.world({lane, clinging ? 2.85f : 1.02f, deck.compact() ? .72f : 3.72f});
    vec3 start = e.entry + wind * rideTime;
    e.pos = glm::mix(start, end, u) + vec3(0, 3.8f * sinf(u * 3.141593f), 0);
    e.yaw = atan2f(start.x - end.x, start.z - end.z);
    e.pitch = .25f * cosf(u * 3.14159f);
    e.bank = e.side * .4f * sinf(6.28318f * u);
    vec3 destination = e.pos + vec3(0, h, 0);
    if (clinging) {
        // The wrist stays pinned under the chassis while the legs swing
        // out in a bank. The approach blends from the actual jump point.
        float swing = sinf(rideTime * 10.f) * (1.f - u);
        destination = e.pos - tether + vec3(.14f * e.bank + .066f * swing, .041f * swing, .074f * swing);
        grabPoint =
            e.pos - mat3(Y(e.yaw) * X(e.pitch) * Z(e.bank)) * vec3(0, e.kind == Hornet ? .16f : .24f, 0);
        if ((leftSnag ? i.grab : i.fire) && e.kind == Hornet)
            tearing = true;
    }
    auto goal = glm::mix(mountPoint + wind * rideTime, destination, ease(rideTime / .135f));
    p = rideContact(goal);
    e.pos += p - goal;
    if (clinging)
        grabPoint += p - goal;
    speed = glm::distance(end, start) / rideLength;
    roll = e.bank * .23f;
    // A deliberate jump takes priority over an FPV rip on the same tick.
    // Reaching the deck and letting go of a grip remain ordinary releases.
    const bool cut = i.jump && u < 1 && e.hp > 0 && (e.kind == Kite || e.kind == Hornet);
    const bool rip = clinging && tearing && rideTime >= .14f;
    // Board can take over the grip from the grab button. Letting go of
    // both releases an underslung rider, even with the cover open.
    const bool holding = (leftSnag ? i.fire : i.grab) || (e.kind == Dart && i.board);
    if (cut || (i.jump && rideTime > .10f) || u >= 1 || (clinging && (!holding || rip))) {
        bool jump = u < 1;
        velocity = jump ? vec3(-sinf(yaw) * 21.f, 10.8f, -cosf(yaw) * 21.f) : vec3(0, -5, -4);
        flags |= Leap;
        ride = -1;
        panelProgress = 0;
        if (cut) {
            katanaFX = katanaTime;
            flags |= Katana;
            grabPoint = e.pos;
        }
        if (cut || rip)
            destroy(e, true);
        else
            e.hp = 0;
        clinging = tearing = false;
        takeoffFX = .24f;
        roll = 0;
        if (jump) {
            dashFX = .2f;
            if (!rip && !cut)
                explode(e.pos, .41f);
        }
    }
}
#include "pursuit.inc"
#include "crew.inc"
#include "lift.inc"
#include "convoy.inc"
#include "primary.inc"
#include "boarding.inc"
#include "raids.inc"
#include "heavy.inc"
void Game::strike(Enemy &e) {
    int id = e.deck;
    bool shield = run.has(Insulator) && dashLeft > 0;
    bool onDeck = id >= 0 && ((floor == id && section < 0) || mantle == id);
    bool direct = glm::distance(p + vec3(0, .84f, 0), e.pos) < (e.kind == Dart ? 3.9f : 2.55f);
    if (!shield && onDeck && canWreck(e, id))
        wreckCraft(id);
    if (!shield && direct)
        hitRunner(e);
    explode(e.pos, e.kind == Dart ? 1.75f : 1.f);
    e.hp = 0;
}
void Game::combat(Input i) {
    constexpr float dt = timestep;
    auto fade = [](float &f) { f = max(0.f, f - timestep); };
    fade(cool);
    fade(altCool);
    fade(altShotFX);
    fade(arcFX);
    altTracer += wind * dt;
    harpoonPoint += wind * dt;
    fade(damage);
    fade(hitCue.remaining);
    fade(hitFX);
    fade(shotFX);
    fade(shotgunFX);
    fade(katanaFX);
    fade(harpoonFX);
    fade(flakFX);
    if (flakFX > 0)
        flakPoint += wind * dt;
    if (arcFX > 0)
        for (int j = 0; j < arcCount; ++j)
            arcs[j] += wind * dt;
    else
        arcCount = 0;
    fade(pulseFX);
    fade(pulseCD);
    fade(rideBuffer);
    fade(unhook);
    fade(moduleFX);
    fade(finaleFX);
    if (reel.latched)
        rideBuffer = 0;
    else if (i.board && ride < 0)
        rideBuffer = .19f;
    tracer += dt * wind;
    for (auto &b : sparks)
        if (b.age < 1.6f) {
            b.age += dt;
            b.p += wind * dt;
        }
    if (dead || won)
        return;
    fade(reloadFX);
    const bool wasRiding = ride >= 0;
    if (!reel.latched)
        scavenge(aboard() ? Input{} : i);
    if (i.board && !breach.pressed && floor<0 && ride<0 && !wasRiding)
        if (int target=hookTarget(); target>=0)
            grappleCore(target);
    breach.pressed=i.board;
    const bool occupied = aboard() || clinging || onCore() || inCabin() || (onMissile() && i.board);
    // A catch made by scavenge already moved with the fleet this step.
    // Start the ride on the next tick, just like boarding from above.
    if (wasRiding && ride >= 0) {
        fade(dashFX);
        fade(padFX);
        fade(perfectFX);
        fade(landingFX);
        fade(takeoffFX);
        rideTick(i);
    }
    Input gear = i;
    if (occupied)
        gear.board = gear.rocket = false;
    missileTick(gear);
    if (gear.board && run.rotary)
        for (auto &e : foes)
            if (inReach(e))
                gear.board = false;
    rotaryTick(gear);
    // Keep the launcher, remote burst and rotary movement, but skip
    // hostile waves, the flagship, EMP and hand weapons.
    if (rules.peaceful || (!weapon && run.stage < 3 && !flakFX))
        return;
    if (lockout() && started) deployBoss();
    if ((weather != Weather::Sunrise || convoy.custom) && convoy.plan[EndlessPlan::Waves] != 3 &&
        run.stage >= 3 && run.stage != stages && started && last >= trigger &&
        last + 1 < int(fleet.size())) {
        float s = (seed + wave) % 2 ? 1.f : -1.f;
        int n = run.stage;
        int type = wave == 0 ? (n == 3   ? Hornet
                                : n == 4 ? Kite
                                : n == 5 ? Dart
                                         : Splitter)
                             : int((wave + seed) % min(4, n - 1));
        if (n == 3 && type > 1)
            type = Kite;
        if (n == 4 && type == Splitter)
            type = Dart;
        if ((n == 4 && wave == 2) || (n == 5 && wave == 1) || (n == 6 && wave == 1))
            type = Gunship;
        // Teach one dodge at a time. Later flights mix supporting roles,
        // varying both the first approach and the response to a fast route.
        if (n >= 7) {
            constexpr int pattern[][5] = {
                {Scythe, Kite, Hornet, Scythe, Gunship}, {Harrier, Hornet, Dart, Kite, Splitter},
                {Winch, Kite, Gunship, Hornet, Dart},    {Gunship, Scythe, Splitter, Kite, Harrier},
                {Dart, Winch, Harrier, Hornet, Gunship}, {Splitter, Harrier, Scythe, Gunship, Winch},
                {Kite, Winch, Scythe, Splitter, Dart},   {Harrier, Gunship, Winch, Dart, Scythe}};
            int part = n <= 9 ? n - 7 : (n - 7 + run.sector()) % 8;
            int beat = wave % 5;
            if (beat && n > 9)
                beat = 1 + (beat - 1 + int((seed >> 4) % 4)) % 4;
            type = pattern[part][beat];
            if (n < 9 && type == Winch)
                type = Hornet;
        }
        if(n>=10 && wave%4==1 && n%2==0) type=Mortar;
        if(n>=11 && wave%4==1 && n%2) type=Relay;
        // Preserve the lead threat on reduced waves, and the original
        // slot order at 100%. Extra escorts arrive on staggered passes.
        const bool heavy = n >= 16 && wave == 0;
        // Interleave blade sweeps with ranged fire on later Redline legs.
        const bool pincer = aggressive() && n >= 12 && wave % 5 == 4;
        const bool wing = pincer || (n == 6 && wave % 2) || (n > 10 && wave == 2) || (n > 20 && wave == 3);
        int escort = convoy.active && convoy.tier >= 4 && wave % max(2, 8 - convoy.tier) == 0;
        int planned = 1 + heavy + wing, count = waveSize(planned + escort);
        auto encounter = [&](int slot, int kind, float side, float duration) {
            if (auto *e = spawn(kind, side, duration, true))
                if (linked && 3 * wave + slot < int(inflicted.size()))
                    e->encounter = 3 * wave + slot;
        };
        if (heavy && count >= 2)
            encounter(1, n % 2 ? Mortar : Relay, -s, 7);
        if (count)
            encounter(0, type, s, (type == Splitter ? 3.9f : 3.05f) - .09f * difficulty);
        if (wing && count >= 2)
            encounter(2, pincer ? (type == Scythe ? Harrier : Scythe) : Hornet, -s, 3.45f);
        for (int j = 0; j < count - planned; ++j) {
            float side = j % 2 ? s : -s;
            if (auto *escort = spawn(Hornet, side, 3.62f + .49f * j, true)) {
                vec3 offset(side * 5.f, 4.f + 2.f * j, -8.f);
                escort->start += offset;
                escort->source += offset;
                escort->pos += offset;
                escort->arrival += .54f + .37f * j;
                escort->arrivalLength = escort->arrival;
            }
        }
        trigger = last + (n == 3 || (run.leg() == 1 && n < 21) ? 3 : 2);
        if (convoy.active && convoy.tier >= 8 && wave % 3 == 2)
            trigger = last + 1;
        wave++;
    }
    if (aboard()) launchCover();
    if (linked) mergeHits();
    if (!occupied && i.pulse && pulseCD == 0 && mantle < 0) {
        // Leave the usual local pulse, damage, loot and cooldown intact.
        if (i.ignite && canPulseEcho())
            pulseEcho();
        pulseFX = .40f;
        pulseCD = (run.has(Capacitor) ? 2.5f : 5.f) * (run.perk(bko::Relay) ? .8f : 1.f);
        flags |= Pulse;
        for (int k = 0; k < int(foes.size()); k++) {
            auto &e = foes[k];
            if (e.hp && !e.mounted() && ride != k && glm::distance(p, e.pos) < pulseRange()) {
                if(e.kind==Cathedral) { primaryHit(e,3,false); continue; }
                if (e.kind == Gunship || e.kind == Kite || e.kind == Mortar) {
                    harm(e, 4);
                    e.hit = .18f;
                    e.stagger = 1.5f;
                    e.volley = e.muzzle = 0;
                    e.locked = false;
                    e.pattern = Enemy::Ordinary;
                } else
                    e.hp = 0;
                if (e.hp <= 0)
                    destroy(e);
            }
        }
    }
    // Each hand retains its own cooldown even when the other gun is stowed.
    const int right = run.rightGun();
    const bool freeHand = !pulling && (right ? hands == 1 : hands == 2);
    if (!occupied && !summon && !rocketFX && (mantle < 0 || freeHand)) {
        const bool rightOnly = right && !run.leftGun();
        if (i.fire && weapon && (rightOnly ? altCool : cool) <= 0 &&
            !(weapon == Harpoon && harpoonFX > harpoonTail))
            primaryFire(weapon, false, rightOnly);
        if (i.altFire && right && !rightOnly && altCool <= 0 && mantle < 0 &&
            !(right == Harpoon && harpoonFX > harpoonTail))
            primaryFire(right, true, true);
    }
    if (flakFX > 0)
        flakTick();
    if (harpoonTarget >= 0 && (foes[harpoonTarget].hp <= 0 || ride >= 0 ||
                               mantle >= 0 || (flags & Burst) || harpoonFX <= harpoonTail))
        releaseHarpoon();
    for (int k = 0; k < int(foes.size()); k++) {
        auto &e = foes[k];
        if (e.flyTime > 0)
            flybyTick(e);
        if (e.hp <= 0 || k == ride)
            continue;
        if (e.pattern == Enemy::Pursuer) {
            coverTick(e);
            continue;
        }
        if (e.arrival > 0) {
            arrivalTick(e);
            continue;
        }
        if (e.kind == Gunship && !e.pilot) {
            crashTick(e);
            continue;
        }
        if (k == harpoonTarget && reelHarpoon(e))
            continue;
        if (e.stagger > 0) {
            fade(e.stagger);
            fade(e.hit);
            e.pos += wind * dt;
            e.start += wind * dt;
            e.aim += wind * dt;
            e.shot += wind * dt;
            continue;
        }
        float old = e.remaining();
        e.age += attackStep();
        fade(e.hit);
        e.start += wind * dt;
        e.aim += wind * dt;
        if(e.kind>=Relay) {
            heavyTick(e);
            if(dead) break;
            continue;
        }
        if (e.kind >= Harrier) {
            specialistTick(e);
            if (dead)
                break;
            continue;
        }
        if (e.kind == Gunship) {
            gunshipTick(e);
            if (dead)
                break;
            continue;
        }
        if (e.kind == Dart) {
            // A buffered catch in the last tick wins over the nose
            // collision. Still test again after advancing into reach.
            if (rideBuffer > 0 && inReach(e)) {
                rideOn(k);
                continue;
            }
            missileApproach(e);
            if (dead)
                break;
            if (rideBuffer > 0 && inReach(e)) {
                rideOn(k);
                rideBuffer = 0;
            }
            continue;
        }
        float left = e.remaining(), u = sat(e.age / e.duration);
        if (!e.locked) {
            const bool decoy = e.kind == Hornet && echoTarget();
            e.aim = (decoy ? echo.p : p) + vec3(0, .82f, 0);
            if (left < .72f) {
                e.locked = true;
                e.deck = decoy ? -1 : floor >= 0 ? floor : mantle;
                if (!decoy)
                    e.aim += aggressive() ? lead(left * .86f) : vec3(velocity.x, 0, velocity.z) * .18f;
            }
        }
        // Curving approach, then a short committed pass. A late move lets
        // the pilot evade. Jumping also decouples the deck from the strike.
        float arc = sinf(u * 3.14159265f);
        vec3 drift(e.side * arc * 5.7f * cosf(u * 6.28318f),
                   arc * (e.kind == Kite     ? -1.6f
                          : e.kind == Hornet ? 1.7f
                                             : 0.f),
                   0);
        if (aggressive() && e.kind != Kite) {
            // A lateral break ends before the strike so its final line
            // remains readable and can still be parried with EMP.
            drift.x += e.side * 6.4f * sinf(13.f * u) * ease(u / .23f) * ease((.77f - u) / .2f);
            drift.y -= 2.8f * sinf(8.f * u) * arc;
        }
        vec3 next = glm::mix(e.start, e.aim, u) + drift;
        vec3 travel = next - e.pos - wind * dt;
        e.yaw = atan2f(-travel.x, -travel.z);
        e.bank = e.side * .48f * sinf(9 * u);
        e.pitch = clamp(atan2f(travel.y, glm::length(vec2(travel.x, travel.z))), -.6f, .6f);
        e.pos = next;
        if (e.kind == Splitter && old > 1.85f && left <= 1.85f) {
            for (float side : {1.f, -1.f}) {
                if (auto *child = spawn(Hornet, side, 2.1f + side * .31f))
                    child->start = child->pos = e.pos + vec3(side * .76f, -.35f, 0);
            }
            e.hp = 0;
            explode(e.pos, .75f);
            continue;
        }
        if (rideBuffer > 0 && inReach(e)) {
            rideOn(k);
            rideBuffer = 0;
            continue;
        }
        if (left <= 0)
            strike(e);
        if (dead)
            break;
    }
}
void Game::rescue() {
    team.seat = {};
    team.bridge = false;
    team.mount = team.pull = 0;
    team.calling = false;
    reel = {};
    dead = false;
    rescueFX = 1.25f;
    int j = last;
    while (j > 0 && (fleet[j].wreck >= 0 || fleet[j].stress > 0))
        j--;
    // If every previous deck was destroyed, skip the entire wreck line.
    // The final carrier cannot be wrecked.
    while (j + 1 < int(fleet.size()) && (fleet[j].wreck >= 0 || fleet[j].stress > 0))
        ++j;
    auto &plane = fleet[j];
    // A co-op revive can also follow a fatal hit inside a cabin or on
    // a ladder. Release both ends of those attachments before landing.
    if (inCabin())
        foes[ride].boarded = false;
    resetClimb();
    rideBuffer = rideTime = panelPose = panelProgress = 0;
    panelLatch = slideLatch = false;
    slideTime = slidePose = wingPose = 0;
    gripAge = releaseGrace = repairGrace = 0;
    floor = j;
    mantle = ride = -1;
    clinging = tearing = atBox = pulling = false;
    hands = 0;
    grip = 0;
    land(j, 0);
    // Place a carrier rescue on the open ramp, outside the delivery zone.
    const float z = plane.style == 5 ? 6.f : 0.f;
    p = plane.pose.world({0, roof(plane.hull(), 0, z), z});
    velocity = carry = {};
    yaw = plane.pose.yaw;
    pitch = -.25f;
    damage = 1;
    hitCue = {};
    charged = true;
    kicked = false;
    speed = hang = dashLeft = buffer = roll = 0;
    flags |= Saved;
}
#include "echo.inc"

void Game::step(Input i) {
    echoRange = 0;
    const vec3 echoFrom = p;
    // Sample the position the player actually saw before advancing physics.
    // Allow a short reaction window at flight speed. Do not extend the window
    // from itself or carry it through landing, boarding or stowing a hand.
    for (auto &part : parts) {
        if (part.age >= 3.f) continue;
        if (!canClimb() || floor >= 0 || ride >= 0 || mantle >= 0)
            part.catchWindow = 0;
        else if (canSnag(*this, part.pos, scrapReach()))
            part.catchWindow = .075f;
        else
            part.catchWindow = max(0.f, part.catchWindow - timestep);
    }
    if (linked)
        teamInput(i);
    const int oldLast = last, oldKills = run.kills;
    if (!i.hold)
        breach.holdJump=false;
    if (breach.holdJump)
        i.hold=false;
    moveRunner(i);
    echoTick(echoFrom, i);
    rescueFX = max(0.f, rescueFX - timestep);
    if (!won && !dead)
        combat(i);
    if (linked)
        teamTick();
    if (!won && !dead && started)
        hazards();
    // A catch, board or burst on the last playable tick must resolve first.
    checkFall();
    if (rules.peaceful && !dead && !won && ++scrapTicks >= 144 * scrapSeconds) {
        scrapTicks = 0;
        if (run.scrap < 1000000 && run.salvage(1))
            reloadFX = 1.1f;
    }
    if (!rules.peaceful && dead && run.saves && run.hearts > 0) {
        run.saves--;
        rescue();
    }
    if (!convoy.active)
        run.checkContracts(perfects, climbed, grabs, springs, dashes, reserves);
    style.tick(*this, oldLast, oldKills);
    if (convoy.active)
        convoyTick();
}
