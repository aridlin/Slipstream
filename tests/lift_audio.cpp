// Flight 12, two real player simulations and the live room pose codec.
// Optional prefix writes both seats, each side, as stereo f32le at 48 kHz.
#include "../src/sound.cpp"
#include "online.hpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    struct Listener {
        Sound sound;
        FILE *out = nullptr;
        float peak = 0;
        double l = 0, r = 0;
        Listener(const char *prefix, const char *role, int side) {
            sound.mixer = new Sound::Mixer;
            sound.mixer->enabled = true;
            if (prefix) {
                std::string path(prefix);
                path += "-" + std::string(role) + (side == 1 ? "-left.f32" : "-right.f32");
                out = fopen(path.c_str(), "wb");
                assert(out);
            }
        }
        ~Listener() { if (out) assert(!fclose(out)); }
        void tick(const Game &g, int index) {
            float prox = 0, jet = 0, load = 0;
            for (const auto &d : g.fleet) {
                float n = sat(1 - glm::distance(g.p, d.pose.p) / 45);
                if (d.heli())
                    prox = max(n, prox);
                else if (n > jet) {
                    jet = n;
                    load = d.pose.throttle;
                }
            }
            sound.battle(g);
            if (g.flags & Catch) sound.grab();
            sound.enemies(g);
            sound.volumes(1, 0, 1);
            sound.turbine(jet, load);
            sound.update(timestep, g.speed, g.floor < 0, prox, true);
            int frames = (index + 1) * rate / 144 - index * rate / 144;
            float lr[668]{};
            sound.mixer->play(lr, frames);
            if (out) assert(fwrite(lr, sizeof(float), 2 * frames, out) == size_t(2 * frames));
            for (int j = 0; j < frames * 2; ++j) {
                float sample = lr[j];
                assert(std::isfinite(sample));
                peak = std::max(peak, std::abs(sample));
                (j % 2 ? r : l) += double(sample) * sample;
            }
        }
    };
    static void fly(const char *prefix, int side) {
        Game a, b;
        Run run;
        run.begin(1, {});
        run.stage = 12;
        a.stage(run, 0);
        a.linked = a.peerLive = true;
        a.trigger = 99;
        b = a;
        b.team.guest = true;
        flightroom::Wingman toA, toB;
        auto transfer = [](Game &g, const Game &sender, flightroom::Wingman &peer) {
            assert(peer.receive(flightroom::pose(sender), g));
        };
        transfer(a, b, toA);
        transfer(b, a, toB);
        auto &heli = *a.spawn(Gunship, side, 4);
        heli.encounter = 3;
        a.p.y += 7;
        a.floor = -1;
        a.started = true;
        heli.pos = a.p + vec3(1.7f * side, 1.52f, -3.6f);
        a.step({.grab = true});
        for (int i = 0; i < 69; ++i) a.step({});
        for (int i = 0; i < 59 && heli.pilot; ++i) a.step({.fire = true});
        assert(a.captureReady());
        for (int i = 0; i < 35; ++i) a.step({.board = true});
        assert(a.flyingLift());
        transfer(b, a, toB);
        toB.blend(b, .8f);
        b.peerPos = toB.model.p;
        b.step({});
        assert(b.canJoinLift());
        b.step({.board = true});
        Listener pilot(prefix, "pilot", side), rail(prefix, "rail", side);
        int volleys = 0;
        for (int tick = 0; tick < 720; ++tick) {
            if (!(tick % 14)) {
                transfer(a, b, toA);
                transfer(b, a, toB);
            }
            toA.blend(a, timestep);
            toB.blend(b, timestep);
            a.peerPos = toA.model.p;
            b.peerPos = toB.model.p;
            a.pitch = tick < 270 ? .33f : -.09f;
            Input helm{}, gun{};
            helm.x = side * (tick < 220 ? .65f : tick < 440 ? -.53f : .03f);
            helm.f = tick < 165 ? 1.f : tick < 460 ? -.91f : .62f;
            gun.fire = (tick >= 200 && tick < 296) || tick == 358 ||
                       (tick >= 432 && tick < 504);
            a.step(helm);
            b.step(gun);
            assert(a.flyingLift() && b.aboard());
            if (tick >= 160) assert(b.onRail());
            if (b.flags & Volley) ++volleys;
            pilot.tick(a, tick);
            rail.tick(b, tick);
            if (tick == 180) {
                // Both occupants look forward. The rail is outboard and
                // the rotor is above the other shoulder.
                assert(pilot.sound.mixer->airflow.shieldGoal < .2f);
                assert(rail.sound.mixer->airflow.liftRotor.side * side > .2f);
            }
            if (tick == 390) {
                // The one-tick tap also reaches the pilot between polls.
                assert(pilot.sound.mixer->ordnance.rail.serial == 13);
            }
        }
        assert(volleys == 22 && b.team.shots == volleys && a.team.otherShots == volleys);
        assert(pilot.peak < .81f && rail.peak < .81f);
        assert(side > 0 ? pilot.l > 1.8 * pilot.r : pilot.r > 1.8 * pilot.l);
        auto &gun = pilot.sound.mixer->ordnance.rail;
        assert(gun.serial == unsigned(volleys) && !gun.queued && !gun.ringing);
        assert(!rail.sound.mixer->ordnance.rail.serial);
        RailGun reopened;
        reopened.track(a);
        assert(!reopened.queued); // A new output must not replay old fire.
        // A slow response is capped. A dropout cancels anything waiting.
        a.team.otherShots += 9;
        gun.track(a);
        assert(gun.queued == 3);
        a.peerLive = false;
        gun.track(a);
        assert(!gun.queued && !gun.feed.target);
        a.team.otherShots += 4;
        a.peerLive = true;
        gun.track(a);
        assert(!gun.queued);
        a.team.otherShots++;
        gun.track(a);
        assert(gun.queued == 1);
        printf("Mount side %+d, %d volleys, cockpit %.4f, rail %.4f, cockpit L/R %.3f rail L/R %.3f\n",
               side, volleys, pilot.peak, rail.peak, sqrt(pilot.l / pilot.r), sqrt(rail.l / rail.r));
    }
};
int main(int argc, char **argv) {
    AudioTest::fly(argc > 1 ? argv[1] : nullptr, 1);
    AudioTest::fly(argc > 1 ? argv[1] : nullptr, -1);
}
