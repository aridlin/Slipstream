// The latch and the wiring have different release behavior. A snapped cover
// stays open for this ride, but the spring-loaded socket pulls the module
// back in when the player lets go. All timing lives in the rewindable sim.
vec3 Game::missilePanel() const {
    if (!onMissile())
        return {};
    const Enemy &dart = foes[ride];
    const mat3 pose(Y(dart.yaw) * X(dart.pitch) * Z(dart.bank));
    return dart.pos + pose * (clinging ? vec3(0, -.24f, .34f) : vec3(0, .24f, -.88f));
}

void Game::extractModule(Input i) {
    const bool prying = i.board && !run.airburst && rideTime > .1f && rideTime < rideLength - .09f;
    panelPose = moveTo(panelPose, prying ? 1.f : 0.f, timestep * (prying ? 3.65f : 5.3f));
    if (run.airburst || rideTime < .12f || rideTime >= rideLength)
        return;
    if (!i.board) {
        panelProgress = max(panelOpen() ? panelLatchPoint : 0.f, panelProgress - 1.45f * timestep);
        return;
    }
    const bool opened = panelOpen();
    panelProgress = min(1.f, panelProgress + timestep / 1.22f);
    if (!opened && panelOpen())
        flags |= Snap;
    if (panelProgress >= 1.f) {
        run.airburst = true;
        moduleFX = 1.8f;
        flags |= Contact | Board;
    }
}
