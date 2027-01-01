// A real SDL virtual game controller. Run through the normal event queue,
// UI handlers, game clock and hand sampling with no physical input.
#define main archivedGame
#include "main.cpp"
#undef main
#include <cassert>
#include <limits>

using C=Settings::Controller;
using S=Settings;
struct VirtualPad {
    App &a;
    int index=-1;
    SDL_Joystick *js=nullptr;
    void pump() {
        SDL_GameControllerUpdate();
        a.events();
        a.events();
    }
    void attach() {
        index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,SDL_CONTROLLER_BUTTON_MAX,0);
        assert(index>=0);
        js=SDL_JoystickOpen(index);
        assert(js);
        assert(!SDL_JoystickSetVirtualAxis(js,4,-32768) && !SDL_JoystickSetVirtualAxis(js,5,-32768));
        pump();
        assert(a.flightPad.handle && a.flightPad.id==SDL_JoystickInstanceID(js));
    }
    void remove() {
        SDL_JoystickClose(js);
        assert(!SDL_JoystickDetachVirtual(index));
        pump();
        assert(!a.hud.controller.attached && !a.flightPad.handle);
    }
    void axis(int which,float v) {
        assert(!SDL_JoystickSetVirtualAxis(js,which,Sint16(v*32767)));
        pump();
    }
    void edge(C::Button b,bool on) {
        if(b==C::LT || b==C::RT) {axis(b==C::LT?4:5,on?1:-1);return;}
        for(int i=0;i<SDL_CONTROLLER_BUTTON_MAX;i++) if(FlightPad::button(i)==b) {
            assert(!SDL_JoystickSetVirtualButton(js,i,on));
            pump();
            return;
        }
        assert(false);
    }
    void tick(float dt=.016f) {pump();a.advance(dt);}
    void tap(C::Button b) {edge(b,true);edge(b,false);tick();}
    void focus(bool gain) {
        SDL_Event e{};
        e.type=SDL_WINDOWEVENT;
        e.window.event=gain?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
        assert(SDL_PushEvent(&e)==1);
        pump();
    }
    void point(vec2 target) {
        // Move only through the analog stick. The test controller steers the
        // live cursor toward a rectangle as a player would.
        auto &nav=a.hud.controller;
        for(int i=0;i<200;i++) {
            vec2 d=(target-(nav.pointer?nav.pos:vec2(.5f)))*vec2(a.world.w,a.world.h);
            if(nav.pointer && glm::length(d)<2.f) break;
            vec2 stick=glm::length(d)<1?vec2(.2f,0):glm::normalize(d)*min(.98f,.19f+glm::length(d)/20.f);
            axis(0,stick.x);axis(1,stick.y);
            tick(.008f);
        }
        axis(0,0);axis(1,0);tick();
        assert(glm::distance(target,nav.pos)<.008f);
    }
    void go(Action id) {
        a.frame();
        for(auto t:a.hud.controller.targets) if(t.id==id) {
            point(t.center);
            a.frame();
            assert(a.hud.hot==id);
            tap(C::A);
            return;
        }
        std::cerr<<"missing button "<<int(id)<<"\n";
        assert(false);
    }
};
static void profile(const C &cfg) {
    Settings s, restored;
    s.controller=cfg;
    std::ostringstream bytes;
    s.write(bytes);
    const auto value=bytes.str();
    auto position=value.find("PAD1 ");
    assert(position!=std::string::npos);
    for(auto line:{std::string{},std::string("PAD1 20 85 1 4 4 2"),std::string("PAD1 8 0 0"),
            std::string("PAD1 11 120 0 0 1 2 3 4 5 6 7 8 9 10 11 12 20"),
            std::string("PAD1 11 120 0 0 1 2 3 4 5 6 7 8 9 10 11 12 12")}) {
        std::istringstream in(value.substr(0,position)+line);
        restored.controller=cfg;
        restored.read(in);
        assert(restored.controller.key==C{}.key && restored.controller.dead==16);
    }
    std::istringstream in(value);
    restored.read(in);
    assert(restored.controller.key==cfg.key && restored.controller.speed==cfg.speed &&
           restored.controller.dead==cfg.dead && restored.controller.invert==cfg.invert);
}
int main() {
    std::cout.setf(std::ios::unitbuf);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    App a;
    a.portraitCheck=true;
    a.init(1,1,true);
    assert(std::string(SDL_GetCurrentVideoDriver())=="offscreen");
    a.startPad();
    VirtualPad pad{a};
    auto &nav=a.hud.controller;
    auto &cfg=a.hud.settings.controller;
    pad.attach();
    pad.tick();a.frame();
    pad.tap(C::View);
    assert(nav.open && nav.active);
    a.frame("work/pad-controls.png");
    pad.tap(C::A);
    assert(nav.waiting);
    pad.tap(C::RB);
    assert(cfg.button(S::Jump)==C::RB && cfg.button(S::Rocket)==C::A);
    pad.tap(C::Up);pad.tap(C::Right);
    pad.tap(C::Up);pad.tap(C::Right);
    pad.tap(C::Up);pad.tap(C::Left);
    assert(cfg.dead==15 && cfg.speed==105 && cfg.invert);
    profile(cfg);
    pad.tap(C::View);
    assert(!nav.open);
    std::cout<<"PASS gamepad config, rebind, persisted fields, legacy and corrupt profiles\n";
    pad.tap(C::RS);
    assert(a.hud.wardrobe.open);
    pad.tap(C::Right);
    pad.tap(C::X);
    assert(a.hud.wardrobe.preview==1 && a.hud.wardrobe.airborne);
    pad.tap(C::A);
    assert(!a.hud.wardrobe.worn);
    pad.tap(C::B);
    assert(!a.hud.wardrobe.open);
    pad.tap(C::X);
    assert(a.hud.trial.open);
    pad.tap(C::Right);pad.tap(C::Down);pad.tap(C::B);
    assert(!a.hud.trial.open);
    pad.tap(C::Y);
    assert(a.hud.planner.open);
    pad.tap(C::RB);
    assert(a.hud.planner.tab==1);
    pad.tap(C::B);
    assert(!a.hud.planner.open);
    a.frame();
    pad.tap(C::Up);
    a.frame("work/pad-title.png");
    assert(nav.pointer && a.hud.hot!=None);
    pad.go(OpenSettings);
    assert(a.hud.settings.open);
    pad.tap(C::RB);pad.tap(C::RB);
    assert(a.hud.settings.view==S::Audio);
    pad.tap(C::B);
    assert(!a.hud.settings.open);
    pad.go(Play);
    assert(a.mode==Mode::Running);
    if(a.world.opening>=0) pad.tap(C::A);
    std::cout<<"PASS wardrobe, custom Endless, ghost course, pointer, D-pad and audio panel\n";
    pad.axis(0,.1f);pad.axis(2,.1f);
    a.sampleBindings();
    const float yaw=a.game.yaw;
    pad.tick();
    assert(a.input.x==0 && a.game.yaw==yaw);
    pad.axis(0,.57f);pad.axis(1,-.63f);pad.axis(2,.87f);pad.axis(3,-.56f);
    const float pitch=a.game.pitch;
    pad.tick();
    assert(a.game.yaw<yaw && a.game.pitch<pitch);
    a.sampleBindings();
    assert(a.input.x>.4f && a.input.f>.5f && a.input.x<.7f && a.input.f<.7f);
    for(int i=0;i<4;i++) pad.axis(i,0);
    pad.edge(C::RB,true);
    assert(a.input.jump);
    a.sampleBindings();
    assert(a.input.hold);
    pad.tick();
    pad.edge(C::RB,false);
    cfg=C{};
    pad.edge(C::LB,true);
    assert(a.input.dash);
    pad.edge(C::LB,false);
    pad.edge(C::X,true);pad.edge(C::Y,true);
    assert(a.input.board && a.input.pulse);
    pad.edge(C::X,false);pad.edge(C::Y,false);
    pad.tick();
    a.input={};
    pad.edge(C::LT,true);pad.edge(C::RT,true);
    a.sampleBindings();
    assert(a.input.leftPress && a.input.rightPress && a.input.fire && a.input.grab);
    a.input={};
    pad.axis(5,-.35f);
    a.sampleBindings();
    assert(a.input.fire && !a.input.leftPress);
    pad.axis(5,-.77f);
    a.input={};
    a.sampleBindings();
    assert(!a.input.fire && a.input.grab);
    a.frame("work/pad-flight.png");
    pad.focus(false);
    assert(!a.padHeld(S::Grab) && a.mode==Mode::Paused);
    pad.focus(true);
    pad.tap(C::Start);
    assert(a.mode==Mode::Running && !a.padHeld(S::Grab));
    pad.edge(C::LT,false);
    pad.edge(C::LT,true);
    assert(a.padHeld(S::Grab));
    pad.remove();
    assert(!a.padHeld(S::Grab) && a.mode==Mode::Paused && !a.input.rightPress);
    pad.attach();
    pad.tap(C::Start);
    assert(a.mode==Mode::Running);
    std::cout<<"PASS analog move, look, remapped jump, hands, trigger hysteresis, focus gate, removal and reconnect\n";
    // Stage specific fixtures, leaving inputs on the virtual controller.
    // Staged flight start. The I/O under test is real SDL input here too.
    a.world.chase=false;
    a.begin(1,1);
    a.setMode(Mode::Running);
    pad.axis(1,-1);
    for(int i=0;i<38;i++) pad.tick();
    pad.axis(1,0);pad.tap(C::Start);
    assert(a.mode==Mode::Paused && a.hud.reel.available);
    pad.tap(C::X);
    assert(a.hud.reel.open);
    pad.tap(C::A);
    pad.tap(C::Y);pad.tap(C::Y);
    assert(a.hud.reel.camera==2);
    float original=a.review.lens.yaw;
    pad.axis(2,.87f);pad.tick(.04f);pad.axis(2,0);
    assert(a.review.lens.yaw!=original);
    pad.tap(C::X);
    assert(a.hud.reel.keys.size()==1);
    pad.tap(C::LB);pad.tap(C::View);
    assert(a.hud.reel.clean);
    pad.tap(C::View);
    a.frame("work/pad-review.png");
    pad.tap(C::B);
    assert(!a.hud.reel.open && a.mode==Mode::Paused);
    pad.tap(C::Start);
    assert(a.mode==Mode::Running);
    a.hud.wires.begin(76);
    pad.tick();
    a.frame();
    pad.tap(C::Left);
    for(int i=0;i<4;i++) {
        for(int j=0;j<3;j++) pad.tap(C::Up);
        for(int j=0;j<i;j++) pad.tap(C::Down);
        pad.edge(C::A,true);
        assert(a.hud.wires.lead==i);
        pad.tap(C::Right);
        for(int j=0;j<3;j++) pad.tap(C::Up);
        for(int j=0;j<4 && a.hud.wires.order[j]!=i;j++) pad.tap(C::Down);
        pad.edge(C::A,false);
        assert(a.hud.wires.connected&(1<<i));
        if(i<3) pad.tap(C::Left);
    }
    assert(!a.hud.wires.open && (a.game.run.completed&Run::Power));
    a.game.run.stage=2;
    a.setMode(Mode::Supplies);
    pad.tick();
    pad.tap(C::X);
    assert(a.hud.atm.open);
    pad.tap(C::Y);
    assert(a.hud.atm.raised);
    pad.tap(C::B);
    assert(!a.hud.atm.open);
    pad.go(Depart);
    assert(a.mode==Mode::Running);
    a.act(Home);
    a.hud.room.state=RoomView::Lobby;
    pad.tick();a.frame();
    pad.tap(C::RB);
    assert(a.hud.room.state==RoomView::Join);
    pad.go(RoomDigit1);pad.go(RoomDigit2);pad.go(RoomDigit3);
    pad.go(RoomDigit4);pad.go(RoomDigit5);pad.go(RoomDigit6);
    assert(a.hud.room.digits=="123456");
    pad.tap(C::X);
    assert(a.hud.room.digits=="12345");
    pad.tap(C::B);
    assert(a.hud.room.state==RoomView::Lobby);
    pad.tap(C::B);
    assert(!a.hud.room.active());
    std::cout<<"PASS replay capture, orbit controls and keyframe, wiring, supplies, ATM and lobby digits\n";
    a.begin(1,1);a.setMode(Mode::Running);
    a.hud.room.state=RoomView::Flying;
    a.hud.room.coop=a.hud.room.peerDown=true;
    a.game.run.scrap=9;
    pad.edge(C::RS,true);pad.edge(C::RS,false);
    assert(a.hud.room.pending && a.game.run.scrap==4);
    pad.edge(C::RS,true);pad.edge(C::RS,false);
    assert(a.game.run.scrap==4);
    a.hud.room={}; a.online={};
    a.act(Home);
    a.crewDrill(Game::Team::Gunner);
    pad.tick();
    pad.edge(C::X,true);
    for(int i=0;i<42;i++) pad.tick();
    pad.edge(C::X,false);
    assert(a.game.aboard());
    a.frame("work/pad-crew.png");
    a.act(Home);
    a.togglePortrait();
    pad.tick();a.frame();
    pad.tap(C::View);
    a.frame("work/pad-tall.png");
    pad.tap(C::View);
    pad.go(EditEndless);
    assert(a.hud.planner.open);
    pad.go(PlanSeedInput);
    assert(a.hud.planner.numberPad);
    for(int j=1;j<=4;j++) pad.go(Action(PlanDigit0+j));
    pad.go(PlanAccept);
    assert(a.hud.planner.draft.values[EndlessPlan::Seed]==1234);
    pad.tap(C::B);
    assert(!a.hud.planner.open);
    assert(glGetError()==GL_NO_ERROR);
    pad.remove();
    std::cout<<"PASS single charged revive, winch, portrait pad, seed 1234\n";
}
