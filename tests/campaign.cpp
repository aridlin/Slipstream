#include "flight.hpp"
#include "formation.hpp"
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <string>

// This pilot may search on copies. Every accepted thirty-stage route then has to
// finish again from a blank logbook using only the recorded controls and choices.
namespace {
struct Frame {
    float time{}, yaw{}, pitch{};
    Input input{};
    void play(Game &g) const {
        g.yaw = yaw;
        g.pitch = pitch;
        g.step(input);
    }
};
using Tape = std::vector<Frame>;
struct Leg {
    Tape tape;
    int shopSlot = -1, upgrade = -1;
    int ticksIdle = 0;
};
using Route = std::array<Leg, stages>;

void drive(Game &g, Tape &tape, float heading, Input input = {}) {
    // W, mouse and the same combat bindings as a player. Keep running toward
    // the intended landing, lifting the crosshair for incoming aircraft.
    input.f = 1;
    if (g.aggressive() && g.shellLeft > 0 && g.shellLeft < .47f && g.floor >= 0 &&
        g.fleet[g.floor].pose.local(g.p).z > -2 && !g.fleet[g.floor].compact())
        input.dash = true;
    float pitch = g.floor < 0 ? -.395f : -.226f;
    if (g.weapon) {
        float nearest = 100;
        for (const auto &e : g.foes) {
            if (e.hp <= 0 || e.mounted())
                continue;
            vec3 delta = e.pos - g.p;
            float range = glm::length(delta);
            if (range < (g.aggressive() ? 19.f : 13.9f) && !g.pulseCD && g.mantle < 0)
                input.pulse = true;
            delta.y -= 1.59f;
            float yaw = atan2f(-delta.x, -delta.z);
            if (range < nearest && abs(yaw - heading) < .38f) {
                nearest = range;
                pitch = clamp(atan2f(delta.y, glm::length(vec2(delta.x, delta.z))), -1.47f, 1.37f);
                // Keep the wings clear during transfers. Shotgun recoil changes the jump arc.
                const bool movesRunner = g.weapon == Shotgun;
                input.fire = range < (g.weapon == Shotgun ? 25.f : 72.f) &&
                             (!movesRunner || (g.floor >= 0 && g.landingAge > .16f && g.speed > 13));
            }
        }
    }
    // Reach for a rung while still rising too fast to grab an ordinary lip.
    const bool rails = g.last + 1 < int(g.fleet.size()) && g.fleet[g.last + 1].climb > 0;
    input.grab = g.floor < 0 && g.ride < 0 && (rails || g.velocity.y < 3.6f);
    if (g.mantle >= 0) {
        input.fire = !g.weapon;
        input.grab = true;
        input.dive = false;
        if (g.weapon)
            input.jump = !g.pulling && !g.shiftTime;
        else if (g.rung) {
            input.grab = g.stepHand == 2 || !g.shiftTime;
            input.fire = g.stepHand == 1 || !g.shiftTime;
        }
    }
    const float limit = 5.4f * timestep;
    float diff = std::remainder(heading - g.yaw, 6.283185307f);
    Frame f{g.time, g.yaw + clamp(diff, -limit, limit), g.pitch + clamp(pitch - g.pitch, -limit, limit),
            input};
    f.play(g);
    tape.push_back(f);
}
float runway(const Game &g, int id) {
    auto &deck = g.fleet[id];
    auto p = deck.pose.local(g.p);
    float lane = deck.finned() && p.z > 6.05f ? (p.x > 0 ? 1.06f : -1.06f) : 0.f;
    float vx = clamp((lane - p.x) * 6.f, -7.f, 7.f);
    return deck.pose.yaw - asinf(vx / 16.f);
}

bool upper = false;
int routeDeck(const Game &g, int first) {
    // The upper sling comes apart on approach at flight 10. Run the
    // permanent-route pilot via its intact lower companion on that fork.
    return upper && !g.fleet[first].breakaway ? first : formation::rowEnd(g.fleet, first);
}
int nextDeck(const Game &g) {
    return routeDeck(g, g.last + 1);
}

struct Approach {
    float launch, dash, dive, side;
};
float jump(Game &g, Tape &tape, int id, Approach a) {
    // A landing can retire several aircraft. Reacquire the target by its
    // absolute station number instead of retaining a reference across step().
    const int target = nextDeck(g) + g.convoy.passed;
    auto dest = [&]() -> const Craft & { return g.fleet[target - g.convoy.passed]; };
    // Space during an armed vault can launch us on the very next tick.
    // The simulation expires one tick of the buffer before testing it.
    const bool vault = g.buffer > timestep;
    for (int i = 0; !vault && a.launch < 16.f && (i < 2 || g.fleet[id].pose.local(g.p).z > a.launch); i++) {
        if (g.convoy.active && g.floor != id && g.hang > 0)
            break;
        if (g.dead || g.floor != id || i >= 300)
            return -100;
        drive(g, tape, runway(g, id));
    }
    vec3 goal = dest().compact() ? vec3(0, 0, 1.8f) : vec3(a.side * 1.04f, 0, abs(a.side) > 2 ? 2.f : 9.1f);
    float start = g.elapsed;
    int bumps = 0, burst = int(a.dash / timestep);
    for (int i = 0; i < 390 && !g.dead && g.floor != target - g.convoy.passed; i++) {
        if (i && g.floor >= 0)
            return -100;
        auto aim = [&](float eta) { return dest().at(g.time + eta).world(goal) - wind * eta; };
        float eta = clamp(1.24f - (g.elapsed - start), .1f, 1.35f);
        float speed = i == burst ? 31.f : max(15.8f, g.speed);
        eta = clamp(max(3.2f, g.p.z - aim(eta).z) / speed, .1f, 1.32f);
        vec3 delta = aim(eta) - g.p;
        float vx = delta.x / max(.15f, eta) - g.carry.x;
        Input input;
        input.jump = i == 0 && !vault;
        input.dash = i == burst;
        input.hold = true;
        input.dive = -delta.z < a.dive && delta.y < -.25f;
        drive(g, tape, -asinf(clamp(vx / speed, -.87f, .87f)), input);
        if (g.flags & Bump)
            bumps++;
    }
    if (g.dead || g.floor != target - g.convoy.passed)
        return -100;
    vec3 landing = dest().pose.local(g.p);
    float limit = dest().compact() ? -.85f : .6f;
    if (g.convoy.active)
        limit = dest().compact() ? -1.32f : -2.f;
    if (landing.z < limit)
        return -100;
    while (!dest().compact() && dest().pose.local(g.p).z > 4.9f) {
        drive(g, tape, runway(g, target - g.convoy.passed));
        if (g.dead || g.floor != target - g.convoy.passed || tape.size() > 600)
            return -100;
    }
    return 20 - abs(landing.z - goal.z) * .6f - abs(dest().pose.local(g.p).x) * 2.f - bumps * 2.f -
           (g.elapsed - start);
}

bool planStage(Game &g, Leg &leg) {
    for (int t = 0; t < leg.ticksIdle; t++) {
        Frame idle{g.time, g.yaw, g.pitch, {}};
        idle.play(g);
        leg.tape.push_back(idle);
    }
    const int last = g.convoy.active ? 118 : int(g.fleet.size()) - 1;
    while (g.last + g.convoy.passed < last) {
        int id = g.floor;
        Game best;
        Tape winner;
        // Stop once we have a clean, usable landing. Hunting for a perfect
        // centre line wastes the whole search on wide wings and climbing rails.
        constexpr float goodLanding = 11.f;
        float score = -100;
        auto &from = g.fleet[id];
        auto &dest = g.fleet[nextDeck(g)];
        float sign = from.base.x > dest.base.x ? 1.f : -1.f;
        for (float dash : {-1.f, .55f, .32f, .74f, .17f, 0.f, .9f}) {
            for (float offset : {0.f, 1.6f, -.8f, 3.8f, 6.f, 30.f}) {
                if (offset && g.buffer > timestep)
                    break; // The buffered vault fixes the launch point.
                if (offset > 15 && !g.convoy.active)
                    continue;
                if (from.compact() && offset > 3.9f && offset < 15)
                    continue;
                for (float side : {sign, -sign, sign * 5.f, sign * 9.f}) {
                    if ((!g.convoy.active && abs(side) > 2) || (dest.compact() && side != sign))
                        continue;
                    for (float dive : {5.f, -8.f, 10.f}) {
                        Game test = g;
                        Tape trial;
                        Approach route{(from.compact() ? -2.65f : -10.25f) + offset, dash, dive, side};
                        float q = jump(test, trial, id, route);
                        if ((g.aggressive() || g.convoy.active) && q > -100 && test.run.hearts < g.run.hearts)
                            q -= 26;
                        if (q > score) {
                            score = q;
                            winner = std::move(trial);
                            best = std::move(test);
                        }
                        if (score > goodLanding)
                            break;
                    }
                    if (score > goodLanding)
                        break;
                }
                if (score > goodLanding)
                    break;
            }
            if (score > goodLanding)
                break;
        }
        if (winner.empty())
            return false;
        leg.tape.insert(leg.tape.end(), winner.begin(), winner.end());
        g = std::move(best);
    }
    if (g.convoy.active)
        return !g.dead && !g.won && !g.shop;
    for (int i = 0; i < 250 && !g.dead && !g.won; i++)
        drive(g, leg.tape, runway(g, last));
    return g.won && !g.dead;
}

// Match pilot.cpp's frame format with the three campaign buttons appended.
// Read the files back so a lost frame, truncated number or swapped field fails.
bool roundTrip(Tape &tape, const std::string &path) {
    auto *out = std::fopen(path.c_str(), "w");
    if (!out) {
        std::perror(path.c_str());
        return false;
    }
    for (auto &f : tape) {
        auto &i = f.input;
        std::fprintf(out, "%.9g %.9g %.9g %.9g %.9g %d %d %d %d %d %d %d %d\n", f.time, f.yaw, f.pitch, i.x,
                     i.f, i.jump, i.hold, i.dash, i.dive, i.fire, i.pulse, i.board, i.grab);
    }
    if (std::fclose(out) != 0)
        return false;
    auto *in = std::fopen(path.c_str(), "r");
    if (!in) {
        std::perror(path.c_str());
        return false;
    }
    bool ok = true;
    for (auto &f : tape) {
        int jump, hold, dash, dive, fire, pulse, board, grab;
        Frame read;
        if (std::fscanf(in, "%f %f %f %f %f %d %d %d %d %d %d %d %d", &read.time, &read.yaw, &read.pitch,
                        &read.input.x, &read.input.f, &jump, &hold, &dash, &dive, &fire, &pulse, &board,
                        &grab) != 13) {
            ok = false;
            break;
        }
        auto &i = read.input;
        i.jump = jump;
        i.hold = hold;
        i.dash = dash;
        i.dive = dive;
        i.fire = fire;
        i.pulse = pulse;
        i.board = board;
        i.grab = grab;
        f = read;
    }
    return std::fclose(in) == 0 && ok;
}

bool deliver(Game &g, Leg &leg, bool replay) {
    auto &run = g.run;
    run.deliver(g.elapsed, g.goal(), g.perfects);
    if (run.stage == stages)
        return g.flagship && g.bossDown && run.book.convoys == 1;
    if (run.stage % 2 == 0) {
        int slot = run.suggestSupply();
        auto id = run.supplyChoices()[slot];
        if (!run.takeSupply(slot))
            return false;
        if (replay)
            std::printf("  choose %s (key %d), %d/%d hearts, %d cash\n", Run::kits[id].title, slot+1,
                        run.hearts, run.capacity, run.cash);
    } else {
        if (!replay) {
            // A single purchase per visit. Never bypass restock or price checks.
            // The input tape has no sale, order, or weapon-switch actions.
            // Fly with the issued riveter and spend only on support gear.
            for (auto wanted : {run.hearts < 3 ? Repair : Overclock, Overclock, Shield, Rescue, Capacitor,
                                Bloodhound, Insulator, Booster, LongReach, JumpJets, Sails, Repair}) {
                auto it = std::find(run.offers.begin(), run.offers.end(), wanted);
                if (it != run.offers.end() && run.cost(wanted) <= run.cash) {
                    leg.shopSlot = int(it - run.offers.begin());
                    leg.upgrade = wanted;
                    break;
                }
            }
        }
        if (leg.shopSlot < 0) {
            ++run.stage;
            return true;
        }
        if (leg.shopSlot < 0 || run.offers[leg.shopSlot] != leg.upgrade || !run.buy(leg.shopSlot))
            return false;
        if (replay)
            std::printf("  buy slot %d (key %d) %s for %d cash, balance %d, depart\n", leg.shopSlot,
                        leg.shopSlot + 1, stock[leg.upgrade].title, run.cost(leg.upgrade), run.cash);
    }
    ++run.stage;
    return true;
}
bool campaign(unsigned seed, int difficulty, const char *prefix) {
    Route route;
    Run run;
    run.begin(seed, {});
    for (auto &leg : route) {
        Game g;
        bool found = false;
        for (int wait : {0, 43, 108, 187, 252, 310, 385, 550, 645}) {
            g.stage(run, difficulty);
            leg.ticksIdle = wait;
            leg.tape.clear();
            if (planStage(g, leg)) {
                found = true;
                break;
            }
        }
        if (!found || !deliver(g, leg, false)) {
            std::fprintf(stderr, "Failed to plan delivery %d\n", run.stage);
            return false;
        }
        run = g.run;
    }
    if (prefix)
        for (int i = 0; i < stages; i++)
            if (!roundTrip(route[i].tape, std::string(prefix) + "-" + std::to_string(i + 1) + ".txt"))
                return false;

    if (prefix) {
        const auto path = std::string(prefix) + "-choices.txt";
        std::ofstream choices(path);
        for (auto &leg : route)
            choices << leg.shopSlot << '\n';
        choices.close();
        if (!choices)
            return false;
        std::ifstream saved(path);
        for (auto &leg : route) {
            const int planned = leg.shopSlot;
            if (!(saved >> leg.shopSlot) || leg.shopSlot != planned)
                return false;
        }
    }
    Run fresh;
    fresh.begin(seed, {});
    std::printf("FRESH REPLAY seed %u difficulty %d empty logbook\n", seed, difficulty);
    int totalShots = 0, totalPulses = 0;
    for (auto &leg : route) {
        Game g;
        g.stage(fresh, difficulty);
        int touched = 0, shots = 0, pulses = 0, saved = 0;
        for (auto &f : leg.tape) {
            if (g.dead || g.won || g.time != f.time)
                return false;
            f.play(g);
            if (g.flags & Fire)
                shots++;
            if (g.flags & Pulse)
                pulses++;
            if (g.flags & Saved)
                saved++;
            if (g.last > touched) {
                int end = formation::rowEnd(g.fleet, touched + 1);
                if (g.last != end || g.floor != routeDeck(g, touched + 1) || !(g.flags & Touch))
                    return false;
                touched = end;
            }
        }
        if (!g.won || g.dead || g.run.hearts <= 0 || touched != int(g.fleet.size()) - 1 || g.floor != touched)
            return false;
        std::printf("stage %d seed %u idle %d ticks %zu time %.3f %s landings %d perfect %d shots %d EMP %d "
                    "kills %d saves %d hearts %d/%d\n",
                    fresh.stage, g.seed, leg.ticksIdle, leg.tape.size(), g.elapsed, g.grade(), touched,
                    g.perfects, shots, pulses, g.run.kills - fresh.kills, saved, g.run.hearts,
                    g.run.capacity);
        totalShots += shots;
        totalPulses += pulses;
        if (!deliver(g, leg, true))
            return false;
        fresh = g.run;
    }
    if (fresh.book.convoys != 1 || fresh.book.bestStage != stages || !totalShots || !totalPulses ||
        !fresh.kills || fresh.book.parts != run.book.parts || fresh.cash != run.cash ||
        fresh.clock != run.clock)
        return false;
    std::printf("PASS %d deliveries %.3f seconds %d parts %d cash %d kills %d shots %d EMP\n", stages,
                fresh.clock, fresh.book.parts, fresh.cash, fresh.kills, totalShots, totalPulses);
    return true;
}
bool endurance(int day, int route, bool peaceful) {
    auto rules = FlightRules::preset(peaceful ? FlightRules::Peaceful : FlightRules::Standard);
    Game g, replay;
    Leg leg;
    g.endless(day, route, rules);
    if (!planStage(g, leg)) {
        std::fprintf(stderr, "Stopped on endless deck %d, day %d, route %d\n", g.last + g.convoy.passed, day,
                     route);
        return false;
    }
    replay.endless(day, route, rules);
    for (auto &frame : leg.tape) {
        frame.play(replay);
        if (peaceful && (replay.weapon || replay.run.second || replay.run.rotary || replay.run.airburst ||
                         replay.wave || replay.shellLeft || replay.convoy.ranked || replay.convoy.gift ||
                         std::any_of(replay.foes.begin(), replay.foes.end(), [](const Enemy &e) { return e.hp; })))
            return false;
    }
    if (peaceful && replay.run.scrap != 3 * replay.convoy.pickups + int(leg.tape.size()) / (144 * Game::scrapSeconds))
        return false;
    auto &c = replay.convoy;
    if (replay.dead || replay.p != g.p || c.metres != g.convoy.metres || c.metres < 3000 ||
        c.passed + replay.last != 118 || c.pickups != 16 || !c.offset || replay.fleet.front().orbit <= 0)
        return false;
    std::printf("PASS %s day %d, route %d, %d m, %d supplies, %zu inputs replayed.\n",
                peaceful ? "Peaceful" : "Standard", day, route, c.metres,
                c.pickups, leg.tape.size());
    return true;
}
} // namespace

// campaign [seed] [difficulty] [optional tape prefix, e.g. work/stage]
int main(int argc, char **argv) {
    if (argc == 4 && (std::string(argv[1]) == "--endless" || std::string(argv[1]) == "--peaceful"))
        return endurance(std::atoi(argv[2]), std::atoi(argv[3]), std::string(argv[1]) == "--peaceful") ? 0 : 1;
    unsigned seed = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 1;
    int difficulty = argc > 2 ? std::atoi(argv[2]) : 0;
    upper = std::getenv("SLIP_UPPER") != nullptr;
    return campaign(seed, difficulty, argc > 3 ? argv[3] : nullptr) ? 0 : 1;
}
