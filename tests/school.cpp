// End-to-end school lifecycle through the actual App, including rendered targets,
// real fixed steps, a virtual SDL controller, touch events and file round trips.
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
    std::string folder="work/school-profile-"+std::to_string(savefile::processId())+"/";
    assert(std::filesystem::create_directories(folder));
    a.logPath=folder+"beacon.txt"; a.scorePath=folder+"times.txt"; a.themePath=folder+"theme.txt";
    a.schoolFile=folder+"school-v1.txt";
    a.loadCheckpoint();
    a.act(Play); a.act(Home);
    assert(a.hud.hasSave && a.mode==Mode::Menu);
    auto file=[&]() {
        std::ifstream in(a.checkpointFile,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    const auto onDisk=file(), stored=a.savedRun.encode();
    assert(!onDisk.empty());
    const auto seed=a.seeds;
    const auto scores=a.scores;
    const auto run=a.game.run;
    const bool chase=a.world.chase;
    auto &s=a.hud.school;
    auto shot=[&](std::string name) {
        a.frame("work/school-"+name+".png");
        assert(glGetError()==GL_NO_ERROR);
    };
    SDL_SetWindowSize(a.window,1440,810);
    shot("title");
    a.keydown(SDLK_k);
    assert(s.open && !s.flying);
    shot("menu");
    a.keydown(SDLK_RETURN);
    a.keydown(SDLK_i);a.keydown(SDLK_F8);a.keydown(SDLK_BACKQUOTE);
    a.act(Home);a.act(ContinueRun);a.act(Endless);
    assert(a.mode==Mode::Running && !a.hud.console.open && !a.hud.reel.open);
    for(int n=0;n<432;n++) a.advance(1.f/60);
    assert(!s.drill.ticks && !s.graded());
    a.keydown(SDLK_ESCAPE);
    assert(a.mode==Mode::Paused);
    shot("pause");
    a.keydown(SDLK_RETURN);
    assert(a.mode==Mode::Running);
    a.input.dash=true;
    for(int n=0;n<1800 && !s.graded();n++) a.physics();
    assert(s.graded() && s.drill.result==Lesson::Failed && s.cleared()==0);
    shot("miss");
    a.keydown(SDLK_r);
    assert(!s.graded() && !s.drill.ticks);
    for(int i=0;i<Lesson::Count;++i) {
        assert(s.flying && s.index==i && s.drill.id==i && !s.drill.ticks && a.mode==Mode::Running);
        shot("ready-"+std::to_string(i));
        a.input.f=1; a.input.jump=true; a.physics();
        a.saveCheckpoint();
        a.keydown(SDLK_r);
        assert(s.drill.ticks==0 && !a.resetPressed && !a.input.jump);
        for(int tick=0;tick<2000 && !s.graded();++tick) {
            a.input=lessonInput(s.drill,a.game);
            a.physics();
            if(tick==40 || tick==103 || tick==211) shot(std::to_string(i)+"-"+std::to_string(tick));
        }
        assert(s.earned()==3 && s.improved && a.mode==Mode::Paused && !s.saveError);
        assert(s.records[i].ticks==s.drill.ticks && s.records[i].medal==3);
        assert(file()==onDisk);
        assert(a.savedRun.encode()==stored);
        assert(a.seeds==seed);
        assert(a.scores==scores);
        std::cout<<"PASS real flight "<<Lesson::title(i)<<" in "<<s.drill.ticks<<" steps.\n";
        shot("award-"+std::to_string(i));
        a.keydown(SDLK_RETURN);
    }
    assert(!s.flying && s.cleared()==Lesson::Count && a.mode==Mode::Menu && a.world.chase==chase);
    assert(a.game.run.root==run.root && a.game.run.tender==run.tender);
    shot("complete");
    a.keydown(SDLK_h);
    a.keydown(SDLK_ESCAPE);
    const auto saved=s.encode();
    s={}; a.readSchool();
    assert(!s.hints && s.encode()==saved);
    for(auto line: {std::string("SCHOOL0 1"),std::string("SCHOOL1 0\n0 0"),saved+" 3",saved+"garbage",
                    std::string("SCHOOL1 2")+saved.substr(9),std::string("SCHOOL1 0\n4 8")+saved.substr(15)}) {
        std::istringstream input(line);
        assert(!s.read(input) && s.encode()==saved);
    }
    School ranked=s;
    ranked.flying=true;
    ranked.drill.result=Lesson::Passed;
    ranked.drill.ticks=1200;
    assert(!ranked.record() && ranked.encode()==saved);
    ranked.drill.ticks=40;
    assert(ranked.record() && ranked.records[ranked.index].ticks==40 && ranked.records[ranked.index].medal==3);
    const auto validPath=a.schoolFile;
    a.schoolFile=folder+"missing/lesson";
    a.act(SchoolOpen); a.keydown(SDLK_h);
    assert(s.saveError);
    shot("storage");
    a.schoolFile=validPath;
    a.saveSchool();
    assert(!s.saveError && s.hints);
    a.keydown(SDLK_ESCAPE);
    std::cout<<"PASS checkpoint isolation, corrupt input, rank preservation, missing directory and retry.\n";

    // Capture the rendered targets, then send finger down/up on the real canvas.
    auto finger=[&](Action action) {
        auto &nav=a.hud.controller;
        nav.attached=true;
        a.frame();
        nav.attached=false;
        for(auto t:nav.targets) if(t.id==action) {
            for(auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
                SDL_Event e{}; e.type=type;
                e.tfinger.fingerId=3; e.tfinger.x=t.center.x; e.tfinger.y=t.center.y;
                assert(a.touchEvent(e));
            }
            return;
        }
        std::cerr<<"No touch target "<<int(action)<<"\n";
        assert(false);
    };
    for(auto size: {vec2(720,1280),vec2(390,844),vec2(800,840),vec2(960,720),vec2(1280,800)}) {
        const auto id=std::to_string(int(size.x));
        SDL_SetWindowSize(a.window,int(size.x),int(size.y));
        a.hud.pad.enabled=true;
        shot("home-"+id);
        finger(SchoolOpen);
        assert(s.open && !s.flying);
        shot("menu-"+id);
        if(s.index!=Lesson::Ride) finger(SchoolLast);
        finger(SchoolGo);
        assert(s.flying && s.drill.id==Lesson::Ride);
        shot("touch-"+id);
        a.keydown(SDLK_ESCAPE);
        shot("pause-"+id);
        finger(SchoolRetry);
        assert(s.flying && a.mode==Mode::Running);
        a.keydown(SDLK_ESCAPE);
        finger(SchoolBack);
        assert(!s.flying && s.open && a.mode==Mode::Menu);
        finger(SchoolBack);
        assert(!s.open);
    }
    std::cout<<"PASS five touch layouts including narrow portrait and Deck aspect.\n";
    // Feed the reference moves through SDL finger events at the actual
    // rendered button locations. Physics must resolve each landing itself.
    SDL_SetWindowSize(a.window,390,844);
    a.frame();
    finger(SchoolOpen);
    for(int id=0;id<Lesson::Count;++id) {
        if(s.index!=id) finger(Action(SchoolFirst+id));
        finger(SchoolGo);
        assert(a.mode==Mode::Running && s.drill.id==id);
        auto &touch=a.hud.pad;
        auto event=[&](int role,bool down) {
            if(touch.down(role)==down) return;
            auto canvas=a.hud.layout(390,844,a.mode);
            touch.extra=canvas.extra;
            vec2 pos=touch.stick(canvas.width);
            touch.buttons(canvas.width,[&](int slot,float x,float y,float,const auto &) {
                if(slot==role) pos={x,y};
            });
            if(role==TouchPad::Move) pos.y-=90*TouchPad::scale(canvas.width);
            SDL_Event e{};
            e.type=down?SDL_FINGERDOWN:SDL_FINGERUP;
            e.tfinger.fingerId=role+16;
            e.tfinger.x=pos.x/canvas.width;
            e.tfinger.y=(pos.y+canvas.extra)/(810+2*canvas.extra);
            a.touchEvent(e);
            assert(touch.down(role)==down);
        };
        for(int tick=0;tick<2000 && !s.graded();++tick) {
            auto i=lessonInput(s.drill,a.game);
            event(TouchPad::Move,i.f>0);
            event(Settings::Jump,i.jump || i.hold);
            event(Settings::Board,i.board);
            event(Settings::Fire,i.fire);
            event(Settings::Grab,i.grab);
            event(Settings::Rocket,i.rocket);
            event(Settings::Dash,i.dash);
            a.sampleBindings();
            a.physics();
        }
        if(!s.earned()) std::cerr<<Lesson::title(id)<<" "<<s.drill.hint()<<"\n";
        assert(s.earned()==3);
        finger(SchoolBack);
    }
    finger(SchoolBack);
    std::cout<<"PASS seven gold flights using touch controls and the binding sampler.\n";
    SDL_SetWindowSize(a.window,1280,800);
    a.hud.pad.enabled=false;
    a.startPad();
    VirtualPad pad{a};
    pad.attach();pad.tick();a.frame();
    pad.go(SchoolOpen);
    assert(s.open && !s.flying);
    pad.tap(C::Down);
    assert(s.index==0);
    shot("pad");
    pad.tap(C::Y);
    assert(!s.hints);
    pad.tap(C::A);
    assert(s.flying && a.mode==Mode::Running);
    pad.focus(false);
    assert(a.mode==Mode::Paused);
    pad.focus(true);
    pad.tap(C::Y); pad.tap(C::X);
    assert(s.hints && !s.drill.ticks && a.mode==Mode::Running);
    shot("pad-live");
    pad.axis(1,-1);
    pad.tick(32*timestep);
    pad.edge(C::A,true);pad.tick(timestep); pad.edge(C::A,false);
    for(int i=0; i<250 && !s.graded(); ++i) pad.tick(timestep);
    assert(s.earned() && a.mode==Mode::Paused);
    pad.axis(1,0);
    pad.tap(C::B); pad.tap(C::B);
    assert(!s.open && !s.flying);
    pad.remove();
    assert(a.mode==Mode::Menu && file()==onDisk && a.savedRun.encode()==stored);
    std::cout<<"PASS controller menu, focus loss, retry, stick and jump landing, exit.\n";
}
