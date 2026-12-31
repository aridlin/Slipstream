void verifyDamage() {
    auto check = [](bool pass, const char *why) {
        if (!pass || glGetError() != GL_NO_ERROR)
            throw std::runtime_error(why);
    };
    check(testing && world.sky.mode == Sky::Horizon, "Expected Horizon as the default");
    auto &g = game;
    auto ready = [&] {
        begin(1, 0);
        auto leg = g.run;
        leg.stage = 5;
        g.stage(leg, 0);
        setMode(Mode::Running);
        g.started = true;
        g.trigger = 99;
        g.run.hearts = g.run.capacity = 3;
        g.run.shields = 0;
        for (int j = 0; j < 38; ++j)
            g.step({});
    };
    auto hit = [&](int type, float sign) {
        Enemy e;
        e.kind = type;
        e.pos = g.p + vec3(sign * 1.7f, .94f, -.41f);
        e.hp = e.plating();
        g.strike(e);
        sound.battle(g);
    };
    ready();
    frame("work/horizon.png");
    hit(Hornet, 1);
    check((g.flags & Impact) && g.hitCue.lost == 1 && g.hitCue.source == Hornet && !g.hitCue.armor &&
              g.hitCue.direction.x > .95f && g.run.hearts == 2,
          "FPV damage");
    for (int i = 0; i < 14; i++)
        g.step({});
    frame("work/damage.png");
    float remaining = g.hitCue.remaining;
    hit(Dart, -1);
    check(!(g.flags & Impact) && g.hitCue.remaining == remaining && g.hitCue.source == Hornet &&
              g.run.hearts == 2,
          "Immune hit overrode earlier cue");
    for (int i = 0; i < 133; i++)
        g.step({});
    check(!g.hitCue.remaining && g.damage > 0, "Damage timing and protection");
    ready();
    g.run.shields = 12;
    hit(Dart, -1);
    check(g.hitCue.armor && !g.hitCue.lost && g.run.shields == 11 && g.run.hearts == 3,
          "Armour absorbed the missile");
    for (int i = 0; i < 24; i++)
        g.step({});
    frame("work/armour.png");
    ready();
    world.sky.mode = Sky::Smooth;
    world.setTheme(1);
    hit(Dart, -1);
    for (int i = 0; i < 46; i++)
        g.step({});
    check(g.hitCue.lost == 2 && g.hitCue.direction.x < 0 && g.run.hearts == 1,
          "Missile should cost two hearts");
    frame("work/damage-smooth.png");
    SDL_SetWindowSize(window, 960, 720);
    frame("work/damage-43.png");
    SDL_SetWindowSize(window, 1440, 810);
    world.setTheme(0);
    world.sky.mode = Sky::Horizon;
    ready();
    auto *fpv = g.spawn(Hornet, -1, .2f);
    check(fpv != nullptr, "Could not launch test drone");
    for (int i = 0; i < 36 && !g.hitCue.remaining; i++)
        g.step({});
    check(g.hitCue.direction.z < -.6f && g.hitCue.direction.x < 0,
          "Point blank hit should retain approach bearing");
    ready();
    g.damage = .5f;
    hit(Hornet, 1);
    check(!g.hitCue.remaining && g.run.hearts == 3, "Protection generated a false hit");
    ready();
    g.run.hearts = 1;
    rewind.record(g);
    for (int i = 0; i < 100; i++) {
        g.step({});
        rewind.record(g);
    }
    hit(Dart, 1);
    check(g.dead && g.hitCue.lost == 1, "Incorrect overkill count");
    rewind.start(g);
    rewind.advance(g, .21f);
    check(!g.dead && rewind.active && g.hitCue.source == Dart && g.hitCue.remaining > 0,
          "Lost the fatal hit on rewind");
    frame("work/damage-rewind.png");
    rewind.advance(g, 2);
    check(!rewind.active && !g.hitCue.remaining && g.damage > 0, "Historical impact after rewind");
    ready();
    Enemy chopper;
    chopper.kind = Gunship;
    chopper.pos = g.p + vec3(16, 6, -14);
    chopper.aim = g.p + vec3(0, .89f, 0);
    for (int j = 0; j < 175 && !g.hitCue.remaining; ++j) {
        chopper.age = 1.6f + j * timestep;
        g.gunshipTick(chopper);
    }
    check(g.hitCue.remaining > 0 && g.hitCue.source == Gunship && g.hitCue.lost == 1,
          "Gunner hit cue missing");
    ready();
    g.pitch = -1.42f;
    g.step({.rocket = true});
    for (int j = 0; j < 48; j++) {
        g.step({});
        if (j == 9)
            frame("work/boost-draw.png");
    }
    frame("work/boost-aim.png");
    for (int j = 0; j < 25; j++)
        g.step({.jump = j == 9});
    check(g.floor < 0 && g.velocity.y > 17 && !g.hitCue.remaining, "Rocket jump or spurious damage");
    frame("work/boost-ring.png");
    g.pitch = -.45f;
    frame("work/boost.png");
    for (int j = 0; j < 105; j++)
        g.step({.f = 1});
    frame("work/boost-top.png");
    std::cout << "FPV, armour, immunity, missile, rewind, gunship and rocket cues passed\n";
}
