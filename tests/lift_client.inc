// A controlled encounter. Put the gunship in arm's reach, then use
// regular pilot inputs, physics, packet exchange and the real renderer.
std::string task;
std::cin >> task;
if (task == "state") {
    std::cout << g.team.dual << ' ' << g.team.seat.role << ' ' << g.team.other.role
              << ' ' << g.canJoinLift() << ' ' << g.onRail() << ' ' << g.spinning
              << ' ' << g.run.kills << ' ' << int(g.allyHits[50]) << ' '
              << int(g.allyHits[3]) << ' ' << g.run.rotary << ' ' << g.run.belt
              << ' ' << int(g.team.seat.fuel * 1000) << ' ' << g.run.scrap
              << ' ' << g.unhook << ' ' << g.velocity.y << ' ' << g.peerLive
              << ' ' << g.style.points << ' ' << g.dead << ' ' << g.team.launched << ' ' << g.team.otherShots << ' ' << m.peerSuit << ' ' << app.world.suitDesign << std::endl;
    continue;
}
assert(g.linked && v.stage == 4 && m.phase == 'G');
g.trigger = 99;
if (task == "start") {
    auto &e = *g.spawn(Gunship, 1, 4);
    e.encounter = 3;
    g.p.y += 7;
    g.floor = -1;
    g.started = true;
    e.pos = g.p + vec3(1.7f, 1.52f, -3.6f);
    app.input = {.grab = true};
    app.physics();
    assert(g.inCabin());
    for (int n = 0; n < 69; ++n) app.physics();
    for (int n = 0; n < 58 && e.pilot; ++n) {
        app.input = {.fire = true};
        app.physics();
    }
    assert(g.captureReady());
} else {
    int count;
    std::cin >> count;
    assert(count > 0 && count <= 144);
    for (int n = 0; n < count; ++n) {
        if (task == "board")
            app.input = {.board = true};
        else if (task == "exit")
            app.input = {.jump = true};
        else if (task == "fly") {
            g.pitch = .17f;
            app.input = {.x = -.4f, .f = .85f};
        } else if (task == "shoot") {
            vec3 aim = g.foes[0].pos - g.p - vec3(0, g.eyeHeight(), 0);
            g.yaw = atan2f(-aim.x, -aim.z);
            g.pitch = atan2f(aim.y, glm::length(vec2(aim.x, aim.z)));
            app.input = {.fire = true};
        } else {
            assert(task == "idle");
            app.input = {};
        }
        app.physics();
    }
    app.input = {};
}
