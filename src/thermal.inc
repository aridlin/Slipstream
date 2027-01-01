// Loose metal marks the updraft outside the low fork. It moves with the
// formation, leaving the taxi, the high sling and the main lane unaltered.
bool Game::hasUpdraft() const {
    int leg = run.stage;
    return (leg == 18 || leg == 22 || leg == 24 || leg == 27 || leg == 29) &&
           !rules.peaceful && !convoy.active && !convoy.ranked && !linked && !racing &&
           !shop && !won && !dead && fleet.size() > 7 && last <= 4;
}

vec3 Game::updraftAt(float rise) const {
    const auto &wing = fleet[4];
    const float s = fleet[6].base.x > wing.base.x ? 1.f : -1.f;
    float u = sat(rise / Updraft::height);
    float t = .92f * time + wing.phase;
    // The lip leans downstream and turns back towards the merge. The
    // visual helix and the lift are sampled on the same simulation clock.
    return wing.base + wind * time +
           vec3(s * (18.2f + .82f * sinf(t) - 1.8f * u), rise,
                -11.8f - 10.85f * u + 1.1f * cosf(t + u));
}

bool Game::rideUpdraft(const Input &i) {
    const bool climbing = updraft.climbing;
    updraft.climbing = false;
    if (last != 4 || !hasUpdraft() || floor >= 0 || !i.hold || diving || velocity.y > 16.f || updraft.crest ||
        (!climbing && !gliding) || ride >= 0 || mantle >= 0 || harpoonTarget >= 0)
        return false;
    float y = p.y - fleet[4].base.y;
    if (y < -4.f || (!climbing && y > 5.f))
        return false;
    vec3 q = p + wind * timestep - updraftAt(y);
    float radial = glm::length(vec2(q.x, q.z));
    if (radial > 5.85f)
        return false;

    // Wing loading, not a jump pad. Drift out, release or dive at any
    // time. Keep real horizontal steering, crosswind and the player's dash.
    updraft.climbing = gliding = true;
    velocity.x += (gust() - clamp(2.4f * q.x, -9.f, 9.f)) * timestep;
    float pressure = 1 - .5f * ease((radial - 3.8f) / 2.05f);
    velocity.y = min(16.f, velocity.y + timestep * 68.f * pressure);
    current = Thermal;
    currentFX = .32f;
    if (y >= Updraft::height) {
        updraft.crest = true;
        updraft.climbing = false;
        flags |= Boost;
    }
    return true;
}
