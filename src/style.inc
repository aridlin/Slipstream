// An optional scorecard for one flight. All state lives in Game so a
// rewind removes the discarded tricks and restores exactly the old chain.
struct Style {
    static constexpr float window = 3.8f;
    int points = 0, chain = 0, previous = -1;
    unsigned tricks = 0;
    float remaining = 0, pulse = 0;
    const char *label = "";
    int rank() const {
        return points >= 2900 ? 5 : points >= 1550 ? 4 : points >= 790 ? 3 :
               points >= 390 ? 2 : points >= 165 ? 1 : 0;
    }
    void tick(const Game &g, int oldLast, int oldKills) {
        remaining = max(0.f, remaining - timestep);
        pulse = max(0.f, pulse - timestep);
        if (!remaining || g.dead || (g.flags & (Impact | Saved))) {
            points = chain = 0;
            previous = -1;
            if (g.dead || (g.flags & (Impact | Saved))) {
                remaining = pulse = 0;
                return;
            }
        }
        // Movement tricks count once between new aircraft. A slide loop
        // or repeated grabs on the same edge cannot maintain the chain.
        if (g.last > oldLast)
            tricks = 0;
        enum { SlideOut, Pounce, Dash, Clutch, Touchdown, AirShot, Recovery, Buck, Ride, Rip, KillShot };
        auto award = [&](int type, int base, const char *title) {
            if (type < Ride) {
                unsigned bit = 1u << type;
                if (tricks & bit)
                    return;
                tricks |= bit;
            }
            // Alternating techniques builds much faster than repeating one.
            int bonus = type == previous ? 0 : min(chain, 10);
            points += base + base * bonus / 5;
            ++chain;
            previous = type;
            remaining = window;
            pulse = .29f;
            label = title;
        };
        if (g.flags & Slide)
            award(SlideOut, 40, "POWER SLIDE");
        if (g.flags & Spring)
            award(Pounce, 55, "SPRINGBOARD");
        if ((g.flags & Burst) && !(g.flags & Fire) && g.floor < 0)
            award(Dash, 45, g.slowed ? "TIME SLIP" : "AIR DASH");
        if ((g.flags & Catch) && g.mantle >= 0)
            award(Clutch, 85, "FINGERTIPS");
        if (g.flags & Perfect)
            award(Touchdown, 100, "PERFECT LANDING");
        if ((g.flags & Leap) && (g.flags & Fire) && g.shotgunFX >= .32f)
            award(Buck, 90, "BUCKSHOT JUMP");
        if ((g.flags & Boost) && (g.flags & Detonation))
            award(Recovery, 140, g.recoveryFX ? "PULL UP" : "ROCKET JUMP");
        if (g.flags & Board) {
            if (g.moduleFX >= 1.79f)
                award(Rip, 215, "HOT SWAP");
            else if (g.ride >= 0)
                award(Ride, 125, g.onMissile() ? "MISSILE SURF" : "HIJACK");
            else if (g.lootFX > 0 && g.floor < 0)
                award(AirShot, 85, "MID-AIR SALVAGE");
        }
        const int down = g.run.kills - oldKills;
        if (down > 1)
            award(KillShot, 125 * down, "MULTIKILL");
        else if (down == 1) {
            const bool midair = g.floor < 0 && g.mantle < 0 && g.ride < 0;
            award(KillShot, midair ? 130 : 70, midair ? "AIRBORNE KILL" : "TAKEDOWN");
        }
    }
} style;
