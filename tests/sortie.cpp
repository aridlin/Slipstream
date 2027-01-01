// Real 144 Hz controls in the first waves of flights 15 and 9. Compile the
// same source on each revision, then compare the control tapes byte for byte.
// The output directory must exist. Streams are interleaved stereo f32, 48 kHz.
#include "../src/sound.cpp"
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>

namespace {
enum Route { Launcher, Theft, Cable };

Input steer(Game &g, Route route, int tick) {
    Input i{};
    i.f = tick < 12; // Start the wave by moving on the first deck.
    if (route == Cable) {
        i.dash = tick == 448;
        return i;
    }
    const auto &e = g.foes[0];
    if (e.hp && !e.stolen && !g.inCabin()) {
        // Follow the silhouette for a direct hit, or the near hatch to climb in.
        vec3 delta = e.pos - g.p - vec3(0, g.eyeHeight(), 0);
        if (route == Theft)
            delta += mat3(Y(e.yaw)) * vec3(-1.7f * e.side, -.24f, .48f);
        const float turn = std::remainder(atan2f(-delta.x, -delta.z) - g.yaw, 6.283185f);
        g.yaw += glm::clamp(turn, -.045f, .045f);
        const float angle = atan2f(delta.y, glm::length(vec2(delta.x, delta.z)));
        g.pitch += glm::clamp(angle - g.pitch, -.045f, .045f);
    }
    if (route == Launcher) {
        i.rocket = tick == 238;
    } else if (g.inCabin()) {
        i.fire = e.pilot && g.rideTime > .45f;
        i.board = !e.pilot;
        i.jump = e.stolen;
    } else if (!g.run.rotary) {
        i.jump = i.dash = tick == 355;
        i.grab = tick >= 355;
        if (i.grab)
            i.f = 1;
    } else {
        // Bail out, spend the stolen belt on lift, dash to the third wing.
        g.pitch += glm::clamp((tick > 773 ? -.24f : -1.4f) - g.pitch, -.05f, .05f);
        g.yaw += glm::clamp(atanf(.15f) - g.yaw, -.045f, .045f);
        i.board = g.pitch < -.97f;
        i.f = tick > 592 && tick < 930;
        i.dash = tick == 737;
        i.grab = tick >= 930 && g.floor < 0;
    }
    return i;
}

struct Events {
    int launch = -1, kill = -1, board = -1, pilotHits = 0, theft = -1, bail = -1, landing = -1;
    int firstSpin = -1, spinTicks = 0, rounds = 0, tow = -1, release = -1;
    float miss = 100, close = 100;
    void observe(const Game &g, int t) {
        const auto &e = g.foes[0];
        if (e.kind == Gunship) {
            if ((g.flags & Fire) && g.rocket.active && g.rocket.target == 0 &&
                glm::dot(g.sight(), glm::normalize(e.pos - g.p - vec3(0, g.eyeHeight(), 0))) > .995f)
                launch = t;
            if ((g.flags & (Kill | Detonation)) == (Kill | Detonation) && !e.hp && g.run.kills == 1) {
                kill = t;
                if (launch >= 0 && !g.rocket.active)
                    miss = glm::distance(g.blastPoint, e.pos);
            }
            if ((g.flags & Board) && g.inCabin() && !e.stolen)
                board = t;
            if (g.inCabin() && (g.flags & Fire) && (g.flags & Contact))
                ++pilotHits;
            if ((g.flags & Snap) && g.inCabin() && !e.pilot && e.stolen && g.run.rotary)
                theft = t;
            if (e.stolen && !g.inCabin() && (g.flags & Leap))
                bail = t;
        } else if (e.kind == Winch && e.hp) {
            close = std::min(close, glm::distance(e.pos, g.p));
            if (e.volley && tow < 0)
                tow = t;
            if (!e.volley && (g.flags & Snap) && (g.flags & Burst))
                release = t;
        }
        if (g.spinning) {
            if (!spinTicks++)
                firstSpin = t;
            rounds += bool(g.flags & Volley);
        }
        if ((g.flags & Touch) && g.floor == 2)
            landing = t;
    }
    bool check(Route route, const Game &g) const {
        if (route == Launcher) {
            std::printf("  lock %d kill %d blast offset %.3f m\n", launch, kill, miss);
            return launch >= 0 && kill > launch && miss < 4;
        }
        if (route == Theft) {
            std::printf("  board %d pilot hits %d steal %d exit %d spin %d (%d ticks, %d rounds) crash %d land %d\n",
                        board, pilotHits, theft, bail, firstSpin, spinTicks, rounds, kill, landing);
            return board >= 0 && pilotHits == 3 && theft > board && bail > theft && firstSpin > bail &&
                   spinTicks == 144 && rounds == 18 && kill > bail && landing > kill && g.floor == 2;
        }
        std::printf("  tow %d dash release %d closest %.3f m\n", tow, release, close);
        return tow >= 0 && release > tow + 30 && close < 19 && g.floor >= 0;
    }
};
}

struct AudioTest {
    static bool take(const std::string &destination, Route route, bool music) {
        const std::string name = route == Launcher ? "gunship" : route == Theft ? "hijack" : "winch";
        const std::string base = destination + "/" + name + (music ? "-mix" : "");
        Run r;
        r.begin(1, {});
        r.stage = route == Cable ? 9 : 15;
        Game g;
        g.stage(r, 0);
        Sound s, replay;
        if (!music && !replay.openBounce())
            throw std::runtime_error("Replay mixer unavailable");
        s.mixer = new Sound::Mixer;
        s.mixer->enabled = true;
        std::ofstream out(base + ".f32", std::ios::binary), tape(base + ".txt");
        out.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        tape.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        tape << std::setprecision(9);
        Events events;
        float peak = 0;
        int clipped = 0;
        double mono = 0, stereo = 0;
        const int ticks = (route == Launcher ? 4 : route == Theft ? 8 : 5) * 144;
        for (int tick = 0; tick < ticks; ++tick) {
            Input i = steer(g, route, tick);
            tape << tick << ' ' << g.yaw << ' ' << g.pitch << ' ' << i.f << ' ' << i.jump << ' '
                 << i.dash << ' ' << i.grab << ' ' << i.fire << ' ' << i.rocket << ' ' << i.board << '\n';
            g.step(i);
            if (g.dead || g.won)
                throw std::runtime_error("Premature end: " + name);
            events.observe(g, tick);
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
            s.volumes(1.f, music ? 1.f : 0.f, 1.f);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size() - 1), g.flags, 1, !music, g.seed);
            s.turbine(turb, throttle);
            s.update(timestep, g.speed, g.floor < 0, prox, true);
            int count = (tick + 1) * 48000 / 144 - tick * 48000 / 144;
            float buffer[2 * 334]{};
            s.mixer->render(buffer, count);
            if (!music) {
                float copy[2 * 334]{};
                replay.bounce(g, copy, count);
                if (!std::equal(buffer, buffer + 2 * count, copy))
                    throw std::runtime_error("Replay mix differs from live controls: " + name);
            }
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
        }
        tape.close();
        out.close();
        std::printf("%s%s peak %.5f mono/stereo %.4f full scale samples %d\n",
                    name.c_str(), music ? "-mix" : "", peak, sqrt(mono/stereo), clipped);
        return events.check(route, g) && peak > .01f && !clipped && mono > .1 * stereo;
    }
};

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    bool ok = true;
    for (bool music : {false, true})
        for (auto route : {Launcher, Theft, Cable})
            ok &= AudioTest::take(argv[1], route, music);
    return !ok;
}
