// Everything the optional meter needs belongs to the flight snapshot.
// Rewinding restores the chain, outstanding trick notices and rank flashes.
struct Style {
    static constexpr float window = 3.8f, decay = 2.45f, notice = 2.6f;
    static constexpr float kickTime = .24f, flashTime = .47f;
    static constexpr std::array<int, 8> thresholds{0, 130, 320, 580, 930, 1450, 2180, 3100};
    struct Award {
        const char *name = "";
        int points = 0, type = -1;
        float life = 0;
    };
    std::array<Award, 4> feed{};
    int points = 0, chain = 0, tenths = 10;
    unsigned tricks = 0;
    float remaining = 0, pulse = 0, flash = 0;

    // Keep an exact integer at each award. Age the score from that value
    // instead of losing a rounded fraction on each simulation tick.
    int score() const { return int(points * sat(remaining / decay) + .5f); }
    int rank() const {
        int i = 0;
        while (i + 1 < int(thresholds.size()) && score() >= thresholds[i + 1])
            ++i;
        return i;
    }
    float progress() const {
        const int i = rank();
        if (i == int(thresholds.size()) - 1)
            return 1;
        return float(score() - thresholds[i]) / (thresholds[i + 1] - thresholds[i]);
    }
    void tick(const Game &g, int oldLast, int oldKills) {
        const bool broken = g.dead || (g.flags & (Impact | Saved));
        if (g.last > oldLast)
            tricks = 0;
        if (chain) {
            remaining = max(0.f, remaining - timestep);
            pulse = max(0.f, pulse - timestep);
            flash = max(0.f, flash - timestep);
            for (auto &entry : feed)
                entry.life = max(0.f, entry.life - timestep);
            if (!remaining || broken) {
                // A timeout does not make the same edge farmable again.
                const unsigned used = tricks;
                *this = {};
                tricks = used;
            }
        }
        if (broken)
            return;
        const bool airborne = g.floor < 0 && g.mantle < 0 && g.ride < 0;
        enum { SlideOut, Pounce, Dash, Clutch, Touchdown, AirShot, Recovery, Buck, BoardingParty, Ride, Rip, KillShot, DrawCut };
        auto award = [&](int type, int base, const char *title) {
            // Each movement trick scores once per transfer. Kills and
            // boarding actions still count when performed in succession.
            if (type < Ride) {
                unsigned bit = 1u << type;
                if (tricks & bit)
                    return;
                tricks |= bit;
            }
            // Count distinct techniques among the last three. A repeated
            // takedown gets the movement bonus but no variety bonus.
            int variety = 0;
            unsigned seen = 1u << type;
            for (int i = 0; i < 3 && feed[i].type >= 0; ++i) {
                unsigned bit = 1u << feed[i].type;
                if (!(seen & bit))
                    ++variety;
                seen |= bit;
            }
            if (feed[0].type == type)
                variety = 0;
            int speed = int(7 * sat((g.speed - 7) / 15.f) + .5f);
            tenths = min(30, 10 + speed + (airborne ? 5 : 0) + 3 * variety);
            const int before = rank();
            const int gain = (base * tenths + 5) / 10;
            points = score() + gain;
            ++chain;
            remaining = window;
            pulse = kickTime;
            if (rank() > before)
                flash = flashTime;
            for (int i = int(feed.size()) - 1; i > 0; --i)
                feed[i] = feed[i - 1];
            feed[0] = {title, gain, type, notice};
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
        if ((g.flags & Couple) && g.aboard())
            award(BoardingParty, 175, g.flyingLift() ? "TAKE THE STICK" : "DOOR GUNNER");
        if ((g.flags & Couple) && g.reel.latched)
            award(Ride, 125, "FUEL LINE");
        if ((g.flags & Board) && !(g.flags & Katana)) {
            if (g.moduleFX >= 1.79f)
                award(Rip, 215, "HOT SWAP");
            else if (g.ride >= 0)
                award(Ride, 125, g.onMissile() ? "MISSILE SURF" : g.onCore() ? "BREACH" : "HIJACK");
            else if (g.lootFX > 0 && g.floor < 0)
                award(AirShot, 85, "MID-AIR SALVAGE");
        }
        // A draw cut is one trick even though it also collects the chassis.
        const int down = g.run.kills - oldKills - int((g.flags & Katana) != 0);
        if (down && g.onRail())
            award(KillShot, 175 * down, "COVERING FIRE");
        else if (down > 1)
            award(KillShot, 125 * down, "MULTIKILL");
        else if (down == 1)
            award(KillShot, airborne ? 130 : 70, airborne ? "AIRBORNE KILL" : "TAKEDOWN");
        if (g.flags & Katana)
            award(DrawCut, 215, "DRAW CUT");
    }
} style;
