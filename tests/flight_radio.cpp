// Offscreen input run, followed by two synchronized stereo mixes.
// work/flight_radio [stem] writes 48 kHz interleaved stereo floats.
#define main standaloneEntry
#include "../src/main.cpp"
#undef main
#include <cassert>
#include "../src/sound.cpp"

// The replay encoder intentionally drops voices. Use live software mixers
// and feed them the same aircraft, impact and footsteps on the same ticks.
struct AudioTest {
    Sound sound;
    AudioTest() {
        sound.mixer = new Sound::Mixer;
        sound.mixer->enabled = true;
        sound.volumes(1,0,1,0);
    }
    void mix(const Game &g, float *lr, int frames) {
        float rotor = 0, jet = 0, power = 0;
        for (const auto &d : g.fleet) {
            float near = sat(1.f - glm::length(g.p - d.pose.p) / 45);
            if (d.heli())
                rotor = max(near, rotor);
            else if (near > jet) {
                jet = near;
                power = d.pose.throttle;
            }
        }
        sound.battle(g);
        if (g.flags & Foot) sound.step();
        if (g.flags & Touch) sound.land(g.slam);
        if (g.flags & Bump) sound.land(.9f);
        if (g.flags & Burst) sound.dash();
        if (g.flags & Catch) sound.grab();
        sound.enemies(g);
        sound.turbine(jet,power);
        sound.update(timestep,g.speed,g.floor<0,rotor,true);
        sound.mixer->render(lr,frames);
    }
};

static void conditions() {
    Game g;
    g.started = true;
    g.run.stage = 9;
    FlightRadio r;
    auto tick = [&](int count, int event = 0) {
        while (count-- > 0) {
            g.flags = event;
            event = 0;
            r.advance(timestep);
            g.time += timestep;
            r.observe(g);
        }
    };
    for (const auto &pool : FlightRadio::calls)
        for (auto call : pool)
            for (auto l : {call.ask,call.answer}) {
                assert(l.text.size() <= 28);
                assert(l.duration() >= l.text.size()/19.f + .66f);
            }
    g.rules.peaceful = true;
    tick(100, NearMiss);
    assert(!r.speech().text);
    g.rules.peaceful = false;
    g.racing = true;
    tick(100, NearMiss);
    assert(!r.speech().text);
    g.racing = false;
    g.run.stage = 1;
    tick(100, NearMiss);
    assert(!r.speech().text);
    g.run.stage = 9;
    g.foes[0].hp = 3;
    g.foes[0].locked = true;
    tick(480, NearMiss);
    g.foes[0].locked = false;
    tick(100);
    assert(!r.speech().text); // Stale graze expired in a sustained lock.
    tick(100, NearMiss);
    auto first = r.speech();
    assert(first.text && !first.sova);
    g.shellLeft = .87f;
    tick(1);
    assert(!r.speech().text);
    g.shellLeft = 0;
    assert(!r.line().text.empty()); // The interruption releases audio, text remains readable.
    tick(720, NearMiss);
    assert(!r.speech().text);
    r.clearFlight();
    tick(720, NearMiss);
    assert(!r.speech().text); // No repeat on rapid retry.
    tick(30000);
    tick(100, NearMiss);
    assert(r.speech().text && r.speech().text != first.text);
    g.time = 0;
    tick(1);
    assert(!r.speech().text);

    g.linked = true;
    g.peerLive = true;
    g.team.seat.role = Game::Team::Pilot;
    g.team.other.role = Game::Team::Gunner;
    r = {};
    tick(90);
    assert(r.line().text == "Two of you on one ship?");
    tick(315);
    assert(r.line().text == "One of us can fly.");
    for (int i=0; i<4200; ++i) {
        tick(1);
        if (i>300) assert(!r.speech().text);
    }
    g.team = {};
    g.team.pull = .61f;
    tick(100);
    assert(r.line().text == "Still with me?");
    r.silence();
    assert(!r.speech().text);
    puts("PASS timing, pressure, expiry, retry, co-op pairing, pull and silent modes");
}

static void branch(App &a, bool pulse, const std::string &stem) {
    auto &g = a.game;
    a.hud.settings.selectPreset(FlightRules::Standard);
    a.applyRules();
    g.run.root = 1;
    if (a.mode == Mode::Menu) a.act(Play);
    a.hud.console.practice = true;
    a.hud.flightRadio = {};
    g.run.stage = 6;
    g.stage(g.run, 0);
    a.rewind.reset();
    for (int t = 0; t < 624; ++t) {
        a.input = {};
        a.input.f = pulse && t >= 346;
        a.input.jump = pulse && t == 452;
        a.input.hold = pulse && t >= 452;
        a.input.fire = a.input.leftPress = !pulse && (t == 454 || t == 555);
        a.physics();
        if (g.dead || a.rewind.active) fprintf(stderr, "lost on %d, stage %d\n", t,g.run.stage);
        assert(!g.dead && !a.rewind.active);
    }
    a.input = {};
    a.hud.pad.fingers[0].role = Settings::TimeSlip;
    a.keydown(a.hud.settings.keys[Settings::Contracts]);
    a.hud.pad.clear();
    assert(a.rewind.active && a.rewind.intentional);
    while (a.rewind.active) a.rewind.advance(g,.06f);
    assert(g.echo.active);
    a.hud.flightRadio = {};
    bool opening = false, response = false, action = false;
    int actionTick = -1;
    const auto name = pulse ? "pulse" : "jump";
    AudioTest dry, wet;
    std::ofstream out[2];
    if (!stem.empty()) {
        out[0].open(stem + "-" + name + "-dry.f32", std::ios::binary);
        out[1].open(stem + "-" + name + "-radio.f32", std::ios::binary);
    }
    double energy[2]{}, difference[2]{};
    for (int t = 0; t < 720; ++t) {
        a.input = {};
        a.input.jump = !pulse && t == 17;
        a.input.grab = !pulse && t >= 325;
        a.input.hold = !pulse && t >= 17;
        if (pulse) {
            a.input.f = t < 8;
            a.input.x = t < 12;
            a.input.pulse = a.input.ignite = t == 308;
        }
        if (!(t%3)) a.hud.flightRadio.advance(3*timestep);
        a.physics();
        if (g.dead || a.rewind.active) fprintf(stderr, "lost after branch on %d, stage %d\n", t,g.run.stage);
        assert(!g.dead && !a.rewind.active);
        action |= pulse ? g.echo.pulsed : g.echo.stepped;
        if (action && actionTick<0) actionTick=t;
        if (!(t%3)) {
            if (t == 87 && pulse) {
                a.hud.pad.enabled = true;
                a.keydown(SDLK_F9);
            }
            const bool snap = t == 165 || t == 432;
            a.frame(snap ? std::string("work/radio-")+name+(t<300?"-call.png":"-reply.png") : "");
            auto c = a.hud.speech;
            if (c.text && c.returning) {
                assert(std::string_view(c.text) == "Can you feel this?");
                opening = true;
            }
            if (c.text && !c.returning) {
                assert(c.sova);
                if (pulse) assert(actionTick>=0 && t-actionTick>=76);
                assert(std::string_view(c.text) == (pulse ? "I felt the whole pulse." : "Your shoulder. Sorry."));
                response = true;
            }
            wet.sound.speak(c);
        }
        const int frames = (t+1)*48000/144 - t*48000/144;
        float lr[2][668]{};
        dry.mix(g,lr[0],frames);
        wet.mix(g,lr[1],frames);
        for (int i=0; i<2*frames; ++i) {
            for (int n=0; n<2; ++n) {
                assert(std::isfinite(lr[n][i]) && abs(lr[n][i]) < .801f);
                energy[n] += lr[n][i]*lr[n][i];
            }
            float d=lr[1][i]-lr[0][i];
            difference[t>=330] += d*d;
        }
        if (!stem.empty())
            for (int n=0; n<2; ++n) {
                out[n].write(reinterpret_cast<char *>(lr[n]), 2*frames*sizeof(float));
                assert(out[n]);
            }
    }
    assert(action && opening && response && glGetError()==GL_NO_ERROR);
    assert(difference[0]>1 && difference[1]>1);
    printf("PASS %s. Voice deltas %.1f / %.1f. RMS %.4f dry, %.4f radio\n",
           name,difference[0],difference[1],sqrt(energy[0]/480000),sqrt(energy[1]/480000));
    if (pulse) {
        a.keydown(SDLK_F9);
        a.hud.pad.enabled=false;
    }
}

int main(int argc, char **argv) {
    conditions();
    App a;
    a.portraitCheck=true;
    a.init(1,0,true);
    for (bool pulse : {false,true})
        branch(a,pulse,argc>1 ? argv[1] : "");
    return 0;
}
