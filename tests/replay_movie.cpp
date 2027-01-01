// Linux, explicit scratch directory only. Use the same keys as a user to
// cancel one partial export and then save an entire vertical run.
#define main archivedGame
#include "main.cpp"
#undef main
#define main archivedPilot
#include "campaign.cpp"
#undef main
#include <cassert>
int main(int argc, char **argv) {
    const bool slow = argc == 2 && std::string(argv[1]) == "--slow";
    const int frames = slow ? 14400 : 1800;
    if (!std::getenv("SLIPSTREAM_CLIP_DIR")) return 2;
    Game plan;
    auto choice=FlightRules::preset(FlightRules::Peaceful);
    plan.endless(0,1,choice);
    Leg leg;
    assert(planStage(plan,leg,20) && leg.tape.size()>=4320);
    App a;
    a.portraitCheck=true;
    a.init(1,1,true);
    a.hud.settings.selectPreset(FlightRules::Peaceful);
    a.applyRules();
    a.startDistance(false);
    assert(a.game.rules.peaceful && a.game.difficulty==1);
    a.keydown(SDLK_F9);
    a.muted=false;
    for (int j=0;j<4320;j++) {
        const auto &f=leg.tape[j];
        a.game.yaw=f.yaw;
        a.game.pitch=f.pitch;
        a.input=f.input;
        a.physics();
        assert(!a.game.dead && !a.rewind.active);
    }
    const auto &end=a.game;
    const auto p=end.p;
    const auto t=end.time;
    const int metres=end.convoy.metres;
    a.keydown(SDLK_ESCAPE);
    a.keydown(SDLK_F8);
    auto &v=a.hud.reel;
    assert(v.open && v.canSave && v.last==4319 && v.marks.size()>5);
    if (slow) {
        SDL_SetWindowSize(a.window,270,480);
        for (int j=0;j<3;j++) a.keydown(SDLK_TAB);
        assert(v.rate==3);
    }
    a.keydown(SDLK_3);
    a.review.lens.yaw=-.8f;
    a.review.lens.pitch=-.37f;
    a.review.lens.length=8.f;
    a.review.lens.fov=83;
    a.keydown(SDLK_k);
    a.keydown(SDLK_END);
    a.review.lens.yaw=.8f;
    a.keydown(SDLK_k);
    a.keydown(SDLK_x);
    assert(v.exporting);
    a.frame("work/reel-saving.png");
    assert(a.clip && a.clip->frame==1);
    a.keydown(SDLK_ESCAPE);
    assert(v.open && !v.exporting && !a.clip && v.tick==4319);
    a.keydown(SDLK_x);
    assert(v.exporting);
    for (int f=0;f<frames;f++) {
        assert(a.clip && a.clip->frame==f);
        a.advance(.043f);
        a.frame();
        if (!(f%600)) std::cout << f << " / " << frames << "\n" << std::flush;
    }
    assert(!v.exporting && v.message=="MP4 SAVED" && !a.clip && v.tick==4319);
    a.keydown(SDLK_ESCAPE);
    assert(!v.open && a.game.p==p && a.game.time==t && a.game.convoy.metres==metres);
    std::cout<<"PASS cancelled and saved full clip from "<<metres<<" m. "<<v.marks.size()<<" highlights and no pilot changes.\n";
}
