void Game::hitRunner(const Enemy &attacker) {
    if (damage > 0 || (ride >= 0 && !(inCabin() && attacker.boarded)) || dead ||
        (run.has(Insulator) && dashLeft > 0))
        return;
    flags |= Impact;
    vec3 toward = attacker.pos - p - vec3(0, .84f, 0);
    // An FPV committed to the centre of the suit may finish a few
    // centimetres past it. Use its incoming path for a direct collision.
    if (glm::length(vec2(toward.x, toward.z)) < .65f) {
        if (attacker.kind == Hornet || attacker.kind == Kite)
            toward = attacker.start - attacker.pos;
        else if (glm::length(attacker.entry) > .01f)
            toward = -attacker.entry;
    }
    if (glm::length(toward) > .001f)
        toward = glm::normalize(toward);
    int lost = run.shields ? 0 : min(run.hearts, attacker.kind == Dart ? 2 : 1);
    hitCue = {HurtCue::duration, toward, attacker.kind, lost, run.shields > 0};
    if (hitCue.armor)
        --run.shields;
    run.hearts -= lost;
    damage = (rules.immunityMs + 100 * run.rank(GuardLining)) / 1000.f;
    chain = 0;
    bounce = .18f;
    if (!run.hearts)
        dead = true;
}

// Keep travelling in the convoy's frame. A missed pass turns back into
// pursuit instead of expiring at the old impact point.
void Game::missileApproach(Enemy &e) {
    const float closing = aggressive() ? 15.6f : 11.2f;
    e.pos += wind * timestep;
    vec3 delta = p + vec3(0, .84f, 0) - e.pos;
    float distance = glm::length(delta);
    e.duration = e.age + distance / closing;
    e.locked = distance < 9.5f;
    e.deck = e.locked ? (floor >= 0 ? floor : mantle) : -1;
    if (distance < 1.6f) {
        strike(e);
        return;
    }
    vec3 aim = delta / distance;
    if (glm::length(e.entry) < .5f)
        e.entry = aim;
    vec3 v = glm::mix(e.entry, aim, .058f);
    if (glm::dot(aim, e.entry) < -.94f)
        v.x += .09f * e.side;
    e.entry = glm::normalize(v);
    e.pos += e.entry * (closing * attackStep());
    e.yaw = atan2f(-e.entry.x, -e.entry.z);
    e.pitch = asinf(clamp(e.entry.y, -1.f, 1.f));
    e.bank = e.side * .21f * sinf(e.age * 4.4f);
}

// The gunner settles on a point before opening fire. Only part of a
// change in course is tracked during the burst. A runner who stays out
// in the open or hangs from one rail will steadily take hits.
void Game::gunshipTick(Enemy &e) {
    constexpr float dt = timestep, cycle = 2.72f;
    e.pos += dt * wind;
    e.shot += dt * wind;
    e.muzzle = max(0.f, e.muzzle - dt);
    vec3 station = p + vec3(e.side * (13.f + 2.f * cosf(e.age * 1.1f)), 5.9f + 1.5f * sinf(1.6f * e.age),
                            -14.5f + 3.1f * sinf(e.age * .94f));
    // A close pass commits to a line. The pilot cannot read our steering
    // every frame and keep the side hatch permanently out of reach.
    if (floor < 0 && ride < 0 && glm::distance(p, e.pos) < 25.f &&
        (rocketCarry > 0 || dashLeft > 0 || speed > 19.f))
        e.approachLock = 1.15f;
    e.approachLock = max(0.f, e.approachLock - dt);
    vec3 lag = e.approachLock > 0 ? vec3(-e.side * .48f, 0, -.8f) : station - e.pos;
    if (e.stolen) {
        e.pos += dt * vec3(e.side * 13, 6, 9);
        if (glm::distance(p, e.pos) > 105)
            e.hp = 0;
        return;
    }
    e.pos += lag * min(3.1f, 27.f / max(.1f, glm::length(lag))) * dt;
    e.yaw = e.side * (.16f + .096f * sinf(e.age * .98f));
    e.bank = clamp(.032f * lag.x, -.31f, .31f);
    e.pitch = clamp(.013f * lag.z, -.24f, .18f);
    float phase = fmodf(e.age, cycle);
    e.duration = e.age + cycle - phase;
    e.volley = phase > 1.62f ? cycle - phase : 0;
    e.locked = phase > 1.17f;
    vec3 centre = p + vec3(0, .89f - .4f * slidePose, 0);
    if (!e.volley) {
        e.aim = centre;
        if (!e.muzzle)
            e.shot = centre;
        return;
    }
    // A repeatable spread pattern, so a replay and rewind have identical impacts.
    // Redline gunners rake a predicted lane. Once the tracers appear
    // they can no longer track a dodge, even if the runner reverses.
    if (aggressive()) {
        if (phase - attackStep() <= 1.62f)
            e.entry = lead(1.f);
        e.aim += e.entry * attackStep();
    } else
        e.aim = glm::mix(e.aim, centre, .032f);
    int round = int((phase - 1.62f) * 15.f);
    if (int(floorf((phase - 1.62f - attackStep()) * 15.f)) == round)
        return;
    float a = round * 2.399963f + e.age * .87f + e.side;
    float radius = .17f + 3.35f * sqrtf(float((round * 7 + 3) % 17) / 17.f);
    e.shot = e.aim + radius * vec3(cosf(a), .84f * sinf(a), .42f * cosf(1.78f * a));
    e.muzzle = .08f;
    if (round % 2 == 0)
        flags |= Volley;
    vec3 miss = e.shot - centre;
    if (glm::length(vec2(miss.x, miss.z)) < .61f && abs(miss.y) < .96f - .36f * slidePose)
        hitRunner(e);
    else
        bulletPast(e.shot, centre);
}
