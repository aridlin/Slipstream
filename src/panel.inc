// This generator has its own state so moving a contract never changes the
// course, enemy timing or stock. Rewinds and restored flights use the same seed.
void Game::placeBox() {
    boxCraft = -1;
    boxBase = {};
    std::mt19937 route(seed ^ 0xa2c47819u);
    int jets = 0, wings = 0, wing = -1;
    for (int id = 1; id + 1 < int(fleet.size()); ++id) {
        const auto &d = fleet[id];
        if (d.finned() && route() % ++jets == 0)
            boxCraft = id;
        else if (d.style == 3 && route() % ++wings == 0)
            wing = id;
    }
    if (boxCraft >= 0) {
        // Ahead of the right wing, behind the tapered nose. The entire
        // service rail stays clear of the turbine and the wing root.
        boxBase.z = -6.25f - (route() % 225) * .01f;
    } else if (wing >= 0) {
        // A course may have only flying wings and compact vehicles. Put
        // the same rail on a wingtip, clear of the trailing control surface.
        boxCraft = wing;
        const auto &tip = vehicles::stations[std::size(vehicles::stations) - 1];
        boxBase = {tip.x - 1.94f, tip.y + .24f, tip.leading + 2.10f};
    }
}
vec3 Game::panel() const {
    if (boxCraft < 0 || boxCraft >= int(fleet.size()))
        return {};
    return fleet[boxCraft].pose.world(boxBase + vec3(2.01f, -.79f, 0));
}
namespace {
bool livePanel(const Game &g) {
    return g.run.sideJob() == Run::Rewire && g.boxCraft >= 0 && g.boxCraft < int(g.fleet.size()) &&
           g.fleet[g.boxCraft].wreck < 0 && !(g.run.completed & Run::Power);
}
bool panelInReach(const Game &g) {
    if (g.mantle != g.boxCraft || !livePanel(g))
        return false;
    auto q = g.lip - g.boxBase;
    return q.x > 1.3f && q.x < 2.2f && abs(q.z) < 1.3f;
}
vec3 panelLip(const Game &g) {
    return g.boxBase + vec3(2.11f, -.24f, 0);
}
vec3 panelFloor(const Game &g) {
    vec3 q = g.boxBase + vec3(1.13f, 0, 0);
    q.y = roof(g.fleet[g.boxCraft].hull(), q.x, q.z);
    return q;
}
void holdPanel(Game &g) {
    g.atBox = g.panelLatch = true;
    g.anchor = g.hook;
    g.lip = panelLip(g);
    g.haul = panelFloor(g);
    g.gripAge = 0;
    g.yaw = 1.57079633f + g.fleet[g.boxCraft].pose.yaw;
    g.pitch = -.62f;
    g.inertia = {};
}
} // namespace
bool Game::nearBox() const {
    if (floor != boxCraft || !livePanel(*this))
        return false;
    vec3 q = fleet[boxCraft].pose.local(p) - boxBase;
    return q.x > .40f && q.x < 2.1f && abs(q.z) < 1.45f;
}
