// Sample-accurate offline playback of recorded flight inputs and scripted
// range drills. No device, wall clock, display, profile or network required.
#include "../src/sound.cpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>

struct AudioTest {
    inline static int overloads = 0;
    static void take(const std::string &name, const std::string &destination, bool music,
                     int primary = 0, std::istream *tape = nullptr, Run *campaign = nullptr, int slot = -1) {
        Run r;
        if (campaign)
            r = *campaign;
        else
            r.begin(1, {});
        if (!tape) {
            r.stage = 3;
            r.gun = primary ? primary : Riveter;
            r.scrap = 40;
            r.rotary = true;
            r.airburst = true;
        }
        Game g;
        g.stage(r, 0);
        Sound s;
        s.mixer = new Sound::Mixer;
        s.mixer->enabled = true;
        std::ofstream out(destination + "/" + name + (music ? "-mix" : "") + ".f32", std::ios::binary);
        out.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        int tick = 0, feet = 0, shots = 0, pulses = 0, volleys = 0, blasts = 0, catches = 0;
        float peak = 0;
        int clipped = 0, near = 0;
        double mono = 0, stereo = 0;
        while (tape || tick < 144 * 5) {
            Input i{};
            if (tape) {
                float t;
                if (!(*tape >> t >> g.yaw >> g.pitch >> i.x >> i.f >> i.jump >> i.hold >>
                      i.dash >> i.dive >> i.fire >> i.pulse >> i.board >> i.grab))
                    break;
                if (g.dead || g.won || g.time != t)
                    throw std::runtime_error("Tape desynchronised");
            } else {
                g.pitch = .045f;
                if (primary)
                    i.fire = tick == 72 || tick == 395;
                else if (name == "launcher")
                    i.rocket = tick == 76 || tick == 162;
                else if (name == "rotary")
                    i.board = (tick > 54 && tick < 327) || (tick > 435 && tick < 550);
                else
                    i.pulse = tick == 108;
            }
            g.step(i);
            s.battle(g);
            near += (g.flags & NearMiss) != 0;
            if (g.flags & Foot) { ++feet; s.step(); }
            if (g.flags & Touch) s.land(g.slam);
            if (g.flags & Bump) s.land(.9f);
            if (g.flags & Burst) s.dash();
            if (g.flags & Catch) { ++catches; s.grab(); }
            if (g.flags & Fire) ++shots;
            if (g.flags & Pulse) ++pulses;
            if (g.flags & Volley) ++volleys;
            if (g.flags & (Blast | Detonation)) ++blasts;
            float prox = 0, throttle = 0, turb = 0;
            for (const auto &d : g.fleet) {
                float n = sat(1.f - glm::length(g.p - d.pose.p) / 45);
                if (d.heli())
                    prox = max(n, prox);
                else if (n > turb) {
                    throttle = d.pose.throttle;
                    turb = n;
                }
            }
            s.enemies(g);
            s.volumes(1.f, music ? 1.f : 0.f, 1.f);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size() - 1), g.flags, 1, !music, g.seed);
            s.turbine(turb, throttle);
            s.update(timestep, g.speed, g.floor < 0, prox, true);
            int count = (tick + 1) * 48000 / 144 - tick * 48000 / 144;
            float buffer[2 * 334]{};
            s.mixer->render(buffer, count);
            for (int n = 0; n < 2 * count; ++n) {
                if (!std::isfinite(buffer[n]))
                    throw std::runtime_error("Non-finite mix");
                peak = std::max(peak, std::abs(buffer[n]));
                clipped += std::abs(buffer[n]) >= 1;
                stereo += double(buffer[n]) * buffer[n];
                if (n % 2) {
                    const double centre = (buffer[n] + buffer[n-1]) * .5;
                    mono += 2 * centre * centre;
                }
            }
            out.write(reinterpret_cast<const char *>(buffer), 2 * count * sizeof(float));
            ++tick;
        }
        std::printf("%s%s ticks %d steps %d catches %d shots %d EMP %d minigun %d blasts %d won %d peak %.5f\n",
                    name.c_str(), music ? "-mix" : "", tick, feet, catches, shots, pulses, volleys, blasts, g.won, peak);
        if (campaign) {
            std::printf("  locks %u, passing rounds %u/%d\n", s.mixer->incoming.count,
                        s.mixer->incoming.grazes, near);
            std::printf("  mono / stereo %.4f, full scale samples %d\n", sqrt(mono/stereo), clipped);
            std::fflush(stdout);
            if (!g.won || !tape->eof() || !feet || !(mono > .1 * stereo))
                throw std::runtime_error("Campaign audio replay failed " + name);
            auto &state = g.run;
            state.deliver(g.elapsed, g.goal(), g.perfects);
            if (state.stage < stages) {
                if (state.stage % 2 == 0) {
                    if (!state.takeSupply(state.suggestSupply()))
                        throw std::runtime_error("Missing supply after " + name);
                } else if (slot != -1 && (slot < 0 || slot > 2 || !state.buy(slot)))
                    throw std::runtime_error("Missing purchase after " + name);
                ++state.stage;
            }
            *campaign = state;
            if (clipped)
                ++overloads;
        }
        if (peak < .01f || (!campaign && peak >= 1.f) || (tape && (!g.won || !feet)) || (primary && !shots) ||
            (name == "rotary" && !volleys) || (name == "emp" && !pulses) || (name == "launcher" && !shots))
            throw std::runtime_error("Failed " + name);
    }
};
int main(int argc, char **argv) {
    // work/campaign 1 0 PREFIX writes all thirty tapes plus the actual shop choices.
    // Always visit every flight so a single loud impact cannot hide another.
    if (argc == 4 && std::string(argv[1]) == "--campaign") {
        Run run;
        run.begin(1, {});
        const std::string prefix = argv[2];
        std::ifstream choices(prefix + "-choices.txt");
        for (int i = 1; i <= stages; ++i) {
            int slot;
            std::ifstream input(prefix + "-" + std::to_string(i) + ".txt");
            if (!input || !(choices >> slot) || run.stage != i)
                throw std::runtime_error("Missing flight or choices " + std::to_string(i));
            AudioTest::take("stage-" + std::to_string(i), argv[3], true, 0, &input, &run, slot);
        }
        std::printf("%d stages replayed, %d with full scale samples\n", stages, AudioTest::overloads);
        return AudioTest::overloads || run.book.convoys != 1;
    }
    if (argc != 3)
        return 2;
    for (bool music : {false,true}) {
        std::ifstream tape(argv[1]);
        AudioTest::take("flight", argv[2], music, 0, &tape);
        AudioTest::take("shotgun", argv[2], music, Shotgun);
        AudioTest::take("rotary", argv[2], music);
        AudioTest::take("launcher", argv[2], music);
        AudioTest::take("emp", argv[2], music);
        AudioTest::take("harpoon", argv[2], music, Harpoon);
    }
}
