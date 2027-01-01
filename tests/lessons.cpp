#include "lessons.hpp"

// Deterministic reference path, expressed only in normal playable inputs.
// The same helper drives the App test with LESSONS_INPUT_ONLY defined.
inline Input lessonInput(const Lesson &lesson, const Game &g) {
    Input i;
    const int t = lesson.ticks;
    switch (lesson.id) {
    case Lesson::Jump:
        i.f = 1;
        i.jump = t == 32;
        break;
    case Lesson::Glide:
        i.f = 1;
        i.jump = t == 59;
        i.hold = t >= 59;
        break;
    case Lesson::Recover:
        i.f = 1;
        i.jump = t == 28 || (g.mantle == 1 && g.gripAge > .32f && !g.pulling);
        g.handInput(i, false, t >= 28);
        break;
    case Lesson::Lift:
        i.rocket = t == 0;
        i.f = t >= 15;
        break;
    case Lesson::Reel:
        g.handInput(i, t < 66, false);
        break;
    case Lesson::Winch:
        i.jump = t == 0;
        i.dash = t == 240;
        break;
    case Lesson::Ride:
        i.jump = t == 0 || (g.onMissile() && g.rideTime >= .5f * g.rideLength);
        i.board = t >= 27 && t < 65;
        break;
    }
    return i;
}

#ifndef LESSONS_INPUT_ONLY
#include <cassert>
#include <cstdio>
#include <string_view>

namespace {
// Deliberately less precise, but still successful inputs. These use normal
// triggers and movement, never animation state or forged flags.
Input gradedInput(const Lesson &l, const Game &g, Lesson::Result target) {
    Input i = lessonInput(l, g);
    if (target == Lesson::Gold) return i;
    const bool bronze = target == Lesson::Passed;
    const int t = l.ticks;
    switch (l.id) {
    case Lesson::Jump:
        i.jump = t == (bronze ? 54 : 0);
        i.hold = bronze && t >= 54;
        break;
    case Lesson::Glide:
        i.jump = t == (bronze ? 0 : 19);
        i.hold = t >= (bronze ? 0 : 19);
        break;
    case Lesson::Recover:
        i.jump = t == 28 || (g.mantle == 1 && g.gripAge > (bronze ? 1.8f : .91f) && !g.pulling);
        break;
    case Lesson::Lift:
        i.f = t >= (bronze ? 44 : 0);
        break;
    case Lesson::Reel:
        i.fire = t < (bronze ? 28 : 47);
        break;
    case Lesson::Winch:
        i.dash = t == (bronze ? 379 : 305);
        break;
    case Lesson::Ride:
        i.jump = t == 0 || (g.onMissile() && g.rideTime >= (bronze ? .28f : .38f) * g.rideLength);
        break;
    }
    return i;
}

template <class Controls>
int exercise(int id, Lesson::Result expected, Controls controls, std::string_view reason = {}) {
    Game g;
    Lesson l;
    // Dirty campaign state must not change the formation or difficulty.
    g.rules = FlightRules::preset(FlightRules::Peaceful);
    g.dead = g.won = g.linked = true;
    g.run.gun = Shotgun;
    g.run.scrap = 42;
    l.begin(g,id);
    assert(!g.dead && !g.won && !g.linked && !g.rules.peaceful && g.rules.rewinds == 0);
    assert(!l.ticks && l.result == Lesson::Flying && l.id == id);
    assert(*l.hint() && *Lesson::brief(id) && *Lesson::medal(id) && *Lesson::silver(id));
    // Reading the prompt for a minute must leave the approach at rest.
    float now = g.time;
    for (int n = 0; n < 60 * 144; ++n) {
        Input idle;
        idle.board = true;
        idle.grab = true;
        if (l.ready(idle)) g.step(idle);
        l.observe(g, idle);
    }
    assert(g.time == now && !l.ticks && l.result == Lesson::Flying);
    int flags = 0, climbing = 0, gliding = 0, attachment = 0;
    for (int n = 0; n < 13 * 144 && l.result == Lesson::Flying; ++n) {
        Input i = controls(l,g);
        assert(l.ready(i));
        g.step(i);
        flags |= g.flags;
        climbing += g.mantle == 1;
        gliding += g.gliding;
        attachment += g.harpoonTarget == 0 || g.foes[0].volley > 0;
        l.observe(g,i);
        assert(l.ticks == n + 1);
    }
    if (l.result != expected || std::string_view(l.hint()).find(reason) == std::string_view::npos) {
        std::fprintf(stderr, "%s got %d expected %d after %d ticks, %s\n",
                     l.title(id),int(l.result),int(expected),l.ticks,l.hint());
        assert(false);
    }
    if (expected >= Lesson::Passed) {
        assert(!g.dead);
        if (id == Lesson::Winch) {
            assert(attachment && (flags & Burst) && (g.flags & Snap) && !g.foes[0].volley);
        } else if (id == Lesson::Reel) {
            assert(attachment >= 18 && (flags & Fire) && g.harpoonTarget == -1 && g.foes[0].hp);
        } else {
            assert(g.floor == 1 && (g.flags & Touch) && (flags & Leap));
            if (id == Lesson::Recover) {
                auto p = g.fleet[1].pose.local(g.p);
                assert(climbing && (flags & Catch) && p.x < -5);
            }
            if (id == Lesson::Glide) assert(gliding >= 36);
            if (id == Lesson::Lift) assert((flags & Detonation) && (flags & Boost) && !g.run.loaded);
            if (id == Lesson::Ride) assert((flags & Board) && (flags & Blast) && g.run.rides == 1);
        }
    }
    int ticks = l.ticks;
    Input repeat;
    repeat.jump = true;
    assert(!l.ready(repeat));
    l.observe(g, repeat);
    assert(l.result == expected && l.ticks == ticks);
    l.begin(g,id);
    assert(l.ticks == 0 && l.result == Lesson::Flying && g.time == now && !g.dead);
    return ticks;
}
}

int main() {
    for (int id = 0; id < Lesson::Count; ++id) {
        std::printf("%-15s",Lesson::title(id));
        for (auto target : {Lesson::Passed, Lesson::Silver, Lesson::Gold}) {
            auto controls = [target](const Lesson &l, const Game &g) { return gradedInput(l,g,target); };
            int t = exercise(id,target,controls);
            assert(t == exercise(id,target,controls));
            std::printf(" %4d",t);
        }
        std::puts(" ticks (bronze, silver, gold)");
    }
    exercise(Lesson::Jump,Lesson::Failed,[](const Lesson &, Game &) {
        Input i; i.f = 1; i.dash = true; return i;
    },"dash");
    exercise(Lesson::Glide,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.hold = false; return i;
    },"jump");
    exercise(Lesson::Recover,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.grab = g.mantle < 0; i.jump = l.ticks == 28; return i;
    },"grip");
    exercise(Lesson::Lift,Lesson::Failed,[](const Lesson &l, Game &g) {
        g.pitch = .45f; return lessonInput(l,g);
    },"boots");
    exercise(Lesson::Reel,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.fire = l.ticks < 7; return i;
    },"early");
    exercise(Lesson::Reel,Lesson::Failed,[](const Lesson &l, Game &g) {
        g.yaw = 1.f; return lessonInput(l,g);
    },"Missed");
    exercise(Lesson::Winch,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.dash = l.ticks == 120; return i;
    },"early");
    exercise(Lesson::Winch,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.dash = false; return i;
    },"expired");
    exercise(Lesson::Ride,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.board = false; return i;
    },"Missed");
    exercise(Lesson::Ride,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.jump = !l.ticks; return i;
    },"expired");
    exercise(Lesson::Winch,Lesson::Failed,[](const Lesson &l, Game &g) {
        auto i = lessonInput(l,g); i.f = 1; return i;
    },"in place");
    // Early actions are common with a controller. Check partial throttle,
    // a held leap, pre-gripping and holding use through the missile catch.
    for (int id : {Lesson::Jump,Lesson::Glide,Lesson::Recover,Lesson::Lift,Lesson::Ride}) {
        auto controls = [](const Lesson &l, Game &g) {
            Input i = lessonInput(l,g);
            if (l.id == Lesson::Jump) { i.jump = !l.ticks; i.hold = true; }
            if (l.id == Lesson::Glide) i.f = .70f;
            if (l.id == Lesson::Recover) { i.f = .70f; i.grab = true; }
            if (l.id == Lesson::Lift) { i.f = .70f; i.rocket = l.ticks == 54; }
            if (l.id == Lesson::Ride) i.board = true;
            return i;
        };
        exercise(id,id == Lesson::Glide ? Lesson::Passed : Lesson::Gold,controls);
    }
    std::puts("PASS seven drills, 21 repeated medal paths, 11 misses, 5 alternate inputs, idle and retry boundaries.");
}
#endif
