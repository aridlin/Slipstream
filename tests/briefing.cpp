// Drive the real handoff and disposable lesson with an offscreen SDL window.
// Never resolve a system profile, even when this test runs outside the make target.
#define main archivedGame
#include "main.cpp"
#undef main
#define LESSONS_INPUT_ONLY
#include "lessons.cpp"
#undef LESSONS_INPUT_ONLY
#include "virtual_pad.hpp"
#include <cassert>
#include <filesystem>

int main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    App a;
    a.portraitCheck=true;
    a.init(77,1,true);
    assert(std::string(SDL_GetCurrentVideoDriver())=="offscreen");
    std::cout.setf(std::ios::unitbuf);
    const auto dir="work/briefing-"+std::to_string(savefile::processId())+"/";
    assert(std::filesystem::create_directories(savefile::path(dir)));
    a.themePath=dir+"theme.txt";
    a.schoolFile=dir+"school-v1.txt";
    a.loadCampaigns(dir);
    a.act(Play);
    assert(a.mode==Mode::Running && a.hud.hasSave && !a.hud.saveFailed);
    const auto bank=a.checkpointFile;
    assert(bank==campaignSave::Files(dir,0).bank);
    auto bytes=[&] {
        std::ifstream in(savefile::path(bank),std::ios::binary);
        assert(in);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    const auto original=bytes(),stored=a.savedRun.encode();
    const auto seed=a.game.run.root, tender=a.game.run.tender;
    const auto initialTime=a.game.time;
    const auto generator=a.seeds;
    auto intact=[&] {
        assert(!original.empty() && bytes()==original && a.savedRun.encode()==stored);
        assert(a.hud.hasSave && !a.hud.saveFailed && a.checkpointFile==bank);
    };
    auto clean=[&] {
        const auto &i=a.input;
        assert(!i.x && !i.f && !i.jump && !i.hold && !i.dash && !i.dive);
        assert(!i.fire && !i.pulse && !i.board && !i.grab && !i.rocket && !i.altFire);
        assert(!i.leftPress && !i.rightPress && !i.ignite && !a.resetPressed);
        assert(!a.hud.pad.pressing && !a.hud.pad.count && !a.hud.pad.secondRocketTap);
    };
    using B=TrainingOffer;
    auto &o=a.hud.offer;
    auto &s=a.hud.school;
    auto key=[&](SDL_Keycode k) { a.keydown(k); };
    auto shot=[&](const std::string &name) {
        a.frame("work/briefing-"+name+".png");
        assert(glGetError()==GL_NO_ERROR);
    };
    auto playLine=[&](int beat) {
        assert(o.line==beat && !o.choice() && o.countdown<0);
        const float duration=o.page().seconds;
        int n=0;
        while(o.line==beat && n<200) { a.advance(.05f); ++n; }
        assert(n*.05f>=duration-.051f && n*.05f<=duration+.051f);
        assert(!a.game.started && a.game.time==initialTime);
    };
    auto opening=[&] {
        assert(!o.active() && !s.open && !s.flying && !a.beforeSchool);
        assert(a.mode==Mode::Running && a.world.opening==0 && !a.game.started);
        assert(a.game.run.root==seed && a.game.run.tender==tender && a.game.time==initialTime);
        assert(a.seeds==generator);
        clean(); intact();
        key(SDLK_SPACE);
        assert(a.world.opening<0);
        clean();
    };
    auto countdown=[&](bool mission) {
        assert(o.line==B::Count && o.inRoom() && o.countdown>=0 && o.countdown<.1f);
        assert(o.mission==mission && !s.flying);
        key(SDLK_SPACE); key(SDLK_ESCAPE);
        unsigned beats=0;
        int frames=0;
        while(o.active() && frames<190) {
            assert(o.inRoom() && o.countdown>=0 && o.countdown<3 && !s.flying);
            const int second=int(o.countdown);
            if(!(beats&(1u<<second))) shot("count-"+std::to_string(3-second)+(mission?"":"-replay"));
            beats|=1u<<second;
            a.advance(1.f/60);
            ++frames;
        }
        assert(beats==7 && frames>=178 && frames<=182 && !o.active());
        assert(s.open && s.flying && s.guided && s.mission==mission && s.drill.id==Lesson::Jump);
        assert(a.mode==Mode::Running && a.world.opening<0 && a.beforeSchool);
        for(int i=0;i<20;++i) a.advance(1.f/60);
        assert(!s.drill.ticks && !s.graded());
        clean(); intact();
    };

    // The first press completes the voice line. The second advances once.
    a.blackSun();
    a.world.room=16.95f;
    a.advance(.08f);
    assert(a.world.room<0 && o.active());
    assert(o.line==B::Greeting && !o.inRoom() && !o.visible());
    a.advance(.1f);
    assert(o.speaking() && o.visible()>0);
    key(SDLK_SPACE);
    assert(o.line==B::Greeting && !o.speaking() && o.visible()==std::strlen(o.page().words));
    shot("greeting");
    key(SDLK_RETURN);
    assert(o.line==B::Training && o.elapsed==0);
    for(int id=B::Training;id<B::Answer;++id) playLine(id);
    assert(o.choice() && !o.inRoom());
    shot("choice");
    for(int i=0;i<400;++i) a.advance(.05f);
    key(SDLK_k);key(SDLK_F8);key(SDLK_BACKQUOTE);key(SDLK_r);
    assert(o.choice() && !s.open && !a.hud.console.open && !a.hud.reel.open);
    clean(); intact();
    key(SDLK_n);
    for(int id=B::Refuse;id<=B::Luck;++id) playLine(id);
    opening();
    std::cout<<"PASS timed dialogue, persistent choice, keyboard refusal and departure.\n";

    a.startOffer(true);
    key(SDLK_ESCAPE);assert(o.choice());
    key(SDLK_y);assert(o.line==B::Accept);
    key(SDLK_ESCAPE);
    countdown(true);
    a.input.f=1; a.physics();
    assert(s.drill.ticks==1);
    a.saveCheckpoint();
    key(SDLK_ESCAPE);
    assert(a.mode==Mode::Paused && s.flying && !s.graded());
    key(SDLK_ESCAPE);
    opening();

    // Complete a real jump. A medal can persist, the mission cannot change.
    a.startOffer(true);
    key(SDLK_ESCAPE);key(SDLK_y);
    for(int id=B::Accept;id<B::Count;++id) {
        assert(o.inRoom()==(id>=B::Follow));
        if(id==B::Guide) shot("guide");
        playLine(id);
    }
    countdown(true);
    for(int n=0;n<1500 && !s.graded();++n) {
        a.input=lessonInput(s.drill,a.game);
        a.physics();
    }
    assert(s.earned()==3 && s.cleared()==1 && a.mode==Mode::Paused && !s.saveError);
    const auto record=s.encode();
    key(SDLK_ESCAPE);
    opening();
    // A previous medal and a saved checkpoint must never bypass the meeting choice.
    assert(a.hud.hasSave && s.cleared());
    a.blackSun();
    key(SDLK_SPACE);
    assert(o.active() && o.mission);
    key(SDLK_ESCAPE);key(SDLK_n);key(SDLK_ESCAPE);
    opening();
    for(auto stop : {Mode::Shop, Mode::Supplies}) {
        a.setMode(stop);
        a.blackSun();
        key(SDLK_SPACE);key(SDLK_ESCAPE);key(SDLK_y);key(SDLK_ESCAPE);
        countdown(true);
        key(SDLK_ESCAPE);key(SDLK_ESCAPE);
        assert(a.mode==stop && !a.beforeSchool && a.world.opening<0);
        intact();
    }
    a.setMode(Mode::Running);
    a.act(Home);
    assert(a.mode==Mode::Menu && !s.open);
    std::cout<<"PASS real three-second count, pause and grade exits, gold jump and unchanged campaign.\n";

    key(SDLK_k);key(SDLK_t);
    assert(o.active() && !o.mission);
    key(SDLK_ESCAPE);key(SDLK_RIGHT);
    assert(o.choice() && !o.yes);
    key(SDLK_RETURN);assert(o.line==B::Refuse);
    key(SDLK_ESCAPE);
    assert(!o.active() && s.open && !s.flying && a.mode==Mode::Menu);
    key(SDLK_ESCAPE);
    assert(!s.open);
    auto tap=[&](Action id) {
        auto &nav=a.hud.controller;
        nav.attached=true; a.frame(); nav.attached=false;
        for(auto t:nav.targets) if(t.id==id) {
            assert(t.center.x>0 && t.center.x<1 && t.center.y>0 && t.center.y<1);
            for(auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
                SDL_Event e{}; e.type=type;
                e.tfinger.fingerId=3; e.tfinger.x=t.center.x; e.tfinger.y=t.center.y;
                assert(a.touchEvent(e));
            }
            clean();
            return;
        }
        std::cerr<<"Missing briefing button "<<int(id)<<"\n";
        assert(false);
    };
    SDL_SetWindowSize(a.window,390,844);
    a.hud.pad.enabled=true;
    tap(SchoolOpen); tap(SchoolBriefing);
    assert(o.line==B::Greeting && !o.mission);
    tap(OfferNext); assert(o.line==B::Greeting && o.filled);
    tap(OfferNext); assert(o.line==B::Training);
    tap(OfferSkip); assert(o.choice());
    shot("choice-portrait");
    tap(OfferNo); assert(o.line==B::Refuse);
    tap(OfferSkip);assert(s.open && !s.flying && !o.active());
    tap(SchoolBriefing); tap(OfferSkip); tap(OfferYes);
    assert(o.line==B::Accept);
    tap(OfferSkip); countdown(false);
    key(SDLK_ESCAPE); tap(SchoolBack);
    assert(s.open && !s.flying && a.mode==Mode::Menu);
    intact();
    std::cout<<"PASS manual replay, portrait rendered targets, touch acceptance and refusal.\n";

    SDL_SetWindowSize(a.window,1280,800);
    a.hud.pad.enabled=false;
    a.startPad();
    VirtualPad pad{a};
    pad.attach();pad.tick();a.frame();
    pad.tap(C::X);assert(o.line==B::Greeting && !o.mission);
    pad.tap(C::B);assert(o.choice());
    pad.tap(C::B);assert(o.line==B::Refuse);
    pad.tap(C::B);assert(s.open && !s.flying && !o.active());
    pad.tap(C::X);pad.tap(C::B);pad.tap(C::Right);
    assert(o.choice() && !o.yes);
    pad.tap(C::A);assert(o.line==B::Refuse);
    pad.tap(C::B);
    pad.tap(C::X);pad.tap(C::B);pad.tap(C::Down);pad.tap(C::Up);
    assert(o.choice() && o.yes);
    pad.tap(C::A);assert(o.line==B::Accept);
    pad.tap(C::B);
    countdown(false);
    pad.tap(C::Start);assert(a.mode==Mode::Paused && s.flying);
    pad.tap(C::B);assert(s.open && !s.flying && a.mode==Mode::Menu);
    pad.tap(C::B);assert(!s.open);
    pad.remove();
    assert(s.encode()==record && !a.beforeSchool && !o.active() && a.world.opening<0);
    clean(); intact();
    std::cout<<"PASS virtual controller A/B selection, skip, lesson pause, school return and unchanged save.\n";
}
