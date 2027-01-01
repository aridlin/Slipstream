// The indicator and contact resolver use the same local-space hand query.
// A preview can see the next sling before takeoff but cannot cause a grab.
Game::Hold Game::findHold(int id, vec3 b, vec3 f, bool anticipate) const {
    const auto &d = fleet[id];
    if (!canClimb() || d.wreck >= 0 || grace > 0 || id == floor)
        return {};
    vec3 facing = glm::transpose(d.pose.rot) * vec3(-sinf(yaw), 0, -cosf(yaw));
    const float radius = rules.reach(holdRadius());
    if (d.climb && b.z >= 3.55f && b.z < 28 && facing.z < -.16f) {
        float x = clamp(b.x, -2.36f, 2.36f);
        for (int k = 0; k <= d.climb; ++k) {
            vec3 e(x, Craft::rungY(k), k ? 4.06f : 3.74f);
            float dy = e.y - b.y;
            float dxz = glm::length(vec2(e.x - b.x, e.z - b.z));
            if (dy < .07f || dy > 2.55f || dxz > radius)
                continue;
            return {id, k, e, {x, .025f, 2.53f}, floor < 0};
        }
        if (anticipate && b.y < .1f && b.y > Craft::bottom(d.climb) - 2.5f) {
            int k = clamp(int(roundf((-b.y - 1.6f) / 1.42f)), 1, d.climb);
            return {id, k, {x, Craft::rungY(k), 4.06f}, {x, .025f, 2.53f}, false};
        }
        return {};
    }
    if (floor >= 0 || velocity.y >= 3.6f || glm::dot(f, facing) < -.3f ||
        (d.finned() && touchesFin(b)))
        return {};
    // Search from the body outward. A back face or underside must never
    // give access to a hold on the far side of the solid.
    int hull = d.hull();
    auto probe = [&](vec3 dir) -> Hold {
        for (float t = .025f; t <= radius + .15f; t += .15f) {
            vec3 e = b + dir * min(radius, t);
            if (d.finned() && touchesFin(e))
                break;
            float top = footSurface(hull, e);
            if (top < -20) {
                // A vertical post has no walkable top at ramp height.
                // It must still hide the ramp on the far side.
                Slab wall;
                if (hull == 5 && intersects(hull, e, wall))
                    break;
                continue;
            }
            if (hull == 5 && top == 0 && e.z <= 4.6f)
                break;
            float dy = top - b.y;
            if (dy < .1f)
                continue;
            if (dy > 2.52f || (dy > 2.16f && velocity.y < -15.f))
                break;
            auto col = profile(hull, e.x, e.z);
            bool under = false;
            for (int j = 0; j < col.n; ++j) {
                auto p = col.parts[j];
                under |= p.hi == top && p.lo > b.y + 1.74f;
                under |= !p.walk && p.hi > b.y + .12f && p.lo < b.y + bodyHeight;
            }
            if (under)
                break;
            vec3 inside = e + dir * clamp(.38f + speed * .032f, .53f, 1.14f);
            float upper = footSurface(hull, inside);
            if (upper < top - .48f || upper > top + .81f)
                continue;
            e.y = top;
            inside.y = upper;
            if (!clearVault(d, e, inside))
                break;
            return {id, 0, e, inside, true};
        }
        return {};
    };
    auto hold = probe(f);
    if (!hold.ready && glm::dot(f, facing) < .97f) {
        facing.y = 0;
        hold = probe(glm::normalize(facing));
    }
    return hold;
}

Game::Hold Game::nextHold() const {
    if (mantle >= 0 || ride >= 0 || dead || won)
        return {};
    vec3 drift(velocity.x + carry.x, 0, velocity.z + carry.z);
    vec3 dir = glm::length(drift) > .1f ? glm::normalize(drift) : vec3(-sinf(yaw), 0, -cosf(yaw));
    Hold preview;
    const float reach = rules.reach(holdRadius());
    for (int id = 0; id < int(fleet.size()); ++id) {
        const auto &d = fleet[id];
        vec3 b = d.pose.local(p);
        if (!nearHull(d, b, reach) && !(d.climb && abs(b.x) <= 18.f && b.z >= 3.55f && b.z < 28.f))
            continue;
        vec3 f = glm::transpose(d.pose.rot) * dir;
        f.y = 0;
        auto h = findHold(id, b, glm::normalize(f), true);
        if (h.ready)
            return h;
        if (h.craft == last + 1)
            preview = h;
    }
    return preview;
}

void Game::resetClimb() {
    rung = stepHand = lastButtons = stepQueue = 0;
    shiftTime = 0;
    stepUp = false;
}

void Game::climbTick(Input i) {
    auto &d = fleet[mantle];
    const int buttons = grabHands(i);
    const int other = 3 - stepHand;
    // Buffer the next deliberate reach while the shoulders are rising.
    // Holding both controls still only transfers once.
    if ((buttons & ~lastButtons) & other)
        stepQueue = other;
    if (i.jump || gripPressed(i))
        stepQueue = stepHand;
    lastButtons = buttons;
    buffer = 0;
    gripAge += timestep;
    releaseGrace = buttons ? (weapon ? .16f : .085f) : max(0.f, releaseGrace - timestep);
    if (i.dive || d.wreck >= 0 || gripAge > 6 || (!buttons && releaseGrace <= 0 && !i.jump)) {
        detach();
        return;
    }
    shiftTime = max(0.f, shiftTime - timestep);
    float dx = clamp(lip.x + i.x * timestep * 3.4f, -2.36f, 2.36f) - lip.x;
    lip.x += dx;
    anchor.x += dx;
    haul.x += dx;
    lastLip.x += dx;
    vec3 to = lip + vec3(0, -1.54f, .43f);
    float u = 1 - shiftTime / handTime;
    hook = glm::mix(anchor, to, ease(u));
    hook.z += .072f * sinf(u * 3.141593f);
    hook = gripMotion(d.hull(), d.old.local(p), hook);
    p = worldContact(d.pose, d.hull(), hook);
    speed *= .985f;
    inertia *= .988f;
    if (shiftTime || !stepQueue)
        return;
    stepHand = hands = stepQueue;
    stepQueue = 0;
    gripAge *= .45f;
    flags |= Catch;
    lastLip = lip;
    if (--rung > 0) {
        anchor = hook;
        lip.y = Craft::rungY(rung);
        shiftTime = handTime;
        return;
    }
    lip = {lip.x, Craft::rungY(0), 3.74f};
    pulling = true;
    gripDuration = .335f;
    // Plant the boot and drive forward off the top rail without
    // inheriting an uncontrolled downward or lateral impact.
    inertia = d.pose.rot * vec3(i.x * 3.f, 0, -max(0.f, i.f) * 12.8f);
    inertia.y = 0;
}
