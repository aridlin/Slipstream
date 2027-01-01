void verifyCrew() {
    auto check = [](bool ok, const char *reason) {
        if (!ok) throw std::runtime_error(reason);
    };
    for (int role : {Game::Team::Pilot, Game::Team::Gunner}) {
        const bool drive = role == Game::Team::Pilot;
        hud.console.open = true;
        hud.console.edit = drive ? "pilot" : "gunner";
        executeCommand();
        check(hud.console.practice && game.team.drill == role && !hud.console.open, "Drill sandbox");
        check(game.inCabin() || game.canJoinLift(), "No seat available");
        for (int j = 0; j < 72; ++j) physics();
        check(game.time == 0, "Drill auto-started");
        frame(drive ? "work/lesson-cabin.png" : "work/lesson-cable.png");
        bool sawLock = false;
        int kills = 0;
        for (int j = 0; j < 1340 && !game.team.released; ++j) {
            input = {};
            if (game.inCabin()) {
                input.fire = game.foes[game.ride].pilot > 0;
                input.board = !input.fire;
            } else if (game.flyingLift()) {
                for (auto &e : game.foes)
                    sawLock |= e.hp && e.pattern == Enemy::Pursuer && e.locked;
                if (sawLock) input.x = 1;
            } else if (!game.aboard()) {
                input.board = true;
            } else if (game.onRail()) {
                for (const auto &e : game.foes)
                    if (e.hp && e.pattern == Enemy::Pursuer) {
                        auto v = e.pos - game.p - vec3(0, game.eyeHeight(), 0);
                        game.yaw = atan2f(-v.x, -v.z);
                        game.pitch = atan2f(v.y, glm::length(vec2(v.x,v.z)));
                        input.fire = true;
                    }
            }
            physics();
            if (j == 528) frame(drive ? "work/lesson-pilot.png" : "work/lesson-gunner.png");
            if (sawLock && game.team.seat.fuel > 1.44f && game.team.seat.fuel < 1.45f)
                frame("work/lesson-bank.png");
            kills = game.run.kills;
            check(!game.dead && !game.won && !game.team.struck, "Drill failed during flight");
        }
        check(game.team.released && !game.aboard() && game.velocity.y > 0 && game.team.launched == 3,
              "Drill did not reach bailout");
        check(drive ? sawLock && game.team.evaded && game.team.otherShots == 7 : kills == 2, "Drill coverage");
        frame(drive ? "work/lesson-evaded.png" : "work/lesson-covered.png");
        restartRun();
        check(game.team.drill == role && !game.team.released && game.time == 0, "Drill retry");
        act(Home);
        check(!hud.console.practice && mode == Mode::Menu && !game.linked, "Drill leaked");
        std::cout << (drive ? "Pilot" : "Gunner") << " drill, two passes, bailout and sandbox return OK\n";
    }
    check(glGetError() == GL_NO_ERROR, "Drill GL error");
}
