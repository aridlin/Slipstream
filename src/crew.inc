void Game::raceDraft() {
    if (!peerLive || peerSpeed < 8 || ride >= 0 || mantle >= 0)
        return;
    vec3 gap = peerPos - p;
    float lead = glm::dot(gap, peerDir);
    if (lead < 1.4f || lead > 22 || glm::length(gap - lead * peerDir) > 2.4f + .09f * lead ||
        glm::dot(velocity, peerDir) < 5)
        return;
    draft = min(1.f, draft + 3.8f * timestep);
    current = Draft;
    currentFX = .21f;
    if (floor < 0 && glm::dot(velocity, peerDir) < 25.f)
        velocity += peerDir * (11.f * draft * timestep);
}
bool Game::pilotSeat() const {
    if (!linked || !team.capable || floor < 0 || section >= 0 || !fleet[floor].finned() || atBox)
        return false;
    vec3 local = fleet[floor].pose.local(p);
    return abs(local.x) < 2.45f && local.z < -2.8f && local.z > -9.4f;
}
bool Game::aimingAlly(float radius) const {
    if (!linked || !team.capable || !peerLive || dead || won)
        return false;
    vec3 delta = peerPos + vec3(0, .98f - eyeHeight(), 0) - p;
    float dist = glm::length(delta);
    return dist < radius && glm::dot(delta, sight()) > dist * .94f - .54f;
}
bool Game::catchReady() const {
    if (!linked || !peerLive || !team.capable || team.busy() || team.gripCD || team.other.role ||
        ride >= 0 || mantle >= 0 || aboard() || dead || won || !canClimb() || peerFloor >= 0)
        return false;
    // A falling partner who reaches back buys the anchored pilot extra reach.
    float reach = team.help && floor >= 0 ? 7.6f : 4.8f;
    if (glm::distance(peerPos, p) > reach)
        return false;
    vec3 hand = peerPos + vec3(0, 1.42f, 0), over = hand;
    over.y = max(over.y, p.y + 1.41f);
    return clearReach(*this, over) && clearSegment(*this, over, hand);
}
bool Game::teamSend(int action) {
    auto &a = team;
    if (aboard() || a.busy() || !linked || !peerLive || !a.capable || dead || won || ride >= 0 || mantle >= 0)
        return false;
    if (action != Team::Hand && !clearReach(*this, peerPos + vec3(0, 1, 0)))
        return false;
    int item = 0;
    if (action == Team::Scrap) {
        if (run.scrap < 1 || !aimingAlly(24))
            return false;
        --run.scrap;
    } else if (action == Team::Gun) {
        item = giftGun();
        if (!item || !aimingAlly(24) || spinning || summon || harpoonFX > harpoonTail)
            return false;
        if (run.gun == item)
            run.gun = run.second ? run.second : Riveter;
        run.second = 0;
        run.handsOut = 1;
        cool = max(cool, altCool);
        syncHands();
    } else if (action == Team::Hand) {
        if (!catchReady())
            return false;
        a.gripCD = .86f;
    } else if (action == Team::Hook) {
        if (!aimingAlly(46) || (run.leftGun() != Harpoon && run.rightGun() != Harpoon))
            return false;
    } else
        return false;
    ++a.sent;
    a.item = item;
    a.kind = action;
    a.sendFX = action == Team::Hook ? 1.1f : action == Team::Hand ? .6f : .45f;
    return true;
}
void Game::teamInput(Input &i) {
    auto &a = team;
    if (a.drill) drillTick();
    a.calling = a.dual && peerLive && !aboard() && floor < 0 && ride < 0 && mantle < 0 &&
                velocity.y < -2.f && grabHands(i) && !a.pull;
    if (i.board && !i.jump && !i.dash && canJoinLift()) {
        a.seat = a.other;
        a.seat.role = Team::Gunner;
        a.evaded = false;
        a.shots = a.launched = 0;
        a.pilot = floor = section = -1;
        a.mount = a.pull = slideTime = slidePose = dashLeft = buffer = hang = rideBuffer = 0;
        a.calling = diving = gliding = false;
        velocity = carry = {};
        started = true;
        a.gripCD = .86f;
    }
    if (aboard()) {
        i.grab = i.rocket = i.pulse = i.board = i.altFire = false;
        return;
    }
    if (i.jump || i.dash || !peerLive || floor >= 0 || ride >= 0 || mantle >= 0)
        a.pull = 0;
    if (!i.board || i.jump || i.dash || !pilotSeat() || !peerLive || (a.remote == floor && a.guest))
        a.pilot = -1;
    else {
        a.pilot = floor;
        auto &d = fleet[floor];
        auto &v = d.helm;
        v.x = clamp(v.x + i.x * 10 * timestep, -11.f, 11.f);
        v.z = clamp(v.z - i.f * 6 * timestep, -4.f, 4.f);
        v.y = clamp(v.y + clamp(pitch * 1.6f, -1.f, 1.f) * 6 * timestep, -3.f, 4.f);
        i.x = i.f = 0;
        velocity = carry = {};
        slideTime = dashLeft = buffer = 0;
        i.board = i.fire = i.altFire = i.dive = false;
        started = true;
    }
    if (grabHands(i) && teamSend(Team::Hand)) {
        i.grab = false;
        if (!weapon)
            i.fire = false;
    }
}
void Game::teamTick() {
    auto &a = team;
    auto fade = [](float &value) { value = max(0.f, value - timestep); };
    fade(a.pull);
    fade(a.struck);
    fade(a.gripCD);
    fade(a.sendFX);
    if (a.receiveFX > 0) {
        fade(a.receiveFX);
        if (!a.receiveFX)
            receiveGift();
    }
}
// Also settle a throw which is still airborne at the start of a shop.
// The receiving sequence number protects this from repeated snapshots.
void Game::receiveGift() {
    auto &a = team;
    if (a.incoming == Team::Scrap) {
        if (run.salvage(1))
            reloadFX = .4f;
        lootAmount = 1;
        lootPoint = p + vec3(0, 1, 0);
        lootFX = .42f;
    } else if (a.incoming == Team::Gun) {
        run.unlock(a.gift);
        syncHands();
    } else
        return;
    flags |= Snap;
    a.incoming = Team::None;
    a.receiveFX = 0;
}
void Game::crewMotion() {
    for (int k = 0; k < int(fleet.size()); ++k) {
        if (team.pilot == k)
            continue;
        auto &v = fleet[k].helm;
        bool driven = peerLive && team.remote == k;
        vec3 goal = driven ? team.command : vec3(0);
        for (int j = 0; j < 3; ++j)
            v[j] = moveTo(v[j], goal[j], timestep * (driven ? 14.f : 3.f));
    }
}
