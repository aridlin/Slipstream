// Compare the game at c130a3d and 8386ab9 with the same real 144 Hz input tapes.
// The pilot runs only on 8386ab9. No save, live device, synthetic cue or injected event.
#include "../src/sound.cpp"
#include "../src/rewind.hpp"
#include <iomanip>
#include <stdexcept>
#define main pilot_main
#include "campaign.cpp"
#undef main

namespace {
void requireTake(bool valid, const char *why) {
    if (!valid) throw std::runtime_error(why);
}

Game startFlight(bool storm, bool combat) {
    Run run;
    run.begin(combat && storm ? 2 : 1, {});
    run.stage = storm ? 27 : 7;
    Game g;
    if (!combat) g.rules.enemiesPct = 0;
    g.stage(run, 0);
    return g;
}

void planFlight(const std::string &path, bool combat) {
    Game g = startFlight(true, combat);
    Leg leg;
    requireTake(planStage(g, leg) && roundTrip(leg.tape, path), "pilot or input tape failed");
}
}

struct AudioTest {
    static void take(const std::string &root, bool storm, bool combat, bool music) {
        const std::string name = !storm ? "rewind" : combat ? "front" : "clearing";
        const std::string base = root + name + (music ? "-score" : "-fx");
        std::ofstream out(base + ".f32", std::ios::binary), input(base + ".txt");
        out.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        input.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        input << std::setprecision(9);
        std::ifstream tape;
        if (storm) tape.open(name + ".tape");
        Game g = startFlight(storm, combat);
        Rewind r;
        Sound s;
        s.mixer = new Sound::Mixer;
        auto &m = *s.mixer;
        m.enabled = true;
        m.scoreLevel = m.scoreTarget = music ? 1.f : 0.f;
        const int from = storm ? 0 : 288; // Keep first two seconds of idle as pre-roll.
        int death = -1, restored = -1, shots = 0, repeated = 0, locked = 0, flash = 0;
        int samples = 0, t = 0;
        float peak = 0;
        unsigned warnings = 0;
        printf("%s seed=%u quiet=%d\n", base.c_str(), g.seed, g.run.quietFlight);
        for (; t < (storm ? 4000 : 1368); ++t) {
            Frame frame{};
            Input &i = frame.input;
            if (storm) {
                if (!(tape >> frame.time >> frame.yaw >> frame.pitch >> i.x >> i.f >> i.jump
                           >> i.hold >> i.dash >> i.dive >> i.fire >> i.pulse >> i.board >> i.grab))
                    break;
                g.yaw = frame.yaw;
                g.pitch = frame.pitch;
            } else {
                // Step off the lead wing while firing. Miss the next deck,
                // rewind automatically, then stop just short of the edge.
                i.f = (t >= 340 && t <= 646) || (t >= 868 && t < 876);
                i.fire = i.leftPress = t == 376 || t == 438 || t == 500 || t == 551 || t == 604;
            }
            input << t << ' ' << frame.yaw << ' ' << frame.pitch << ' ' << i.x << ' ' << i.f << ' '
                  << i.jump << i.hold << i.dash << i.dive << i.fire << i.pulse << i.board << i.grab
                  << i.leftPress << '\n';
            const float sec = (t - from) / 144.f;
            int notes = 0;
            if (r.active) {
                r.advance(g, timestep);
                if (!r.active) {
                    restored = t;
                    printf("  %.3fs returned to deck\n", sec);
                }
            } else {
                requireTake(!g.dead && !g.won, "flight ended early");
                r.record(g);
#ifdef CURRENT
                r.play(g);
                const int delay = m.storm.roll.delay;
#endif
                g.step(i);
                notes = g.flags;
                s.battle(g);
                if (notes & Foot) s.step();
                if (notes & Touch) s.land(g.slam);
                if (notes & Bump) s.land(.9f);
                if (notes & Burst) s.dash();
                if (notes & Catch) s.grab();
                if (notes & Fire) ++shots;
                if (m.incoming.count > warnings) {
                    warnings = m.incoming.count;
                    printf("  %.3fs enemy warning %u\n", sec, warnings);
                }
                if (g.dead) {
                    requireTake(!storm && death < 0, "unexpected defeat");
                    death = t;
                    r.start(g);
                    notes = 0;
                    printf("  %.3fs missed wing, rewind started\n", sec);
                }
                if (restored >= 0)
                    for (auto &e : g.foes)
                        if (e.hp > 0 && e.locked) ++locked;
#ifdef CURRENT
                if (g.echo.fired) {
                    ++repeated;
                    printf("  %.3fs echo shot %d (cue count %u)\n", sec, repeated, m.echo.count);
                }
                if (m.storm.roll.delay > delay) {
                    ++flash;
                    printf("  %.3fs bolt -> %.3fs rumble, stereo %.2f gain %.3f\n",
                           sec, sec + m.storm.roll.delay / 48000.f, m.storm.targetPan, m.storm.targetGain);
                }
                if (storm && !(t % 576))
                    printf("  %.3fs progress %.2f weather %.3f\n", sec, g.progressZ() / g.dist, g.stormStrength());
#endif
            }
            float prox = 0, turb = 0, throttle = 0;
            for (const auto &d : g.fleet) {
                float n = sat(1.f - glm::length(g.p - d.pose.p) / 45);
                if (d.heli()) prox = max(n, prox);
                else if (n > turb) {
                    turb = n;
                    throttle = d.pose.throttle;
                }
            }
            s.enemies(g);
            float back = r.active ? sinf(r.phase * 3.14159265f) : 0.f;
            s.volumes(1.f, music ? 1.f - back * .79f : 0.f, 1.f - back * .22f, back);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size() - 1), notes, g.dead ? 5 : 1, !music, g.seed);
            s.turbine(turb, throttle);
            s.update(timestep, g.speed, g.floor < 0, prox, true);
            int n = (t + 1) * 48000 / 144 - t * 48000 / 144;
            float buffer[334 * 2]{};
            m.render(buffer, n);
            if (t < from) continue;
            for (int j = 0; j < n * 2; ++j) {
                requireTake(std::isfinite(buffer[j]), "non-finite sample");
                peak = max(peak, fabsf(buffer[j]));
            }
            out.write(reinterpret_cast<const char *>(buffer), 2 * n * sizeof(float));
            samples += n;
        }
        printf("  %d ticks, %d frames, sample peak %.5f, shots %d, locks %d, win %d, hp %d\n",
               t, samples, peak, shots, locked, g.won, g.run.hearts);
        requireTake(peak > .01f && peak < 1.f, "output silent or clipped");
        if (storm) {
            requireTake(tape.eof() && g.won && !g.dead && (combat ? shots > 0 : !shots), "pilot failed");
#ifdef CURRENT
            requireTake(flash > 0 && g.stormStrength() < .01f, "storm did not clear");
#endif
        } else {
            requireTake(death == 646 && restored == 867 && locked && !g.dead, "rewind failed");
#ifdef CURRENT
            requireTake(repeated == 5 && m.echo.count >= 5, "echo silent");
#endif
        }
    }
};

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const std::string root = argv[1];
    if (root == "plan") {
        planFlight("clearing.tape", false);
        planFlight("front.tape", true);
    } else for (bool music : {false, true}) {
        AudioTest::take(root, false, true, music);
        AudioTest::take(root, true, false, music);
        AudioTest::take(root, true, true, music);
    }
}
