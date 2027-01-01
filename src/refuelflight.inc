void previewTanker() {
    // Exercise the fixed-step simulation and the visible basket in the same take.
    Run campaign;
    campaign.begin(1, {});
    campaign.stage = 15;
    game.rules = FlightRules::preset(FlightRules::Peaceful);
    game.stage(campaign, 1);
    Game &g = game;
    setMode(Mode::Running);
    g.last = g.floor = 4;
    g.started = g.charged = true;
    g.time = 3.925f;
    for (auto &deck : g.fleet)
        deck.old = deck.pose = deck.at(g.time);
    g.p = g.fleet[4].pose.world({6.85f * g.tankerSide(), -.49f, .8f});
    vec3 dir = g.hose(0) - g.p;
    g.yaw = atan2f(-dir.x, -dir.z);
    g.velocity = vec3(-sinf(g.yaw), 0, -cosf(g.yaw)) * 17.f;
    g.pitch = .11f;
    frame("work/tanker-1.png");
    bool caught = false, fired = false;
    for (int n = 0; n < 490; ++n) {
        Input i;
        i.jump = n == 0;
        i.f = !caught;
        i.dash = n == 51;
        g.step(i);
        tm += timestep;
        if (n == 46)
            frame("work/tanker-2.png");
        if (g.flags & Couple) {
            frame("work/tanker-3.png");
            caught = true;
        }
        if (g.reel.latched && g.reel.age > .31f && g.reel.age <= .31f + timestep) {
            world.chase = true;
            frame("work/tanker-4.png");
        }
        if (g.flags & Uncouple) {
            frame("work/tanker-5.png");
            fired = true;
        }
        if (n > 3 && g.floor >= 0)
            break;
    }
    frame("work/tanker-6.png");
    if (!caught || !fired || g.floor != 7 || glGetError() != GL_NO_ERROR)
        throw std::runtime_error("Missed the hose or failed to reach the next deck");
    std::cout << "Tanker catch, crossing and landing passed\n";
}
