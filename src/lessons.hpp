#pragma once
#include "stunt.inc"

// Solo exercises. begin() stages the aircraft once, then observe() reads the
// same Game step as a normal run. No steering, extra impulses or forced grabs.
struct Lesson {
    enum Id { Jump, Glide, Recover, Lift, Reel, Winch, Ride, Count };
    enum Result { Flying, Failed, Passed, Silver, Gold };
    int id = Jump, ticks = 0;
    float measure=0; // Deck error or cable length in metres, otherwise seconds.
    Result result = Flying;

    static const char *title(int n) { return info(n).title; }
    static const char *brief(int n) { return info(n).brief; }
    static const char *silver(int n) { return info(n).silver; }
    static const char *medal(int n) { return info(n).gold; }
    const char *hint() const { return cue ? cue : brief(id); }

    void begin(Game &g, int index) {
        *this = Lesson{};
        id = clamp(index, 0, int(Count) - 1);
        // Use the prologue's clear lane and intact transport. Practice has
        // its own run and standard physics, independent of campaign perks.
        Stunt{}.reset(g);
        g.rules.rewinds = 0;
        if (id == Ride) {
            // Stage the actual approach just outside boarding range. The
            // missile waits for takeoff, then flies at normal game speed.
            for (int n = 0; n < 206; ++n) g.step({});
            g.flags = 0;
            return;
        }

        g.foes = {};
        g.run.handsOut = 0;
        float start = -7;
        vec3 goal(0, -1, -25);
        if (id == Glide) {
            start = -5;
            goal = {0, -2, -35};
        } else if (id == Recover) {
            // Offset the fuselage. The left wing hangs over the jump lane.
            goal = {6.8f, 5, -28};
            g.pitch = .1f;
        } else if (id == Lift) {
            start = -2;
            goal = {0, 2, -32};
            g.pitch = -1.32f;
        } else if (id == Reel || id == Winch)
            start = 3;
        g.fleet[1].base = goal;
        g.fleet[1].pose = g.fleet[1].old = g.fleet[1].at(0);
        g.p = g.fleet[0].pose.world({0, 0, start});
        if (id == Reel) {
            g.run.gun = Harpoon;
            g.run.handsOut = 1;
            auto &target = *g.spawn(Kite, 1, 3);
            lastDrone = target.pos = target.start = g.p + vec3(0, 3, -26);
            g.pitch = .054f;
        } else if (id == Winch) {
            g.spawn(::Winch, 1, 3);
        }
        g.syncHands();
    }

    // Reading the prompt, looking around or holding use before takeoff
    // should never spend a timed attack window.
    bool ready(const Input &i) const {
        return result == Flying && (ticks || i.jump || (id != Ride &&
            (abs(i.x) + abs(i.f) > .05f || i.dash || i.rocket || (id == Reel && i.fire))));
    }

    void observe(const Game &g, const Input &i) {
        if (!ready(i)) return;
        ++ticks;
        if (g.dead || (g.flags & Saved))
            return fail("Lost altitude. Start the move earlier.");
        if (g.won || g.floor > 1)
            return fail("You passed the marked aircraft.");
        if (ticks * timestep > 12.f)
            return fail("Out of time. Start with the first move.");

        if (id == Reel) return harpoon(g, i);
        if (id == Winch) return cable(g);

        const bool touch = g.flags & Touch;
        if ((g.flags & Leap) && i.jump) jumped = true;
        if (id == Ride) {
            if ((g.flags & Board) && g.onMissile()) mounted = true;
            if (g.onMissile()) {
                cue = g.rideTime < .31f * g.rideLength ? "Stay on through the first bank."
                                                       : "Jump off now. Let the arc carry you.";
                return;
            }
            if (!mounted) {
                if (!g.foes[0].hp || touch)
                    return fail("Missed the missile. Hold use as you jump.");
                cue = "Hold use to board the incoming missile.";
                return;
            }
            if ((g.flags & Leap) && i.jump) launched = true;
            if (!launched) return fail("Ride expired. Jump at the top of the arc.");
            cue = "Face the deck and coast to a landing.";
        } else if (id == Lift) {
            if ((g.flags & Detonation) && (g.flags & Boost) && (g.flags & Leap))
                launched = true;
            if (!launched && ((g.flags & Detonation) || g.rocket.age > .10f))
                return fail("Shot too far away. Aim at your boots.");
            cue = launched ? "Look up and steer onto the high deck."
                : g.summon > 0 ? "Keep aiming down. Run forward." : brief(id);
        } else {
            if (g.flags & Burst) return fail("Save the dash. Use a normal jump.");
            if (g.flags & Detonation) return fail("Save the rocket. Use a normal jump.");
            if (id == Recover) {
                if ((g.flags & Catch) && g.mantle == 1) caught = ticks;
                if (caught && !vault && g.pulling) vault = ticks - caught;
                if (caught && g.mantle < 0 && !touch)
                    return fail("Lost your grip. Hold until the vault.");
                cue = !jumped ? brief(id) : !caught ? "Hold grip under the left wing."
                    : !vault ? "Keep your grip and jump to climb."
                             : "Climbing onto the wing.";
            } else {
                if (g.flags & Catch) return fail("Caught the edge. Jump a little later.");
                if (id == Glide && g.gliding) ++glideTicks;
                cue = !jumped ? brief(id) : id == Jump ? "Keep moving toward the middle."
                    : !g.gliding ? "Keep jump held to open your wings."
                                 : "Stay level. Glide to the centre.";
            }
        }

        if (touch) {
            if (g.floor != 1) return fail("Same deck. Get a running start.");
            if (id == Lift && !launched) return fail("Use the blast to reach the deck.");
            if (id != Lift && !jumped) return fail("Jump before leaving the deck.");
            if (id == Glide && glideTicks * timestep < .25f)
                return fail("Wings closed early. Keep jump held.");
            if (id == Recover) {
                if (!caught || !vault) return fail("Get a grip before climbing the wing.");
                measure=vault*timestep;
                return award(vault * timestep <= .55f, vault * timestep <= 1.4f);
            }
            auto at = g.fleet[1].pose.local(g.p);
            float error = glm::length(vec2(at.x, at.z));
            measure=error;
            return award(error <= 3.f, error <= 7.f);
        }
        if (g.mantle >= 0) return;
        auto at = g.fleet[1].pose.local(g.p);
        if (at.z < -15.f) return fail("Over the nose. Ease off forward sooner.");
        if (at.y < -6.f && g.velocity.y < 0) {
            if (id == Recover) return fail("Too low. Hold grip before the wing.");
            if (id == Ride) return fail("Fell short. Ride farther before jumping.");
            if (id == Glide) return fail("Fell short. Hold jump and move forward.");
            if (id == Lift) return fail("Start running as you fire at your boots.");
            if (!jumped) return fail("Ran off. Jump before the nose.");
            return fail("Fell short. Run forward before jumping.");
        }
    }

  private:
    struct Card { const char *title, *brief, *silver, *gold; };
    static const Card &info(int n) {
        static constexpr Card cards[Count]{
            {"DECK JUMP", "Run forward and jump to the next deck.", "Within 7 m of centre", "Within 3 m of centre"},
            {"WINGS OUT", "Run, jump and keep holding to glide.", "Within 7 m of centre", "Within 3 m of centre"},
            {"WING RECOVERY", "Jump forward. Grab the high left wing.", "Vault within 1.4 s", "Vault within 0.55 s"},
            {"ROCKET LIFT", "Aim at your boots. Fire as you run.", "Within 7 m of centre", "Within 3 m of centre"},
            {"REEL IN", "Hold fire to reel the drone in 6 m.", "Pull 12 m", "Pull 20 m"},
            {"CUT THE WINCH", "Jump in place. Dash when the cable pulls.", "Break within 1 s", "Break within 0.45 s"},
            {"MISSILE RIDE", "Jump straight up. Hold use to board.", "Within 7 m of centre", "Within 3 m of centre"}
        };
        return cards[clamp(n, 0, int(Count) - 1)];
    }
    const char *cue = nullptr;
    bool jumped = false, mounted = false, launched = false;
    int caught = 0, vault = 0, glideTicks = 0, hooked = 0;
    vec3 lastDrone{};
    float pulled = 0;

    void fail(const char *why) { result = Failed; cue = why; }
    void award(bool gold, bool silver) {
        result = gold ? Gold : silver ? Silver : Passed;
        cue = gold ? "Gold earned." : silver ? "Silver earned." : "Bronze earned.";
    }
    void harpoon(const Game &g, const Input &i) {
        const auto &drone = g.foes[0];
        if (g.floor != 0) return fail("Stay on deck to reel the drone in.");
        if (!drone.hp) return fail("Use one shot. Keep the line taut.");
        if (!hooked && (g.flags & Fire) && g.harpoonTarget != 0)
            return fail("Missed. Aim at the centre of the drone.");
        if (g.harpoonTarget == 0) {
            // Count displacement due to the cable in convoy space. Walking
            // towards a drone or simply waiting cannot count as pulling it.
            pulled += glm::distance(lastDrone + wind * timestep, drone.pos);
            if (!hooked) hooked = ticks;
            cue = pulled < 6.f ? "Hold fire. Pull at least 6 m."
                : pulled < 12.f ? "Release to finish or pull 12 m for silver."
                : pulled < 20.f ? "Release to finish or pull 20 m for gold."
                                 : "Release fire to cut the line.";
        } else if (hooked) {
            if (pulled < 6.f) return fail("Line cut early. Hold fire longer.");
            measure=pulled;
            return award(pulled >= 20.f, pulled >= 12.f);
        } else if (i.fire && g.weapon != Harpoon) {
            return fail("Keep the harpoon drawn.");
        }
        lastDrone = drone.pos;
    }
    void cable(const Game &g) {
        const auto &e = g.foes[0];
        if (g.fleet[0].pose.local(g.p).y < -2.f)
            return fail("Jump in place. Stay over the deck.");
        if (!e.hp) return fail("Let the winch attach before dashing.");
        if (!hooked && e.volley > 0) hooked = ticks;
        if (!hooked) {
            if (g.flags & Burst) return fail("Too early. Wait for the sideways pull.");
            cue = "Wait for the cable to pull you sideways.";
        } else {
            cue = "Cable attached. Dash to break free.";
        }
        if ((g.flags & Snap) && e.pistol > 0) {
            if (!hooked || !(g.flags & Burst))
                return fail("Cable expired. Dash while it pulls.");
            const float delay = (ticks - hooked) * timestep;
            measure=delay;
            return award(delay <= .45f, delay <= 1.f);
        }
    }
};
