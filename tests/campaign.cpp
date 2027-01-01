#include "flight.hpp"
#include "rewind.hpp"
#include "formation.hpp"
#include <charconv>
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
    bool slip = false;
    void play(Game &g) const {
        g.yaw = yaw;
        g.pitch = pitch;
        // Match one simulation tick's wall time with or without Time Slip.
        if (slip || g.slowed)
            g.timeStep(slip ? timestep / .35f : timestep, slip);
        g.step(input);
    }
};
using Tape = std::vector<Frame>;
struct Purchase {
    int slot, item, price;
};
struct Leg {
    std::vector<Purchase> orders;
    int supplySlot = -1, supply = -1;
    // Expected results are compared after replay, never restored to the pilot.
    Run departure;
    vec3 landing{};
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
    // Keep enough charge for a whole simulation tick. Record the held
    // button, so a replay cannot get the rig bonus without paying for it.
    if (g.run.rig && g.floor < 0 && g.mantle < 0 && g.ride < 0 &&
        g.yb * g.timeSlipDuration() > timestep / .35f)
        f.slip = (g.rigActive(Deadeye) && input.fire && g.cool <= timestep) ||
                 (g.rigActive(Flywheel) && g.airborne > .14f && g.airborne < .31f);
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
    bool skim = false;
};
float jump(Game &g, Tape &tape, int id, Approach a) {
    // A landing can retire several aircraft. Reacquire the target by its
    // absolute station number instead of retaining a reference across step().
    const int target = nextDeck(g) + g.convoy.passed;
    auto dest = [&]() -> const Craft & { return g.fleet[target - g.convoy.passed]; };
    // Space during an armed vault can launch us on the very next tick.
    // The simulation expires one tick of the buffer before testing it.
    const bool vault = g.buffer > timestep;
    // The wider search used by Endless also finds routes with the
    // altered jump and reach presets. The recorded pilot must still
    // land on the correct moving surface and clear the whole flight.
    for (int i = 0; !vault && a.launch < 16.f && (i < 2 || g.fleet[id].pose.local(g.p).z > a.launch); i++) {
        if ((g.convoy.active || g.run.rig) && g.floor != id && g.hang > 0)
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
        // Clip the near wingtip wake, then bank back towards the fuselage.
        if (a.skim)
            goal = g.coilDeck == id ? vec3(0, 0, 5) : vec3(a.side, 0, 16);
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
    if (g.convoy.active || g.run.rig)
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

bool planStage(Game &g, Leg &leg, int stations = 118) {
    for (int t = 0; t < leg.ticksIdle; t++) {
        Frame idle{g.time, g.yaw, g.pitch, {}};
        idle.play(g);
        leg.tape.push_back(idle);
    }
    const int last = g.convoy.active ? stations : int(g.fleet.size()) - 1;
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
        if (g.rigActive(SlipCoil) && !g.extra && !dest.compact() && dest.style != 5) {
            for (float offset : {2.f, 6.f, 0.f}) {
                Game test = g;
                Tape trial;
                Approach skim{(from.compact() ? -2.65f : -10.25f) + offset, -1, 5, sign * 12.5f, true};
                float q = jump(test, trial, id, skim);
                if (q > -100 && test.coilDeck == id && test.run.hearts >= g.run.hearts) {
                    score = 30;
                    winner = std::move(trial);
                    best = std::move(test);
                    break;
                }
            }
        }
        for (float dash : {-1.f, .55f, .32f, .74f, .17f, 0.f, .9f}) {
            if (score > goodLanding)
                break;
            for (float offset : {0.f, 1.6f, -.8f, 3.8f, 6.f, 30.f}) {
                if (offset && g.buffer > timestep)
                    break; // The buffered vault fixes the launch point.
                if (offset > 15 && !g.convoy.active && !g.run.rig)
                    continue;
                if (from.compact() && offset > 3.9f && offset < 15)
                    continue;
                for (float side : {sign, -sign, sign * 5.f, sign * 9.f}) {
                    if ((!g.convoy.active && !g.run.rig && abs(side) > 2) || (dest.compact() && side != sign))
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

// A build is either one rig kept for 25 flights or a swap at every
// eligible visit. In this mode the tape stays in memory. The original
// 13-column files and one-key choices remain compatible with --verify.
constexpr int rotateRigs = Count;
int targetRig(int build, int stop) {
    return build == rotateRigs ? FirstRig + (max(0, stop - interval) / 4) % (Count - FirstRig) : build;
}
bool purchase(Run &run, Purchase order) {
    if (order.slot < 0 || order.slot > 3)
        return false;
    const bool shuffle = order.slot == 3;
    if (shuffle ? !run.canReroll() : run.offers[order.slot] != order.item)
        return false;
    const int cost = shuffle ? run.rerollCost() : run.cost(order.item);
    const int before = run.cash;
    if (cost != order.price || !run.buy(order.slot) || run.cash != before - cost || run.cash < 0)
        return false;
    if (order.item < FirstRig)
        return true;
    for (int id = FirstRig; id < Count; ++id)
        if (run.has(id) != (id == order.item))
            return false;
    return run.rig == order.item;
}
bool outfit(Run &run, Leg &leg, int build, bool replay) {
    if (replay) {
        for (const auto &order : leg.orders) {
            if (!purchase(run, order))
                return false;
            std::printf("  key %c %s for %d cash, balance %d\n", order.slot == 3 ? 'R' : '1' + order.slot,
                        order.slot == 3 ? "restock" : stock[order.item].title, order.price, run.cash);
        }
        return true;
    }
    auto buy = [&](int slot) {
        int id = slot == 3 ? -1 : run.offers[slot];
        Purchase order{slot, id, slot == 3 ? run.rerollCost() : run.cost(id)};
        if (!purchase(run, order))
            return false;
        leg.orders.push_back(order);
        return true;
    };
    auto find = [&](int id) {
        return int(std::find(run.offers.begin(), run.offers.end(), id) - run.offers.begin());
    };
    auto request = [&](int id) {
        while (find(id) == 3 && run.canReroll())
            if (!buy(3))
                return false;
        return find(id) != 3 && buy(find(id));
    };
    if (run.floormart()) {
        // Prepay at 3 and collect at 7. A delayed or missing shipment must
        // fail, rather than silently testing the starter riveter again.
        if (run.stage == 3 && (build == Deadeye || build == Flywheel))
            return request(build == Deadeye ? Rail : AirDefence);
        return true;
    }
    const int target = targetRig(build, run.stage);
    if (run.rigShop() && run.rig != target && !request(target))
        return false;
    // Leave the spare burst slot free for the coil. Spend on a different
    // combination of permanent and stackable gear in each path.
    for (int id : {run.hearts < 3 ? Repair : Shield,
                   target == SlipCoil ? Sails : target == Deadeye ? TimeCell : PulseLens,
                   target == SlipCoil ? JumpMemory : target == Deadeye ? Overclock : Capacitor,
                   GuardLining, Insulator, JumpJets, LongReach, Overclock, Repair})
        if (find(id) < 3 && run.canPay(run.cost(id)))
            return buy(find(id));
    return true;
}

bool deliver(Game &g, Leg &leg, bool replay, int build) {
    auto &run = g.run;
    run.deliver(g.elapsed, g.goal(), g.perfects);
    if (run.stage == stages)
        return g.flagship && g.bossDown && run.book.convoys == 1;
    if (run.stage % 2 == 0) {
        const auto offered = run.supplyChoices();
        if (!replay) {
            leg.supplySlot = run.suggestSupply();
            if (build && run.hearts == run.capacity) {
                int trial = run.rig == Flywheel ? Run::BroadPulse :
                            run.rig == Deadeye ? Run::SplitTip : Run::Afterburner;
                for (int i = 0; i < 3; ++i)
                    if (offered[i] == trial)
                        leg.supplySlot = i;
            }
            leg.supply = offered[leg.supplySlot];
        }
        const int slot = leg.supplySlot, id = leg.supply;
        if (slot < 0 || slot >= 3 || offered[slot] != id || !run.takeSupply(slot))
            return false;
        if (replay)
            std::printf("  choose %s (key %d), %d/%d hearts, %d cash\n", Run::kits[id].title, slot+1,
                        run.hearts, run.capacity, run.cash);
    } else if (build) {
        if (!outfit(run, leg, build, replay))
            return false;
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
bool campaign(unsigned seed, int difficulty, const char *prefix, int build = 0,
              FlightRules::Preset preset = FlightRules::Standard) {
    const FlightRules rules = FlightRules::preset(preset);
    Route route;
    Run run;
    run.begin(seed, {});
    run.setRewinds(rules.rewinds);
    for (auto &leg : route) {
        Game g;
        bool found = false;
        for (int wait : {0, 43, 108, 187, 252, 310, 385, 550, 645}) {
            g.rules = rules;
            g.stage(run, difficulty);
            leg.ticksIdle = wait;
            leg.tape.clear();
            if (planStage(g, leg)) {
                found = true;
                break;
            }
        }
        if (!found || !deliver(g, leg, false, build)) {
            std::fprintf(stderr, "Cannot plan %s on stage %d, last deck %d, hearts %d/%d, cash %d, rig %d\n",
                         found ? "purchases" : "flight", run.stage, g.last, g.run.hearts, g.run.capacity,
                         g.run.cash, g.run.rig);
            return false;
        }
        leg.landing = g.p;
        leg.departure = run = g.run;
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
    fresh.setRewinds(rules.rewinds);
    int expectedRig = 0, rigFlights = 0, coilBoosts = 0, chargedShots = 0, restored = 0;
    if (build)
        std::printf("RIG %s preset %s\n", build == rotateRigs ? "rotation" : stock[build].title,
                    FlightRules::names[preset]);
    std::printf("FRESH REPLAY seed %u difficulty %d empty logbook\n", seed, difficulty);
    int totalShots = 0, totalPulses = 0;
    for (auto &leg : route) {
        Game g;
        g.rules = rules;
        g.stage(fresh, difficulty);
        if (build && fresh.stage > interval) {
            if (!expectedRig || !g.rigActive(expectedRig) || g.rules != rules)
                return false;
            if (fresh.stage >= 8 && ((build == Deadeye && g.weapon != RailLance) ||
                                     (build == Flywheel && g.weapon != Flak)))
                return false;
            ++rigFlights;
        }
        int touched = 0, shots = 0, pulses = 0, saved = 0;
        for (auto &f : leg.tape) {
            if (g.dead || g.won || g.time != f.time)
                return false;
            const float charge = g.yb;
            const int coil = g.coilDeck;
            f.play(g);
            if (g.run.rig == SlipCoil && g.coilDeck != coil && (g.flags & Boost))
                ++coilBoosts;
            if (g.run.rig == Deadeye && f.slip && (g.flags & Fire) && g.yb <= charge - .125f)
                ++chargedShots;
            if (g.run.rig == Flywheel && (g.flags & Perfect) && charge < 1.f && g.yb == 1.f && !g.pulseCD)
                ++restored;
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
        if (build && g.run.rigShop())
            expectedRig = targetRig(build, g.run.stage);
        if (!deliver(g, leg, true, build))
            return false;
        const Run &expected = leg.departure;
        if (g.p != leg.landing || g.run.rig != expected.rig || g.run.kit != expected.kit ||
            g.run.upgrades != expected.upgrades || g.run.lives != expected.lives || g.run.scrap != expected.scrap ||
            g.run.cash != expected.cash || g.run.hearts != expected.hearts || g.run.clock != expected.clock ||
            g.run.kills != expected.kills || g.run.gun != expected.gun || g.run.pendingGun != expected.pendingGun) {
            std::fprintf(stderr, "Replay diverged on stage %d\n", fresh.stage);
            return false;
        }
        fresh = g.run;
    }
    if (build) {
        std::printf("Rig flights %d, coil boosts %d, Deadeye shots %d, Flywheel resets %d\n",
                    rigFlights, coilBoosts, chargedShots, restored);
        if (rigFlights != stages - interval ||
            ((build == SlipCoil || build == rotateRigs) && !coilBoosts) ||
            ((build == Deadeye || build == rotateRigs) && !chargedShots) ||
            ((build == Flywheel || build == rotateRigs) && !restored))
            return false;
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
// A custom flight stays unranked, including retries. Replay a fresh
// launch without searches or restoring any of the planning snapshots.
bool marathon(int route, int decks, const EndlessPlan &plan) {
    using P = EndlessPlan;
    const auto profile = FlightRules::preset(FlightRules::Standard);
    const auto rules = plan.rules(profile);
    const int rig = !rules.peaceful && plan[P::Rig] ? FirstRig + plan[P::Rig] - 1 : 0;
    const int gun = rules.peaceful ? 0 : Riveter + plan[P::Weapon];
    const int lives = rules.peaceful ? 0 : plan.lives();
    const int interval = plan.supplyInterval();
    const bool quiet = rules.peaceful || plan[P::Waves] == 3;
    Game g;
    Leg leg;
    g.endless(0, route, profile, &plan);
    if (!planStage(g, leg, decks)) {
        const auto &a = g.fleet[g.last], &b = g.fleet[g.last + 1];
        vec3 gap = b.base - a.base;
        std::fprintf(stderr, "Search stopped after %d decks at %d m, %d HP. Next transfer %d -> %d "
                             "(%+.1f, %+.1f, %+.1f), climb %d\n",
                     g.convoy.passed + g.last, g.convoy.metres, g.run.hearts, a.style, b.style,
                     gap.x, gap.y, gap.z, b.climb);
        return false;
    }
    Game replay;
    replay.endless(0, route, profile, &plan);
    // Retry passes the in-place plan, which stage() would otherwise overwrite.
    replay.endless(0, route, replay.rules, &replay.convoy.plan);
    int touched = 0, shots = 0, shells = 0, shifts = 0, strikes = 0;
    auto &c = replay.convoy;
    if (replay.seed != g.seed || replay.difficulty != route || replay.rules != rules ||
        replay.run.rig != rig || (rig && !replay.rigActive(rig)) || replay.weapon != gun ||
        replay.run.lives != lives || c.infinite() != plan.unlimited() || c.plan != plan)
        return false;
    Rewind tape;
    for (auto &frame : leg.tape) {
        if (replay.time != frame.time || replay.dead || replay.won || replay.shop || c.ranked || !c.custom)
            return false;
        const float before = c.offset;
        const bool shell = replay.shellLeft > 0;
        tape.record(replay);
        frame.play(replay);
        shots += bool(replay.flags & Fire);
        shells += !shell && replay.shellLeft > 0;
        shifts += c.offset != before;
        strikes += bool(replay.flags & Contact);
        if (quiet && (replay.wave || replay.shellLeft || std::any_of(replay.foes.begin(), replay.foes.end(),
                                                [](const Enemy &e) { return e.hp; })))
            return false;
        if (rules.peaceful && (replay.weapon || replay.run.second || c.gift || replay.shellLeft))
            return false;
        int station = c.passed + replay.last;
        if (station != touched) {
            ++touched;
            if (station != touched || replay.floor != replay.last || !(replay.flags & Touch) ||
                c.pickups != (interval ? touched / interval : 0) || replay.weather != c.skyAt(touched) ||
                c.tier != plan.waveLevel(touched / 7))
                return false;
        }
    }
    if (replay.dead || touched != decks || !shifts || replay.fleet.front().orbit <= 0 ||
        replay.p != g.p || replay.velocity != g.velocity || replay.run.hearts != g.run.hearts ||
        replay.run.kills != g.run.kills || replay.run.scrap != g.run.scrap || c.metres != g.convoy.metres ||
        replay.run.rig != rig || (!quiet && !replay.wave))
        return false;
    const int metres = c.metres, gifts = c.pickups, waves = replay.wave;
    if (lives || rules.peaceful || c.infinite()) {
        if (!tape.count)
            return false;
        tape.start(replay);
        tape.advance(replay, 2.f);
        if (tape.active || c.plan != plan || !c.custom || c.ranked || replay.run.rig != rig ||
            replay.run.lives != max(0, lives - 1) || replay.echo.active || replay.weatherClock() >= g.weatherClock())
            return false;
    } else if (tape.count)
        return false;
    std::printf("PASS custom seed %04d route %d shape %d gun %d rig %d, %d decks %d m %d shifts "
                "%d supplies %d waves %d shells %d shots %d contacts %zu inputs replayed\n",
                plan[P::Seed], route, plan[P::Turns], gun, rig, decks, metres, shifts, gifts, waves,
                shells, shots, strikes, leg.tape.size());
    return true;
}
} // namespace

// campaign [seed] [difficulty] [optional tape prefix, e.g. work/stage]
int main(int argc, char **argv) {
    if (argc > 1 && std::string(argv[1]) == "--custom") {
        if (argc == 2) {
            // Levers follow the two setup tabs in order. Include all six
            // starting guns, a clean camera flight, and a warzone without waves.
            struct Trial {
                int route;
                EndlessPlan plan;
            };
            constexpr Trial flights[] = {
                {0, {{1,    0, 0, 0, 0, 0, 2, 0, 0, 0, 1, 0}}}, // Classic
                {1, {{147,  1, 1, 1, 1, 1, 1, 1, 1, 1, 4, 0}}}, // Gentle, shotgun + coil
                {0, {{53,   7, 2, 0, 0, 1, 2, 2, 2, 0, 2, 0}}}, // Sunrise slalom, rail + Deadeye
                {0, {{93,   4, 3, 0, 1, 1, 1, 5, 3, 0, 3, 0}}}, // Sweeping, flak + Flywheel
                {1, {{9008, 1, 1, 0, 0, 0, 0, 3, 3, 1, 1, 0}}}, // Profile, arc caster
                {0, {{888,  6, 1, 1, 1, 0, 2, 4, 2, 3, 2, 1}}}, // No waves or AA
                {2, {{9999, 5, 2, 2, 2, 3, 4, 3, 1, 2, 4, 2}}}, // Filming, long and rough
            };
            for (const auto &flight : flights)
                if (!marathon(flight.route, 180, flight.plan))
                    return 1;
            return 0;
        }
        if (argc != EndlessPlan::Count + 4) {
            std::fprintf(stderr, "--custom route decks seed sky turns gaps motion supplies "
                                 "difficulty weapon rig waves rewinds view\n");
            return 2;
        }
        EndlessPlan plan;
        auto number = [&](int index, int &value, int limit) {
            const std::string arg(argv[index]);
            auto parsed = std::from_chars(arg.data(), arg.data() + arg.size(), value);
            return parsed.ec == std::errc{} && parsed.ptr == arg.data() + arg.size() && value >= 0 && value < limit;
        };
        int route, decks;
        if (!number(2, route, 3) || !number(3, decks, 1001) || decks < 80)
            return 2;
        for (int i = 0; i < EndlessPlan::Count; ++i)
            if (!number(i + 4, plan.values[i], EndlessPlan::choices[i]))
                return 2;
        return marathon(route, decks, plan) ? 0 : 1;
    }
    if (argc > 1 && std::string(argv[1]) == "--rig") {
        if (argc != 6) {
            std::fprintf(stderr, "--rig coil|deadeye|flywheel|rotate seed route standard|assist|expert\n");
            return 2;
        }
        const std::string name = argv[2], preset = argv[5];
        int build = name == "coil" ? SlipCoil : name == "deadeye" ? Deadeye :
                    name == "flywheel" ? Flywheel : name == "rotate" ? rotateRigs : 0;
        auto rules = preset == "standard" ? FlightRules::Standard : preset == "assist" ? FlightRules::Assist :
                     preset == "expert" ? FlightRules::Expert : FlightRules::Custom;
        unsigned seed = 0;
        const std::string number(argv[3]), route(argv[4]);
        auto read = std::from_chars(number.data(), number.data() + number.size(), seed);
        if (!build || rules == FlightRules::Custom || read.ec != std::errc{} ||
            read.ptr != number.data() + number.size() || route.size() != 1 || route[0] < '0' || route[0] > '2')
            return 2;
        return campaign(seed, route[0] - '0', nullptr, build, rules) ? 0 : 1;
    }
    if (argc == 4 && (std::string(argv[1]) == "--endless" || std::string(argv[1]) == "--peaceful"))
        return endurance(std::atoi(argv[2]), std::atoi(argv[3]), std::string(argv[1]) == "--peaceful") ? 0 : 1;
    unsigned seed = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 1;
    int difficulty = argc > 2 ? std::atoi(argv[2]) : 0;
    upper = std::getenv("SLIP_UPPER") != nullptr;
    return campaign(seed, difficulty, argc > 3 ? argv[3] : nullptr) ? 0 : 1;
}
