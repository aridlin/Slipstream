#include "stunt.inc"
#include <cassert>
#include <cstdio>

int main() {
    for (int delay : {0, 8, 24, 720}) {
        for (bool held : {false, true}) {
            Game g;
            Stunt lesson;
            lesson.reset(g);
            auto wait = [&](int count, bool use) {
                Input i;
                i.board = use;
                for (int n = 0; n < count; ++n)
                    lesson.tick(g, i);
            };
            auto cue = [&](Stunt::Phase phase) {
                for (int n = 0; n < 500 && lesson.phase != phase; ++n)
                    lesson.tick(g, {});
                assert(lesson.phase == phase);
            };
            wait(3 * delay, false);
            assert(lesson.phase == Stunt::Approach && g.floor == 0 && !g.dead);
            Input jump;
            jump.jump = true;
            lesson.tick(g, jump);
            cue(Stunt::Catch);
            wait(delay, false);
            assert(!g.dead && g.floor < 0 && !g.onMissile());
            wait(1, true);
            cue(Stunt::Riding);
            assert(g.onMissile() && g.run.rides == 1 && (g.flags & Board));
            wait(delay, held);
            assert(g.onMissile() && !g.run.airburst);
            lesson.tick(g, jump);
            cue(Stunt::Coast);
            assert(g.velocity.y > 10 && (g.flags & Leap) && (g.flags & Blast));
            cue(Stunt::Landed);
            assert(g.floor == 1 && !g.dead);
        }
    }
    Game g;
    Stunt intro;
    intro.reset(g);
    auto step = [&](bool jump, bool use) {
        Input i;
        i.jump = jump;
        i.board = use;
        intro.tick(g, i);
    };
    for (int n = 0; n < 700 && intro.phase != Stunt::Launch; ++n)
        step(n == 0, true);
    assert(g.onMissile());
    g.yaw = 1.57f;
    step(true, false);
    for (int n = 0; n < 550 && intro.phase != Stunt::Miss; ++n)
        step(false, false);
    assert(intro.phase == Stunt::Miss);
    for (int n = 0; n < 104; ++n)
        step(false, false);
    assert(intro.phase == Stunt::Approach && !g.run.rides && !g.dead && !g.run.airburst);
    puts("Missile intro: 8 real landings, early and late inputs, held and tapped USE, automatic recovery.");
}
