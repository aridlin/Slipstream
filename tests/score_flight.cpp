// Match the existing sortie.cpp launcher / hijack takes with an uninterrupted
// movement take. The route pilot never installs a planned pose in the flight.
#define main unusedCampaignCommand
#include "campaign.cpp"
#undef main
#include "../src/sound.cpp"
#include <cassert>

struct AudioTest {
    static void take(const char *prefix, bool scoreOnly, bool glide) {
        const auto rules = FlightRules::preset(FlightRules::Peaceful);
        Game plan, g;
        Leg leg;
        leg.ticksIdle = 3 * 144;
        plan.endless(20819, 0, rules);
        if (glide) {
            // Aim below the launch wing, jump as the rocket primes and
            // hold the wingsuit until feet touch the first moving deck.
            for (int n = 0; n < 7 * 144; ++n) {
                Input i{};
                i.rocket = n == 122;
                i.jump = n == 144;
                i.f = n >= 144 && n < 538;
                i.hold = n >= 144;
                const float pitch = n < 240 ? std::max(-1.39f, plan.pitch - .04f)
                                            : std::min(-.24f, plan.pitch + .04f);
                leg.tape.push_back({plan.time, 0, pitch, i});
                leg.tape.back().play(plan);
            }
        } else {
            assert(planStage(plan, leg, 11));
        }
        g.endless(20819, 0, rules);
        Sound s;
        s.mixer = new Sound::Mixer;
        s.mixer->enabled = true;
        s.mixer->effectLevel = !scoreOnly;
        std::ofstream out;
        if (prefix) {
            out.exceptions(std::ofstream::failbit | std::ofstream::badbit);
            out.open(std::string(prefix) + (glide ? "/glide" : "/transfer") + (scoreOnly ? "-music.f32" : "-mix.f32"), std::ios::binary);
        }
        int tick = 0, longest = 0, airborne = 0, high = 0, transfers = 0;
        float peak = 0;
        double power = 0;
        for (auto &frame : leg.tape) {
            frame.play(g);
            assert(!g.dead && !g.won && !g.slowed);
            if (!scoreOnly && ((g.flags & Touch) || !(tick % 144)))
                std::printf("t %.3f floor %2d style %4d chain %d\n", tick / 144., g.floor,
                            g.style.score(), g.style.chain);
            if (g.floor < 0 && g.ride < 0 && g.mantle < 0)
                longest = std::max(longest, ++airborne);
            else airborne = 0;
            high = std::max(high, g.style.score());
            transfers += bool(g.flags & Touch);
            s.battle(g);
            if (g.flags & Foot) s.step();
            if (g.flags & Touch) s.land(g.slam);
            if (g.flags & Bump) s.land(.9f);
            if (g.flags & Burst) s.dash();
            if (g.flags & Catch) s.grab();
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
            s.volumes(1.f, 1.f, !scoreOnly);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size() - 1), g.flags, 1, false, g.seed);
            s.turbine(turb, throttle);
            s.update(timestep, g.speed, g.floor < 0, prox, true);
            const int count = (tick + 1) * 48000 / 144 - tick * 48000 / 144;
            float buffer[2 * 334]{};
            s.mixer->render(buffer, count);
            for (int i = 0; i < count * 2; ++i) {
                assert(std::isfinite(buffer[i]));
                peak = std::max(peak, std::abs(buffer[i]));
                power += double(buffer[i]) * buffer[i];
            }
            if (prefix) out.write(reinterpret_cast<const char *>(buffer), 2 * count * sizeof(float));
            ++tick;
        }
        assert(g.p == plan.p && g.style.points == plan.style.points);
        std::printf("%d ticks, %d touchdowns, %.2f s flight, %d style, %s peak %.4f RMS %.4f\n",
                    tick, transfers, longest / 144., high, scoreOnly ? "score" : "mix",
                    peak, std::sqrt(power / (2 * (tick * 48000 / 144))));
        assert(peak > .08f && peak < .81f);
        if (glide) assert(longest > 340 && g.floor == 1 && transfers == 1);
        else assert(longest > 72 && transfers > 5 && high >= 320);
    }
};
int main(int argc, char **argv) {
    for (bool glide : {true, false})
        for (bool scoreOnly : {false, true})
            AudioTest::take(argc > 1 ? argv[1] : nullptr, scoreOnly, glide);
}
