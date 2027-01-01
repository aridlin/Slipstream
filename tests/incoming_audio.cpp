// Offline checks for the combat cues. The optional f32le argument contains
// six one-second listening windows (sight lock, gunner, missile, beam,
// shell and flyby). These use the packed recordings without an audio device.
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

static void checkBursts() {
    Game g;
    Incoming bus;
    auto &e = g.foes[0];
    e.kind = Gunship;
    e.hp = e.plating();
    e.pos = {14, 5, -12};
    g.run.hearts = 4;
    int hits = 0, misses = 0;
    for (int tick = 0; tick < 144 * 6; ++tick) {
        g.flags = 0;
        g.p += wind * timestep;
        g.time += timestep;
        e.age += g.attackStep();
        e.aim += wind * timestep; // Game::combat advects the captured aim before gunshipTick.
        g.damage = max(0.f, g.damage - timestep);
        g.gunshipTick(e);
        const unsigned before = bus.count;
        bus.step(g);
        if (bus.count != before)
            assert(e.locked && !e.volley && e.remaining() > 1.5f);
        const unsigned once = bus.count;
        bus.step(g);
        assert(bus.count == once);
        if (g.flags & NearMiss) {
            assert(!(g.flags & Impact) && e.muzzle > 0);
            assert(glm::distance(g.closestPass, g.p + vec3(0, .89f, 0)) <= 2.85f);
            ++misses;
        }
        hits += (g.flags & Impact) != 0;
    }
    printf("Two gunship cycles, %d hits, %d close calls, %u pass sounds, %u sight locks.\n",
           hits, misses, bus.grazes, bus.count);
    assert(hits > 0 && misses > 6 && bus.grazes >= 2 && bus.grazes <= 4 && bus.count == 2);
    // Hits and very wide shots cannot also produce the graze transient.
    g.flags = 0;
    g.bulletPast({3, 0, 0}, {});
    assert(!(g.flags & NearMiss));
    g.bulletPast({1, 0, 0}, {});
    g.bulletPast({2, 0, 0}, {});
    assert((g.flags & NearMiss) && g.closestPass.x == 1);
    g.flags |= Impact;
    unsigned heard = bus.grazes;
    g.time += .5f;
    bus.step(g);
    assert(heard == bus.grazes);

    for (float gap : {.25f, 1.95f, 6.f}) {
        Game test;
        test.run.hearts = 4;
        auto &beam = test.foes[0];
        beam.kind = Harrier;
        beam.hp = beam.plating();
        beam.age = 2.539f;
        beam.locked = true;
        beam.pos = {gap, .97f, -23};
        beam.aim = {gap, .97f, 0};
        test.specialistTick(beam);
        assert(bool(test.flags & NearMiss) == (gap == 1.95f));
        assert(bool(test.flags & Impact) == (gap == .25f));
    }
}

static void checkState() {
    Game g;
    Incoming bus;
    auto &e = g.foes[0];
    e.kind = Relay;
    e.hp = e.plating();
    e.locked = e.boarded = true;
    g.time = 2;
    bus.step(g);
    assert(!bus.count);
    e.boarded = false;
    e.stagger = .2f;
    g.time += .26f;
    bus.step(g);
    assert(!bus.count);
    e.stagger = 0;
    g.time += .26f;
    bus.step(g);
    assert(bus.count == 1);
    g.time += .3f;
    bus.step(g);
    assert(bus.count == 1);
    e.kind = Winch;
    e.pos = {14, 2, -11};
    e.volley = 1;
    g.time += .26f;
    bus.step(g);
    assert(bus.count == 2 && bus.line.target > .05f && bus.line.side > .3f);
    g.time += .12f;
    e.locked = false;
    bus.step(g);
    assert(!bus.line.target);
    g.time += .4f;
    e.kind = Gunship;
    e.boarded = true;
    g.ride = 0;
    e.pistol = .34f;
    bus.step(g);
    assert(bus.count == 3 && bus.inside);
    float ambient = 0;
    for (int j = 0; j < rate / 4; ++j) {
        float l = jet.read(j % jet.frames, 0), r = l;
        bus.shelter(l, r);
        assert(l == r);
        ambient += std::abs(l);
    }
    assert(ambient > 1.f && bus.cabin >= .999f);
    g.ride = -1;
    e.hp = 0;
    g.time += .1f;
    bus.step(g);
    for (int j = 0; j < rate / 2; ++j) {
        float l = 0, r = 0;
        bus.shelter(l, r);
    }
    assert(!bus.cabin && !bus.lowL);
    g.shellLeft = 1.15f;
    g.time += .3f;
    bus.step(g);
    assert(bus.count == 3);
    g.shellLeft = .90f;
    g.time += .25f;
    bus.step(g);
    assert(bus.count == 4);
    // A previous lock passes under the playhead. Releasing rewind must
    // neither queue it again nor suppress the next new lock.
    g.time -= 1.5f;
    e.kind = Dart;
    e.hp = 5;
    e.locked = true;
    e.boarded = false;
    bus.clock(g);
    assert(bus.restoring);
    for (int n = 0; n < rate / 6; n++) {
        float l = 0, r = 0;
        bus.mix(l, r);
        if (n > rate / 8)
            assert(l == 0 && r == 0);
    }
    bus.step(g);
    g.time += .3f;
    bus.step(g);
    assert(!bus.count && !bus.grazes);
    e.locked = false;
    g.time += .1f;
    bus.step(g);
    e.locked = true;
    g.time += .1f;
    bus.step(g);
    assert(bus.count == 1);
    bus = {};
    g.rules = FlightRules::preset(FlightRules::Peaceful);
    g.time += timestep;
    bus.step(g);
    assert(!bus.count && !bus.grazes && !bus.line.target);
}

static void listen(FILE *file) {
    for (int kind : {int(Hornet), int(Gunship), int(Dart), int(Harrier), int(Mortar), -1}) {
        Game g;
        Incoming bus;
        g.time = 1;
        if (kind >= 0) {
            auto &e = g.foes[0];
            e.kind = kind;
            e.hp = e.plating();
            e.pos = {8, 1, -6};
            e.locked = true;
        } else {
            g.bulletPast({1.65f, .8f, 0}, {0, .8f, 0});
        }
        bus.step(g);
        double energy[2]{}, maxDuck = 0;
        float peak = 0;
        for (int n = 0; n < rate; ++n) {
            float out[]{0, 0};
            maxDuck = std::max(maxDuck, double(bus.mix(out[0], out[1])));
            for (int k = 0; k < 2; ++k) {
                energy[k] += out[k] * out[k];
                peak = max(peak, abs(out[k]));
            }
            if (file)
                assert(fwrite(out, sizeof(float), 2, file) == 2);
        }
        printf("%d lock or miss   peak %.3f R/L %.2f   score reduction %.2f\n", kind, peak,
               sqrt(energy[1] / energy[0]), maxDuck);
        assert(peak > .04f && peak < .86f && energy[1] > 4 * energy[0]);
        assert(kind < 0 ? !maxDuck : maxDuck > .30);
        assert(bus.cover == 0.f);
    }
}
int main(int argc, char **argv) {
    auto *out = argc == 2 ? std::fopen(argv[1], "wb") : nullptr;
    assert(out || argc == 1);
    checkBursts();
    checkState();
    listen(out);
    if (out)
        std::fclose(out);
}
