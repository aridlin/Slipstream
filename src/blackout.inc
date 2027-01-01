// Relay Zero. The ordinary fork remains usable all the time. A forward
// dash-jump on the centre rail rides the discharge between both platforms.
void Game::relayJump(int launch, vec3 intent) {
    if (!relayWing(launch) || !relayReady() || intent.z > -.72f || abs(intent.x) > .235f)
        return;
    const auto &wing = fleet[launch];
    const vec3 q = wing.pose.local(p);
    if (abs(q.x) > 2.1f || q.z > 11.6f || q.z < -17.5f || abs(q.y) > 3.4f)
        return;
    // Launch along the fixed rails. Account only for deck motion and the
    // station spacing. Steering, dive, braking and landing stay in physics.
    const auto &merge = fleet[launch + 3];
    constexpr float flight = 1.29f;
    float span = p.z + cruise * time - merge.base.z;
    velocity.z = min(velocity.z, -clamp(span / flight, 31.f, 52.f) - carry.z);
    velocity.x = intent.x * 9.f - carry.x;
    velocity.y = 13.55f;
    dashLeft = max(dashLeft, .29f);
    rocketCarry = max(rocketCarry, .72f);
    // The usual rotor lift on the side of the high sling would throw
    // this transfer up twice. Use the same cooldown as the rotor itself.
    washLock = max(washLock, 1.18f);
    // The press that fired the rail must not open the wingsuit past the
    // landing. Release and hold again for a deliberate long glide.
    relayHold = true;
    padFX = .6f;
    flags |= Boost;
}
