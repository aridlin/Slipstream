#include "flight.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

// This pilot has exactly the same controls as the player. Planning may branch
// from a copy, but the result only counts if a fresh run wins on the input tape.
namespace {
struct Frame {
    float yaw, pitch;
    Input input;
    void play(Game &g) const {
        g.yaw = yaw;
        g.pitch = pitch;
        g.tick(input);
    }
};
using Tape = std::vector<Frame>;
void steer(Game &g, Tape &tape, float yaw, Input input = {}) {
    // Hold W. Turn at most 310 degrees per second, with no analogue acceleration.
    float diff = std::remainder(yaw - g.yaw, 6.283185307f);
    float turn = clamp(diff, -5.4f * timestep, 5.4f * timestep);
    input.f = 1;
    input.grab = g.floor < 0 && g.velocity.y < 3.6f;
    input.fire = g.mantle >= 0;
    if (g.mantle >= 0)
        input.dive = false;
    if (g.mantle >= 0 && g.rung) {
        input.grab = g.stepHand == 2 || !g.shiftTime;
        input.fire = g.stepHand == 1 || !g.shiftTime;
    }
    float pitch = std::lerp(g.pitch, g.floor < 0 ? -.395f : -.226f, .047f);
    Frame f = {g.yaw + turn, pitch, input};
    f.play(g);
    tape.push_back(f);
}
float runway(const Game &g, int id) {
    auto &d = g.fleet[id];
    auto p = d.pose.local(g.p);
    float lane = !d.compact() && p.z > 6.05f ? (p.x > 0 ? 1.06f : -1.06f) : 0.f;
    float vx = clamp((lane - p.x) * 6.f, -7.f, 7.f);
    return d.pose.yaw - asinf(vx / 16.f);
}
struct Plan {
    float launch, dash, cutoff, side;
    bool glide;
};
float segment(Game &g, Tape &tape, int id, const Plan &plan) {
    const auto &d = g.fleet[id];
    const auto &dest = g.fleet[id + 1];
    // Walk to the takeoff mark, avoiding the vertical fin.
    for (int i = 0; i < 2 || d.pose.local(g.p).z > plan.launch; ++i) {
        if (i > 300 || g.floor != id || g.dead)
            return -100;
        steer(g, tape, runway(g, id));
    }
    const float goalX = dest.compact() ? 0.f : 1.04f * plan.side;
    const float goalZ = dest.compact() ? 1.8f : 9.1f;
    const int dashTick = int(plan.dash / timestep);
    float available = plan.glide ? 1.24f : .91f;
    float start = g.time;
    int bumps = 0;
    for (int frame = 0; frame < 390 && !g.dead; frame++) {
        float age = g.time - start;
        if (g.floor == id + 1)
            break;
        if (frame && g.floor >= 0)
            return -100;
        float eta = clamp(available - age, .1f, 1.35f);
        vec3 aim = dest.at(g.time + eta).world({goalX, 0, goalZ}) - wind * eta;
        float forward = max(3.2f, g.p.z - aim.z);
        float speed = max(15.8f, g.speed);
        if (frame == dashTick)
            speed = 31;
        eta = clamp(forward / speed, .1f, 1.32f);
        aim = dest.at(g.time + eta).world({goalX, 0, goalZ}) - wind * eta;
        float vx = clamp((aim.x - g.p.x) / max(.15f, eta) - g.carry.x, -speed * .87f, speed * .87f);
        Input input;
        input.jump = frame == 0;
        input.dash = frame == dashTick;
        input.hold = plan.glide;
        input.dive = g.p.z - aim.z < plan.cutoff && g.p.y > aim.y + .25f;
        steer(g, tape, -asinf(vx / speed), input);
        if (g.flags & Bump)
            bumps++;
    }
    if (g.dead || g.floor != id + 1)
        return -100;
    vec3 landing = dest.pose.local(g.p);
    if (dest.compact() && landing.z < -.85f)
        return -100;
    if (!dest.compact() && landing.z < .6f)
        return -100;
    // Confirm a clean exit from the tail. Ensure the next takeoff starts
    // on a stable surface even if the nose of a cargo load is outboard.
    while (!dest.compact() && dest.pose.local(g.p).z > 4.9f) {
        steer(g, tape, runway(g, id + 1));
        if (g.floor != id + 1 || g.dead || tape.size() > 600)
            return -100;
    }
    vec3 p = dest.pose.local(g.p);
    return 20 - abs(landing.z - goalZ) * .6f - abs(p.x) * 2.f - bumps * 2.f - (g.time - start);
}
bool prove(unsigned seed, int difficulty, const char *prefix, int wait) {
    Game game;
    game.generate(seed, difficulty);
    Tape proof;
    // Vary the departure phase only if no full-speed route could be found.
    // The test waits with all keys released while the formation is moving.
    for (int t = 0; t < wait; t++) {
        Frame idle{game.yaw, game.pitch, {}};
        proof.push_back(idle);
        idle.play(game);
    }
    const int count = int(game.fleet.size());
    for (int id = 0; id < count - 1; id++) {
        Game best;
        Tape winner;
        float score = -100;
        auto &current = game.fleet[id];
        auto &dest = game.fleet[id + 1];
        float sign = current.base.x > dest.base.x ? 1 : -1;
        for (float dash : {-1.f, .5f, .35f, .7f, .17f, 0.f, .85f}) {
            for (float offset : {0.f, 1.6f, -.8f, 3.8f, 6.f}) {
                if (current.compact() && offset > 3.9f)
                    continue;
                for (float side : {sign, -sign}) {
                    if (dest.compact() && side != sign)
                        continue;
                    for (float cutoff : {-8.f, 5.f, 9.f}) {
                        Game test = game;
                        Tape steps;
                        Plan p = {(current.compact() ? -2.65f : -10.25f) + offset, dash, cutoff, side, true};
                        float q = segment(test, steps, id, p);
                        if (q > score) {
                            score = q;
                            best = std::move(test);
                            winner = std::move(steps);
                        }
                        if (score > 15.5f)
                            break;
                    }
                    if (score > 15.5f)
                        break;
                }
                if (score > 15.5f)
                    break;
            }
            if (score > 15.5f)
                break;
        }
        if (winner.empty()) {
            return false;
        }
        proof.insert(proof.end(), winner.begin(), winner.end());
        game = std::move(best);
    }
    for (int f = 0; f < 250 && !game.won && !game.dead; f++)
        steer(game, proof, runway(game, count - 1));
    Game replay;
    replay.generate(seed, difficulty);
    int touches = 0, counted = 0;
    bool inOrder = true;
    for (const auto &frame : proof) {
        frame.play(replay);
        if (replay.flags & Touch)
            touches++;
        if (replay.floor > counted) {
            inOrder &= replay.floor == counted + 1;
            counted = replay.floor;
        }
    }
    bool ok = replay.won && !replay.dead && replay.last == count - 1 && inOrder && counted == count - 1 &&
              touches == count - 1;
    if (ok && prefix) {
        const std::string path =
            std::string(prefix) + "-" + std::to_string(seed) + "-" + std::to_string(difficulty) + ".txt";
        auto *file = std::fopen(path.c_str(), "w");
        if (!file) {
            std::perror(path.c_str());
            return false;
        }
        float time = 0;
        for (const auto &frame : proof) {
            const auto &i = frame.input;
            std::fprintf(file, "%.9g %.9g %.9g %.9g %.9g %d %d %d %d %d %d\n", time, frame.yaw, frame.pitch,
                         i.x, i.f, i.jump, i.hold, i.dash, i.dive, i.grab, i.fire);
            time += timestep;
        }
        if (std::fclose(file) != 0)
            return false;
    }
    if (ok)
        printf("PASS difficulty %d seed %u delay %d ticks, time %.3f, %d landings, %d touch flags, %d "
               "dashes, %d catches, %zu inputs\n",
               difficulty, seed, wait, replay.elapsed, counted, touches, replay.dashes, replay.grabs,
               proof.size());
    return ok;
}
} // namespace
// Usage: pilot [starting seed] [seed count] [optional replay prefix]
// prefix-<seed>-<mode>.txt stores one frame per line in this order:
// simulation time, yaw, pitch, x, f, jump, hold, dash, dive, grab, fire.
int main(int argc, char **argv) {
    unsigned first = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 1;
    unsigned n = argc > 2 ? std::strtoul(argv[2], nullptr, 10) : 1;
    unsigned failed = 0;
    for (unsigned i = 0; i < n; ++i)
        for (int mode = 0; mode < 3; mode++) {
            bool ok = false;
            for (int wait : {0, 43, 108, 187, 252, 310, 385, 550, 645}) {
                if (prove(first + i, mode, argc > 3 ? argv[3] : nullptr, wait)) {
                    ok = true;
                    break;
                }
            }
            if (!ok) {
                std::printf("FAIL difficulty %d seed %u\n", mode, first + i);
                ++failed;
            }
        }
    return failed ? 1 : 0;
}
