// Recorded decisions are derived from visible aircraft positions, no forced
// kills or teleports. The same pilot exercises both the SDL and CI test.
template <class Observe>
static bool sabotageRun(Game &g, int route, unsigned root, bool eject, Observe observe) {
    Run run;
    run.begin(root, {});
    run.stage = stages;
    g.stage(run, route);
    Input runup;
    runup.f = 1;
    g.step(runup);
    auto aim = [&](const Enemy &enemy) {
        vec3 ray = enemy.pos - g.p - vec3(0, g.eyeHeight(), 0);
        g.yaw = atan2f(-ray.x, -ray.z);
        g.pitch = atan2f(ray.y, glm::length(vec2(ray.x, ray.z)));
    };
    if (g.hookTarget() >= 0 || !g.bossShielded())
        return false;
    for (int id : {1, 2}) {
        for (int tick = 0; tick < 330 && g.foes[id].hp && !g.dead; ++tick) {
            aim(g.foes[id]);
            Input fire;
            fire.fire = true;
            g.step(fire);
        }
    }
    if (g.bossShielded() || g.dead)
        return false;
    for (int tick = 0; tick < 370; ++tick) {
        aim(g.foes[0]);
        if (g.hookTarget() == 0)
            break;
        g.step({});
    }
    observe("1");
    Input hook;
    hook.jump = hook.board = true;
    g.step(hook);
    if (!g.onCore())
        return false;
    bool cut = false;
    for (int n = 0; n < 1000 && !g.dead && g.onCore(); ++n) {
        Input i;
        i.f = g.rideTime > .54f;
        i.board = g.rideTime > 1.17f;
        i.jump = !eject && g.breach.armed && g.breach.escape < 1.17f;
        g.step(i);
        if (n == 48)
            observe("2");
        if (n == 91)
            observe("3");
        if (g.breach.cut > .22f && g.breach.cut < .24f)
            observe("4");
        if (!cut && g.breach.armed) {
            observe("5");
            cut = true;
        }
    }
    if (g.dead || !cut || !g.bossDown || g.ride >= 0 || !g.charged || g.run.kills < 3)
        return false;
    observe("6");
    for (int n = 0; n < 405 && g.floor < 0 && !g.dead; ++n) {
        g.step({});
        if (n == 67)
            observe("7");
    }
    observe("8");
    return !g.dead && g.floor == g.rideGoal && g.last > 0;
}
