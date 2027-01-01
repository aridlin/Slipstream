#pragma once
#include "dialogue.hpp"
#include "flight.hpp"
#include <string_view>

// The receiver belongs to the HUD, outside the rewind tape and score.
// Sample events at 144 Hz, but speak at the same speed during Time Slip.
struct FlightRadio {
    enum Speaker { Aurelia, Sova, Double };
    enum Cue { None, Chain, Graze, Crossing, Broken, Storm, Light, Lift, Hose, Ride, Crew, Assist, Return, Count };
    struct Line {
        Speaker who;
        std::string_view text;
        float duration() const { return max(1.62f, .65f + text.size() * .065f); }
    };
    struct Pair { Line ask, answer; };
    static constexpr Pair calls[Count][2] = {
        {},
        {{{Aurelia,"Did you even touch down?"}, {Sova,"Left boot. Twice."}},
         {{Sova,"Lost count."}, {Aurelia,"Your boots haven't."}}},
        {{{Aurelia,"Was that your helmet?"}, {Sova,"Just took the paint off."}},
         {{Sova,"That went through my strap."}, {Aurelia,"Breathe in, then."}}},
        {{{Sova,"Nearly missed my ride."}, {Aurelia,"There were three."}},
         {{Aurelia,"Those pilots saw you."}, {Sova,"I waved."}}},
        {{{Sova,"The cargo broke loose."}, {Aurelia,"Lev's going to kill me."}},
         {{Aurelia,"Anything left of it?"}, {Sova,"Enough to jump off."}}},
        {{{Aurelia,"I lost your signal."}, {Sova,"I heard you breathe."}},
         {{Sova,"Is that your breathing?"}, {Aurelia,"I was about to ask."}}},
        {{{Sova,"Aurelia, look east."}, {Aurelia,"I forgot that colour."}},
         {{Aurelia,"It's morning here."}, {Sova,"Here too. Finally."}}},
        {{{Aurelia,"You fired at your feet!"}, {Sova,"It worked, didn't it?"}},
         {{Sova,"Got some lift."}, {Aurelia,"You rattled my windows."}}},
        {{{Aurelia,"You owe a tanker some fuel."}, {Sova,"Put it on Lev's tab."}},
         {{Sova,"How do I smell?"}, {Aurelia,"Like a runway."}}},
        {{{Sova,"Found a ride."}, {Aurelia,"Sova. That's a missile."}},
         {{Aurelia,"Who taught you that?"}, {Sova,"The last missile."}}},
        {{{Aurelia,"Two of you on one ship?"}, {Sova,"One of us can fly."}},
         {{Sova,"Both aboard."}, {Aurelia,"Who's watching the fuel?"}}},
        {{{Aurelia,"Still with me?"}, {Sova,"My arm's a little longer."}},
         {{Sova,"That was my good arm."}, {Aurelia,"Thank your wingman."}}},
        {{{Double,"Can you feel this?"}, {Sova,"My teeth are buzzing."}},
         {{Double,"Are we still connected?"}, {Sova,"I hear my heart twice."}}}
    };

    // Don't resume a half-heard conversation at the shop, after a death,
    // or when the player opens a replay. Retain the recent call history.
    void silence() {
        pending = playing = None;
        age = 0;
    }
    void clearFlight() {
        silence();
        last = -1;
        hold = 0;
        branch = paired = pulled = false;
        used = 0;
    }
    void advance(float delta) {
        const float dt = max(0.f, delta);
        cooldown = max(0.f, cooldown - dt);
        priorityWait = max(0.f, priorityWait - dt);
        hold = max(0.f, hold - dt);
        for (auto &timer : recent) timer = max(0.f, timer - dt);
        if (pending != None && (wait += dt) > 2.2f) pending = None;
        if (playing == None) return;
        age += dt;
        // Allow a short gap between speakers while a warning is playing.
        // On sustained locks keep readable text, with the audio channel clear.
        if (hold > 0 && age >= responseAt() && !reply && pause < 1.f && dt < .2f) {
            age = responseAt();
            pause += dt;
            return;
        }
        if (age >= responseAt() && !reply) {
            reply = true;
            cut = hold > 0;
        }
        if (age >= responseAt() + call.answer.duration()) silence();
    }
    void observe(const Game &g) {
        if (g.dead || g.won || g.rules.peaceful || g.run.peaceful || g.racing || g.convoy.active ||
            g.team.drill || (!g.started && !g.echo.active) || (!g.linked && (g.run.stage == 1 || g.run.stage >= stages))) {
            if (last >= 0) clearFlight();
            return;
        }
        if (g.seed != seed || g.run.stage != stage || g.time < last) clearFlight();
        seed = g.seed;
        stage = g.run.stage;
        last = g.time;
        const bool pair = g.aboard() && g.peerLive && (g.flyingLift() ? g.team.other.role == Game::Team::Gunner :
                                                  g.onRail() && g.team.other.role == Game::Team::Pilot);
        const bool pull = g.team.pull > 0;
        const bool live = g.echo.active && g.echo.age > .12f;
        const bool joined = pair && !paired;
        const bool caught = pull && !pulled;
        const bool returned = live && !branch;
        paired = pair;
        pulled = pull;
        branch = live;

        // A lock or imminent impact always owns the channel. The next
        // draw sends an empty caption to release any active vocal tail.
        if (warning(g)) {
            hold = .42f;
            cut = true;
        }
        // The reply follows what happened after the call, never a guess
        // about what the player will do with the discarded flight.
        if (playing == Return && !reply) {
            if (g.echo.stepped) call.answer = {Sova,"Your shoulder. Sorry."};
            if (g.echo.pulsed && afterPulse == 0) {
                call.answer = {Sova,"I felt the whole pulse."};
                // Leave the EMP attack and its rising tail audible on their own.
                afterPulse = age + .56f;
            }
        }
        if (playing != None || priorityWait > 0) return;
        if (returned) offer(Return);
        if (caught) offer(Assist);
        if (joined) offer(Crew);
        if (cooldown > 0 && pending == None) return;
        if ((g.flags & Board) && g.onMissile()) offer(Ride);
        if ((g.flags & (Boost | Uncouple)) == (Boost | Uncouple) && g.hasTanker()) offer(Hose);
        if ((g.flags & (Boost | Detonation)) == (Boost | Detonation) && g.recoveryFX > 0) offer(Lift);
        if (g.flags & Touch) {
            if (stage == 5 && g.crossingStarted && g.last >= 4) offer(Crossing);
            if (stage == 10 && g.fleet.size() > 5 && g.fleet[5].wreck >= 0 && g.last >= 6) offer(Broken);
            if (g.weather == Weather::Sunrise && g.last >= 2) offer(Light);
            if (g.weather == Weather::Blackout && g.last >= 3) offer(Storm);
        }
        // Keep ordinary streaks from occupying the radio on the approaches
        // to the beacons. A new stage alone doesn't earn another exchange.
        if (stage % 5 != 0 && g.weather != Weather::Sunrise && !g.linked) {
            if (g.flags & NearMiss) offer(Graze);
            if ((g.flags & Perfect) && g.perfects >= 3) offer(Chain);
        }
        if (pending == None || hold > 0 || wait < .28f) return;
        if (pending == Crew && !pair) { pending = None; return; }
        playing = pending;
        pending = None;
        age = pause = 0;
        afterPulse = 0;
        cut = reply = false;
        used |= 1u << playing;
        call = calls[playing][visits[playing]++ & 1];
        recent[playing] = playing == Graze || playing == Chain ? 195.f : 48.f;
        priorityWait = 8.f;
        cooldown = playing == Graze || playing == Chain ? 31.f : 24.f;
    }

    Line line() const {
        if (playing == None) return {};
        if (age < call.ask.duration()) return call.ask;
        if (!reply) return {};
        return call.answer;
    }
    dialogue::Caption speech() const {
        const auto l = line();
        if (l.text.empty() || cut) return {};
        const float t = age >= responseAt() ? age - responseAt() : age;
        const auto count = min(l.text.size(), size_t(t * 19) + 1);
        return {l.text.data(), count, t, l.who != Aurelia, l.who == Double, true};
    }

  private:
    Pair call{};
    Cue pending = None, playing = None;
    uint32_t seed = 0;
    int stage = 0;
    unsigned used = 0;
    unsigned visits[Count]{};
    float recent[Count]{};
    bool branch = false, paired = false, pulled = false, cut = false, reply = false;
    float pause = 0, priorityWait = 0;
    float last = -1, age = 0, cooldown = 0, hold = 0, wait = 0;
    float afterPulse = 0;
    float responseAt() const { return max(afterPulse, call.ask.duration() + .12f); }
    void offer(Cue cue) {
        if (cue > pending && !recent[cue] && !(used & (1u << cue))) {
            pending = cue;
            wait = 0;
        }
    }
    static bool warning(const Game &g) {
        if ((g.flags & (Impact | Saved | NearMiss)) || g.hitCue.remaining > 0 ||
            (g.shellLeft > 0 && g.shellLeft <= 1.15f) || g.team.struck > 0 ||
            g.inCabin() || g.onCore() || g.clinging || g.fallGrace > 0 || g.pulling) return true;
        for (const auto &e : g.foes)
            if (e.hp > 0 && !e.stagger && !e.stolen && !e.boarded &&
                (e.locked || e.pattern == Enemy::Pressure || e.muzzle > 0)) return true;
        return false;
    }
};
