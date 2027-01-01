// Detached hulls are one-way footholds. Never put a new solid wall in the
// normal transfer lane. The whole fixed-size pool travels with Game snapshots.
bool Game::stressCraft(int id, int side, float warning) {
    if (id <= 0 || id >= int(fleet.size()) || id == boxCraft || floor == id || mantle == id ||
        (peerLive && peerFloor == id))
        return false;
    auto &d = fleet[id];
    if (d.style == 5 || d.supply || d.sheared || d.wreck >= 0 || d.stress > 0)
        return false;
    // A standard fork may lose only one branch. Authored optional aircraft
    // can also break off at their own station, outside the primary route.
    auto clear = [&](int j) {
        return j >= 0 && j < int(fleet.size()) && fleet[j].base.z == d.base.z && fleet[j].wreck < 0 &&
               !fleet[j].stress && !fleet[j].breakaway;
    };
    if (!d.breakaway && !clear(id - 1) && !clear(id + 1))
        return false;
    if (!side)
        side = (seed ^ uint32_t(id + convoy.passed)) & 1 ? 1 : -1;
    d.mounting = 0;
    d.boltTime = 0;
    d.tear = side < 0 ? -1 : 1;
    d.stress = .001f;
    d.stressRate = 1.f / max(.8f, warning);
    return true;
}

bool Game::canRelease(int id) const {
    // Limit this shortcut to ordinary solo campaign legs until mounting
    // damage and the chosen side are represented in the shared protocol.
    if (linked || racing || convoy.active || rules.peaceful || run.stage < 3 || run.stage % 5 == 0 ||
        id <= 0 || id + 1 >= int(fleet.size()) || id == boxCraft)
        return false;
    const auto &d = fleet[id];
    return d.finned() && d.wreck < 0 && !d.supply && !d.stress && !d.sheared && !d.breakaway;
}

void Game::releaseWing(int id) {
    auto &d = fleet[id];
    // Do not withdraw a grip mid-vault. A busy pool delays the release
    // rather than deleting a foothold or shearing off a platform unseen.
    if (mantle == id)
        return;
    int slot = -1;
    for (int n = 0; n < int(sections.size()); ++n)
        if (!sections[n].landable()) {
            slot = n;
            if (!sections[n].live())
                break;
        }
    if (slot < 0)
        return;
    const float sign = float(d.tear);
    auto &s = sections[slot];
    s = {};
    s.kind = Section::Wing;
    s.owner = id;
    s.side = d.tear;
    s.half = {5.45f, .19f, 2.97f};
    s.stall = 2.12f;
    s.pose = d.pose;
    vec3 origin{8.55f * sign, -.94f, .42f};
    s.pose.p = d.pose.world(origin);
    s.old = d.old;
    s.old.p = d.old.world(origin);
    const auto &next = fleet[id + 1];
    // Aerodynamic lift bleeds away on the final approach. A crosswind
    // trims toward the next aircraft but stops short of its centreline.
    float gap = clamp(d.base.z - next.base.z, 20.f, 40.f);
    float drift = clamp((next.base.x - d.base.x - origin.x) * .27f, -3.1f, 3.1f);
    s.glide = {drift, 0, -.38f * gap};
    s.pose.v += vec3(.83f * sign, 3.6f, -1.7f);
    s.spin = {-.08f, .33f * sign, .19f * sign};
    d.sheared = d.tear;
    d.mounting = 0;
    d.boltTime = d.stress = d.stressRate = 0;
    explode(d.pose.world({sign * 5.28f, -2.72f, -2.81f}), 1.7f);
    if (floor == id && section < 0) {
        vec3 local = d.old.local(p);
        if (local.x * sign > 3.1f && local.z < 6) {
            // A runner already on the torn foil inherits its frame. Edge
            // contacts beyond the new cut receive the normal jump window.
            vec3 q = s.old.local(p);
            if (s.contains(q)) {
                q.y = 0;
                p = s.old.world(q);
                section = slot;
            } else {
                floor = -1;
                charged = true;
                hang = max(.18f, rules.coyoteMs / 1000.f);
                velocity.y = max(velocity.y, 3.25f);
            }
        }
    }
}

void Game::shed(int id) {
    auto &d = fleet[id];
    const unsigned key = seed ^ (uint32_t(id + convoy.passed) * 0x9e3779b9u);
    if (d.sheared)
        d.tear = d.sheared;
    if (!d.tear)
        d.tear = key & 1 ? 1 : -1;
    const float side = float(d.tear);
    const float scatter = .84f + float((key >> 8) & 255) * (.32f / 255.f);
    auto detach = [&](Section::Kind kind, vec3 at, vec3 size, vec3 kick, vec3 spin, float stall) {
        // Reclaim already falling litter first. Never evict a usable platform,
        // even in a chain reaction that exceeds the budget.
        Section *slot = nullptr;
        for (auto &s : sections) {
            if (!s.live()) {
                slot = &s;
                break;
            }
            if (!s.landable() && (!slot || s.age > slot->age))
                slot = &s;
        }
        if (!slot)
            return;
        auto &s = *slot;
        s = {};
        s.owner = id;
        s.kind = kind;
        s.side = d.tear;
        s.half = size;
        s.stall = stall;
        s.spin = spin * scatter;
        s.pose = d.pose;
        s.pose.p = d.pose.world(at);
        s.pose.v += kick * scatter;
        s.old = s.pose;
    };
    if (d.heli() && d.breakaway) {
        // The three slung freight pallets separate bottom first. The rear
        // one sinks toward the approach. The top one surfs into the merge.
        // Leave lateral clearance for the intact low branch the whole time.
        detach(Section::Cargo, {0, -3.03f, .52f}, {1.94f, .7f, 1.95f},
               {2.1f * side, 1.43f, 4.65f}, {.11f, -.21f * side, -.12f * side}, 1.78f);
        detach(Section::Cargo, {0, -1.51f, 0}, {2.1f, .69f, 2.05f},
               {2.72f * side, 1.65f, -.35f}, {.065f, .15f * side, .11f * side}, 2.12f);
        detach(Section::Cargo, {0, .025f, -.52f}, {2.06f, .68f, 2.21f},
               {3.04f * side, 2.12f, -7.8f}, {-.084f, .22f * side, .12f * side}, 2.42f);
        return;
    }
    // Two ejection velocities unfold the cargo along the flight path. A
    // sheared wing keeps its lift longest and carries a runner into the gap.
    const float length = d.compact() ? 1.45f : 4.25f;
    const float depth = d.compact() ? 1.32f : 2.14f;
    detach(Section::Cargo, {0, -.45f, length}, {2.05f, .66f, depth}, {-side * .84f, 1.4f, 2.8f},
           {.11f, -.3f * side, -.12f * side}, 1.44f);
    detach(Section::Cargo, {0, -.08f, -length}, {2.13f, .58f, depth}, {side * 1.42f, 2.5f, -4.54f},
           {-.08f, .26f * side, .11f * side}, 1.82f);
    if (!d.compact() && !d.sheared)
        detach(Section::Wing, {8.2f * side, -.86f, .4f}, {5.14f, .19f, 2.29f}, {2.8f * side, 1.6f, -6.75f},
               {-.08f, .33f * side, .19f * side}, 2.25f);
}

void Section::advance() {
    old = pose;
    age += timestep;
    if (age > stall + 1.75f) {
        owner = -1;
        return;
    }
    const float u = ease((age - stall) / .56f);
    // Air drag acts on motion relative to the convoy. World drift at cruise
    // stays common to the runner and the pieces, including after a rebase.
    vec3 speed = pose.v - wind;
    const float g = kind == Wing ? 2.85f : 5.85f;
    vec3 acc(-.35f * speed.x, -std::lerp(g, 21.f, u), 1.55f - .16f * speed.z + u * 6.f);
    if (glide.z < 0 && age < stall) {
        float a = ease(age / .79f);
        acc = {(glide.x - speed.x) * a * 2.3f, -2.68f, (glide.z - speed.z) * a * 3.1f};
        spin = {(.08f - pose.pitch) * 2.6f, -.035f * side, (-.05f * side - pose.roll) * 3.6f};
    }
    pose.p += (pose.v + acc * (.5f * timestep)) * timestep;
    pose.v += acc * timestep;
    pose.pitch += (spin.x - 1.74f * u) * timestep;
    pose.yaw += spin.y * (1.f + u) * timestep;
    pose.roll += (spin.z - side * 2.65f * u) * timestep;
    pose.rot = mat3(Y(pose.yaw) * X(pose.pitch) * Z(pose.roll));
}

vec3 Game::deckMotion(int id, vec3 point, bool previous) const {
    // At a jump point we know the previous foot position. At detonation we
    // know its new position. In either direction include the rotating lever arm.
    auto delta = [&](const Pose &old, const Pose &pose) {
        return previous ? point - old.world(pose.local(point)) : pose.world(old.local(point)) - point;
    };
    if (section >= 0 && sections[section].owner == id)
        return delta(sections[section].old, sections[section].pose);
    return delta(fleet[id].old, fleet[id].pose);
}

#include "crossing.inc"

void Game::advanceSections() {
    crossing::approach(*this);
    // Arm on approach, never on a wall clock or while the player waits
    // at spawn. In co-op the first arrival triggers the shared crossing.
    if (!convoy.active && run.stage == 10 && fleet.size() > 6 && fleet[5].breakaway) {
        const auto &sling = fleet[5];
        const float leader = linked && !team.sections && peerLive ? min(peerPos.z, p.z) : p.z;
        const float distance = leader - sling.pose.p.z;
        if (!sling.stress && sling.wreck < 0 && distance < 44.f && distance > 12.f)
            stressCraft(5, fleet[6].base.x > sling.base.x ? 1 : -1, 1.42f);
    }
    if (linked && (crossingStarted || (run.stage == 10 && eventOwner() == 5 && fleet[5].stress > 0)))
        eventTicks = min(eventTicks + 1, eventLimit);
    for (auto &s : sections) {
        if (!s.live())
            continue;
        if (s.kind == Section::Courier)
            crossing::advance(*this, s);
        else
            s.advance();
    }
    if (section >= 0) {
        const auto &s = sections[section];
        if (floor < 0 || floor != s.owner)
            section = -1;
        else if (!s.landable()) {
            // Toss the runner clear as the section rolls over. Carry the
            // actual lateral velocity, retain a short jump window and reset
            // the dash. Never pin a grounded runner to a piece in free fall.
            carry = deckMotion(floor, p, false) / timestep - wind;
            carry.y = 0;
            velocity.y = s.kind == Section::Courier ? 12.65f : 9.6f;
            charged = true;
            hang = max(.18f, rules.coyoteMs / 1000.f);
            floor = section = -1;
            takeoffFX = .24f;
            flags |= Spring;
        }
    }
    for (int id = 0; id < int(fleet.size()); ++id) {
        auto &d = fleet[id];
        if (!d.stress && d.boltTime > 0) {
            d.boltTime = max(0.f, d.boltTime - timestep);
            if (!d.boltTime)
                d.mounting = 0;
        }
        if (d.wreck >= 0)
            d.wreck += timestep;
        else if (d.stress > 0) {
            if (d.stress == .001f)
                flags |= Stress;
            const float previous = d.stress;
            d.stress = min(1.f, d.stress + timestep * d.stressRate);
            if (previous < .58f && d.stress >= .58f)
                flags |= Snap;
            if (d.stress >= 1) {
                if (d.mounting)
                    releaseWing(id);
                else
                    wreckCraft(id);
            }
        }
    }
}

// Co-op has separate clocks and the first pose may arrive after an outage.
// Join the event at the sender's phase once. Never move a live surface under
// the local runner after arming. Downed pilots instead follow every update
// while their physics is paused, so reviving cannot restart a spent event.
void Game::catchUpEvent(int ticks) {
    const int id = eventOwner();
    if (!linked || id < 0 || hasAirBattle() || ticks <= eventTicks || ticks > eventLimit || won ||
        (!dead && (eventTicks || section >= 0 || (id == 5 && (floor == id || mantle == id)))))
        return;
    if (id == 5 && fleet[id].wreck >= 0 && !eventTicks)
        return;

    // Replay only this encounter, in our formation frame. No runner, enemies,
    // inventory, particle or damage state from the other client is imported.
    Game scene;
    scene.run.stage = run.stage;
    scene.seed = seed;
    scene.floor = -1;
    scene.fleet.resize(7);
    auto &source = scene.fleet[id];
    source = fleet[id];
    source.stress = source.stressRate = 0;
    source.wreck = -1;
    scene.fleet[id + 1] = fleet[id + 1];
    for (int n = ticks - 1; n >= 0; --n) {
        scene.time = time - n * timestep;
        source.update(scene.time);
        scene.p = source.pose.p + vec3(0, 0, 30);
        scene.advanceSections();
    }
    if (id == 3)
        crossingStarted = scene.crossingStarted;
    else
        fleet[id] = source;
    eventTicks = ticks;
    for (auto &s : sections)
        if (s.owner == id)
            s = {};
    for (const auto &incoming : scene.sections) {
        if (!incoming.live() || incoming.owner != id)
            continue;
        for (auto &s : sections)
            if (!s.live()) {
                s = incoming;
                break;
            }
    }
}

void Game::sectionContact(vec3 from, int oldSection) {
    int selected = -1;
    float first = 2.f;
    for (int n = 0; n < int(sections.size()); ++n) {
        const auto &s = sections[n];
        if (!s.landable() || abs(p.z - s.pose.p.z) > 10.f)
            continue;
        vec3 a = s.old.local(from), b = s.pose.local(p);
        if (!s.contains(b))
            continue;
        if (n == oldSection && abs(b.y) < .44f) {
            selected = n;
            break;
        }
        // Sweep each moving top in its own frame. Keep the earliest hit
        // when two ejected platforms overlap, never snap up from underneath.
        if (a.y < -.012f || b.y > .003f || a.y <= b.y)
            continue;
        float t = sat(a.y / (a.y - b.y));
        if (t < first && s.contains(glm::mix(a, b, t), .012f)) {
            first = t;
            selected = n;
        }
    }
    if (selected < 0)
        return;
    const auto &s = sections[selected];
    vec3 q = s.pose.local(p);
    q.y = 0;
    p = s.pose.world(q);
    if (oldSection == selected)
        floor = s.owner;
    land(s.owner, p.y);
    section = selected;
}
