// Fixed-length window on an unbounded route. The next station depends only
// on the seed and its ordinal, never on kills, frame rate or render distance.
Weather Game::Convoy::skyAt(int decks) const {
    // Weather advances with distance even if combat difficulty is held steady.
    constexpr Weather cycle[] = {Weather::Clear, Weather::Valley, Weather::Night, Weather::Storm,
                                 Weather::Front, Weather::Night, Weather::Valley, Weather::Storm};
    constexpr Weather fixed[] = {Weather::Clear, Weather::Valley, Weather::Night, Weather::Storm,
                                 Weather::Front, Weather::Sunrise};
    int sky = plan[EndlessPlan::Sky];
    if (sky >= 2) return fixed[sky - 2];
    return cycle[(decks / (sky == 1 ? 7 : 14)) % std::size(cycle)];
}
void Game::endless(int day, int route, FlightRules choice, const EndlessPlan *setup) {
    // Snapshot the options before stage() replaces *this, including on Retry.
    const bool custom = setup && day == 0;
    const EndlessPlan plan = custom ? *setup : EndlessPlan{};
    choice = plan.rules(choice);
    Run r;
    r.begin(0xb17e5eedu ^ (uint32_t(day ? day : plan[EndlessPlan::Seed]) * 0x9e3779b9u), {});
    r.stage = 3;
    r.hearts = r.capacity = 4;
    r.setRewinds(choice.peaceful ? 0 : plan.lives());
    if (custom && !choice.peaceful) {
        r.gun = Riveter + plan[EndlessPlan::Weapon];
        if (plan[EndlessPlan::Rig])
            r.rig = FirstRig + plan[EndlessPlan::Rig] - 1;
    }
    rules = choice;
    stage(r, route);
    convoy.active = true;
    convoy.custom = custom;
    convoy.plan = plan;
    run.fixedLoadout = !custom;
    convoy.tier = plan.waveLevel(0);
    run.stage = 3 + convoy.tier * 3;
    if (run.stage == 21) run.stage = 22;
    convoy.day = day;
    convoy.ranked = !custom && !rules.peaceful && rules.mode() != FlightRules::Custom;
    convoy.generated = 1;
    fleet.resize(1);
    fleet.reserve(36);
    boxCraft = -1;
    weather = convoy.skyAt(0);
    extendConvoy();
}
void Game::extendConvoy() {
    while (int(fleet.size()) - last < 21 || p.z - fleet.back().pose.p.z < 370) {
        const int j = convoy.generated++;
        std::mt19937 rng(seed ^ (uint32_t(j) * 0x85ebca6bu));
        auto random = [&]() { return float(rng() >> 8) / 16777216.f; };
        const auto &prev = fleet.back();
        float level = min(1.f, j / 75.f);
        Craft d;
        d.orbit = prev.orbit;
        d.phase = random() * 6.283185f;
        d.freq = .57f + .26f * random() + .21f * level;
        d.heave = .48f + .51f * random();
        d.side = .81f + random() * (1.9f + .8f * level);
        d.surge = .74f * random();
        d.style = int(rng() % 3);
        const auto &plan = convoy.plan;
        if (const int interval = plan.supplyInterval(); interval && j % interval == 0)
            d.supply = 1 + int(rng() % 6);
        else if (j % 6 == 2)
            d.style = 3;
        else if (j % 6 == 4)
            d.style = 6;
        else if (j % 6 == 3 || (j > 4 && j % 6 == 0 && random() < .45f)) {
            d.style = -1;
            if (j % 6 == 3)
                d.climb = j < 17 ? 2 : 3;
        }
        float side = ((j / 3 + (seed & 1)) % 2) ? 1.f : -1.f;
        if (abs(prev.base.x) > 21)
            side = prev.base.x > 0 ? -1.f : 1.f;
        float dx = (3.3f + random() * 3.2f + level * 5.4f) * side;
        float dy = prev.climb ? -3.4f : -1.7f + random() * 2;
        if (prev.base.y < -4)
            dy = .8f;
        if (prev.base.y > 3)
            dy = -2.4f;
        float gap = 11.4f + random() * 2.2f + difficulty * .91f;
        if (d.climb) {
            dy = d.climb == 2 ? 4.6f : 5.4f;
            dx *= .54f;
        } else if (level > .42f && j % 5 <= 1) {
            dx = side * (11.f + level * 4.4f);
            dy = min(dy, prev.compact() ? -3.3f : -2.f);
            gap = 9.7f;
            d.side *= .55f;
        } else if (j % 6 == 2) {
            // The broad delta wings sit low. Reserve vertical clearance
            // for a vault or a late dash even at the long end of the range.
            gap += 2.35f + level * 1.1f;
            dy = min(dy, -1.3f);
        }
        // Preserve the sequence of random draws and the authored climb heights.
        // Steer on the centre line rather than adding drift to every new deck.
        if (convoy.custom) {
            int turn = plan[EndlessPlan::Turns];
            if (turn == 1) dx *= .30f;
            if (turn == 2) dx = (j % 2 ? 1.f : -1.f) * (d.climb ? 5.f : 10.f + 2.f * level);
            if (turn == 3) {
                float target = 22.f * sinf(j * .48f) + 6.f * sinf(j * .92f);
                float limit = d.climb ? 6.f : 13.f;
                dx = clamp(target - prev.base.x, -limit, limit);
            }
            if (turn != 0) dx = clamp(prev.base.x + dx, -29.f, 29.f) - prev.base.x;
            if (plan[EndlessPlan::Gaps] == 1) gap = max(8.7f, gap - 2.4f);
            if (plan[EndlessPlan::Gaps] == 2 && !d.climb) gap += 1.65f;
            if (plan[EndlessPlan::Motion] == 1) {
                d.side *= .32f; d.heave *= .44f; d.surge *= .25f;
            } else if (plan[EndlessPlan::Motion] == 2) {
                d.freq *= 1.17f; d.heave *= 1.22f; d.side *= 1.14f;
            }
        }
        d.base =
            prev.base + vec3(dx, dy, -gap - (prev.compact() ? 2.45f : 10.45f) - (d.compact() ? 2.4f : 10.4f));
        d.pose = d.old = d.at(time);
        fleet.push_back(d);
    }
    dist = -fleet.back().base.z;
}
void Game::shiftOrigin() {
    // Keep collision and grappling coordinates precise even after a long
    // session. World points move together, local hull points never move.
    float seconds = time >= 96 ? 64.f : 0.f;
    float route = progressZ() - convoy.offset > 1536 ? 1024.f : 0.f;
    if (!seconds && !route)
        return;
    time -= seconds;
    convoy.offset += route;
    float dz = seconds * cruise + route;
    for (auto &d : fleet) {
        d.orbit += seconds;
        d.base.z += route;
        d.old.p.z += dz;
        d.pose.p.z += dz;
    }
    for (auto &e : foes) {
        e.pos.z += dz;
        e.aim.z += dz;
        e.start.z += dz;
        e.shot.z += dz;
        e.fighter.z += dz;
        e.source.z += dz;
        if (ride >= 0 && &e == &foes[ride])
            e.entry.z += dz;
    }
    for (auto &s : sections)
        if (s.live()) {
            s.pose.p.z += dz;
            s.old.p.z += dz;
        }
    for (auto &b : sparks)
        b.p.z += dz;
    for (auto &b : parts)
        b.pos.z += dz;
    for (auto &a : arcs)
        a.z += dz;
    for (auto &a : rocket.path)
        a.z += dz;
    for (auto *at : {&p, &tracer, &altTracer, &grabPoint, &lootPoint, &blastPoint, &mountPoint, &harpoonPoint,
                     &flakPoint, &rocket.pos, &battery, &impact})
        at->z += dz;
}
void Game::convoyTick() {
    auto &c = convoy;
    c.supplyFX = max(0.f, c.supplyFX - timestep);
    c.metres = max(c.metres, int(progressZ() + 4.85f));
    if (dead)
        return;
    if (floor >= 0 && fleet[floor].supply) {
        int id = fleet[floor].supply;
        fleet[floor].supply = 0;
        ++c.pickups;
        run.hearts = min(run.capacity, run.hearts + 1);
        run.salvage(3);
        charged = extra = true;
        c.gift = 0;
        if (!rules.peaceful && id > Riveter && !run.second && !run.owns(id))
            c.gift = run.second = id;
        else
            run.shields = min(2, run.shields + 1);
        c.supplyFX = 1.5f;
        flags |= Purchase | Boost;
    }
    // Keep a few rows behind the player, and never retire a live support.
    // A long flight without touching down must also move the window.
    // Once a row has fallen far behind, skipping it advances wave timing.
    while (last + 1 < int(fleet.size()) && fleet[last + 1].pose.p.z > p.z + 34.f)
        ++last;
    int cut = last - 6;
    if (floor >= 0)
        cut = min(cut, floor);
    if (mantle >= 0)
        cut = min(cut, mantle);
    if (ride >= 0)
        cut = min(cut, rideGoal);
    if (cut >= 4) {
        fleet.erase(fleet.begin(), fleet.begin() + cut);
        for (auto &s : sections)
            if (s.live())
                s.owner = max(-1, s.owner - cut);
        c.passed += cut;
        last -= cut;
        coilDeck = max(-1, coilDeck - cut);
        trigger -= cut;
        if (floor >= 0)
            floor -= cut;
        if (mantle >= 0)
            mantle -= cut;
        rideGoal = max(0, rideGoal - cut);
        for (auto &e : foes)
            e.deck = max(-1, e.deck - cut);
    }
    shiftOrigin();
    extendConvoy();
    c.tier = c.plan.waveLevel((c.passed + last) / 7);
    run.stage = min(28, 3 + c.tier * 3);
    if (run.stage == 21)
        run.stage = 22;
    Weather next = c.skyAt(c.passed + last);
    if (next != weather && floor >= 0) {
        weather = next;
        shellLeft = 0;
        flakClock = 2.2f;
    }
}
