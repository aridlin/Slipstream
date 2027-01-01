// Offscreen only. Run sender and receiver as separate game processes with
// independent campaign profiles and transfer just the public challenge text.
#define main archivedGame
#include "main.cpp"
#undef main
#define main archivedPilot
#include "campaign.cpp"
#undef main
#include <cassert>
void verifyCode() {
    FlightCard a,b;
    a.course.option={14,5666,1,2,4,3};
    auto base=a.code();
    assert(FlightCard::decode(base,b) && b.course==a.course && b.inputs.empty());
    TrialInput frame;
    frame.word[4]=std::bit_cast<uint32_t>(1.f);
    a.inputs.resize(FlightCard::maxTicks,frame);
    auto code=a.code();
    assert(FlightCard::decode(code,b) && b.inputs.size()==FlightCard::maxTicks);
    auto wrapped=code;
    for(size_t j=72;j<wrapped.size();j+=74) wrapped.insert(j,"\r\n");
    assert(FlightCard::decode(" \t"+wrapped+"\n",b) && b.code()==code);
    assert(!FlightCard::decode(code+char(0),b));
    for(size_t j=0;j<code.size();j++) {
        std::string bad=code;
        bad[j]=bad[j]=='g'?'e':'g';
        assert(!FlightCard::decode(bad,b));
    }
    assert(!FlightCard::decode(std::string(FlightCard::maxText+1,'A'),b));
    a.inputs[1].word[1]=0x7fc00000;
    assert(!FlightCard::decode(a.code(),b));
    a.inputs[1]=frame;
    a.course.option[0]=30;
    assert(!FlightCard::decode(a.code(),b) && b.course.option[0]==14);
    a.course.option[0]=0;
    a.inputs.emplace_back(frame);
    assert(!FlightCard::decode(a.code(),b));
    for(int stage=0; stage<stages; ++stage)
        for(int route=0;route<3;route++)
            for (int rules=0;rules<4;rules++) {
                TrialCourse c;
                c.option={stage,stage*7,route,rules,rules==3?0:stage%6,rules==3?0:stage%4};
                Game g;
                c.launch(g);
                assert(c.valid() && g.difficulty==route && g.run.stage==stage+1 && g.rules.mode()==c.preset());
                assert(g.run.gun==1+c[TrialCourse::Weapon] && !g.run.lives && !g.convoy.active);
                assert(g.weapon==(rules==3 || (g.run.gun==Riveter && stage<2)?0:g.run.gun));
            }
    std::cout<<"PASS 360 starts, three-minute repeats, invalid seed fields, nonfinite axes, count, checksum and version rejection.\n";
}
void submit(App &a, const Leg &leg, bool chase) {
    auto &v=a.hud.trial;
    int tick=0;
    for(auto &f:leg.tape) {
        a.game.yaw=f.yaw;
        a.game.pitch=f.pitch;
        if(f.slip || a.game.slowed)
            a.game.timeStep(f.slip?timestep/.35f:timestep,f.slip);
        a.input=f.input;
        a.physics();
        tick++;
        if(chase) {
            assert(a.race.rival.p==a.game.p && a.race.rival.velocity==a.game.velocity);
            assert(a.race.rival.style.score()==a.game.style.score());
        }
        if(tick==800 && !chase) {
            a.frame("work/trial-flight.png");
            a.keydown(SDLK_ESCAPE);
            a.frame("work/trial-paused.png");
            a.keydown(SDLK_F8);
            assert(a.hud.reel.open);
            a.keydown(SDLK_ESCAPE);
            a.keydown(SDLK_RETURN);
            assert(a.mode==Mode::Running);
        }
    }
    assert(v.result && v.ticks==tick && a.game.won && !a.game.dead && a.mode==Mode::Paused);
    if(chase) assert(!v.split && v.rivalTicks==tick && v.rivalPeak==v.peak);
}
void validate(App &a) {
    auto &v=a.hud.trial;
    assert(v.checking);
    int count=0;
    while(v.checking && count++<2000) a.advance(.016f);
    assert(!v.checking);
}
std::string readText(std::string path) {
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char **argv) {
    assert(argc==3 || argc==4);
    std::cout.setf(std::ios::unitbuf);
    bool send=std::string(argv[1])=="send";
    if(send) verifyCode();
    App a;
    a.portraitCheck=true;
    a.init(send?1:39,0,true);
    assert(std::string(SDL_GetCurrentVideoDriver())=="offscreen");
    std::string path="work/isolated-"+std::to_string(savefile::processId())+"/";
    assert(std::filesystem::create_directories(path));
    a.logPath=path+"beacon.txt"; a.scorePath=path+"times.txt";a.themePath=path+"theme.txt";
    a.loadCheckpoint();
    a.hud.settings.selectPreset(send?FlightRules::Standard:FlightRules::Peaceful);
    a.applyRules();
    a.act(Play);
    const auto saved=a.savedRun.encode(), onDisk=readText(a.checkpointFile);
    assert(!onDisk.empty());
    a.act(Home);
    const auto previous=a.game.run.root;
    const auto rules=a.game.rules;
    auto &v=a.hud.trial;
    a.frame("work/trial-title.png");
    std::string folder=std::filesystem::absolute(path).string();
    assert(SDL_setenv("SLIPSTREAM_CLIP_DIR",folder.c_str(),1)==0);
    a.keydown(SDLK_v);
    assert(v.open && !v.active);
    if(send) {
        a.keydown(SDLK_0);a.keydown(SDLK_0);a.keydown(SDLK_0);a.keydown(SDLK_1);
        assert(v.course[TrialCourse::Seed]==1);
        for(int j=0;j<4;j++) a.keydown(SDLK_DOWN);
        a.keydown(SDLK_RIGHT);
        assert(v.course[TrialCourse::Rig]==1);
        a.frame("work/trial-setup.png");
        a.keydown(SDLK_c);
        assert(v.message=="COURSE COPIED");
        a.keydown(SDLK_v);validate(a);
        assert(!v.rivalTicks && v.course[TrialCourse::Rig]==1);
    } else {
        const auto text=readText(argv[2]);
        assert(!text.empty());
        assert(SDL_SetClipboardText(text.c_str())==0);
        a.keydown(SDLK_v);validate(a);
        assert(v.rivalTicks && v.rivalPeak>0 && v.course[TrialCourse::Rules]==1);
        a.frame("work/trial-rival.png");
        const auto target=a.race.target.code();
        a.keydown(SDLK_s);
        assert(v.message.find("SAVED TO CLIPS")==0);
        std::string shared;
        for(auto &file : std::filesystem::directory_iterator(path))
            if(file.path().filename().string().starts_with("Flight-")) shared=file.path().string();
        assert(!shared.empty() && readText(shared)==target);
        a.keydown(SDLK_ESCAPE);
        // Use the same path handoff as SDL_DROPFILE and --ghost. Synthesizing
        // a native drop through SDL2-compat does not supply an OS drag source.
        a.trialDrop(shared);
        validate(a);
        assert(v.rivalTicks && a.race.target.code()==target);
        assert(target==text);
        auto wrong=a.race.target;
        wrong.peak+=100;
        a.trialRead(wrong.code());validate(a);
        assert(v.message=="STYLE OUT OF SYNC" && a.race.target.code()==target);
        wrong.inputs.pop_back();
        a.trialRead(wrong.code());validate(a);
        assert(v.message=="REPLAY OUT OF SYNC" && a.race.target.code()==target);
        a.keydown(SDLK_w);validate(a);
        assert(a.hud.reel.open && a.hud.reel.last==v.rivalTicks-1);
        a.keydown(SDLK_END);
        assert(a.review.scene.won);
        a.keydown(SDLK_ESCAPE);
        a.keydown(SDLK_RIGHT);
        assert(!v.rivalTicks);
        a.keydown(SDLK_LEFT);
        assert(v.rivalTicks);
    }
    a.keydown(SDLK_RETURN);
    assert(!v.open && v.active && a.game.rules.mode()==FlightRules::Standard);
    for(int i=0;i<80;i++) a.physics();
    assert(v.ticks==0 && !a.game.time);
    Leg leg;
    Game plan=a.game;
    assert(planStage(plan,leg));
    submit(a,leg,!send);
    a.frame(send?"work/trial-win.png":"work/trial-tie.png");
    if(send) {
        a.keydown(SDLK_c);
        assert(v.message=="RUN COPIED");
        char *data=SDL_GetClipboardText();
        assert(data && a.race.run.code()==data);
        std::ofstream out(argv[2]);
        out<<data;
        SDL_free(data);
    }
    std::cout<<"PASS "<<argv[1]<<" flight "<<a.game.run.stage<<", ticks "<<v.ticks<<", style "<<v.peak
        <<", "<<a.race.run.code().size()<<" ASCII bytes\n";
    a.keydown(SDLK_g);validate(a);
    assert(v.active && !v.result && !v.ticks && v.rivalTicks);
    a.input.dash=true;
    a.input.x=1;
    for(int i=0;i<2800 && !v.result;i++) {
        a.input.x=1;
        a.physics();
        if(i==180) a.frame("work/trial-duel.png");
    }
    assert(v.result && a.game.dead);
    a.keydown(SDLK_r);
    assert(!v.ticks && !v.result && v.active && a.hud.reel.available==false);
    a.keydown(SDLK_ESCAPE);a.keydown(SDLK_b);
    assert(v.open && !v.active);
    a.race.personal={};
    a.keydown(SDLK_l);validate(a);
    assert(v.rivalTicks==int(leg.tape.size()));
    a.keydown(SDLK_ESCAPE);
    assert(a.mode==Mode::Menu && a.game.run.root==previous && a.game.rules==rules);
    assert(a.savedRun.encode()==saved && readText(a.checkpointFile)==onDisk && !v.open);
    a.keydown(SDLK_F9);
    a.frame("work/trial-title-tall.png");
    a.keydown(SDLK_v);a.frame("work/trial-setup-tall.png");
    if(argc==4 && !send) {
        a.trialDrop(argv[3]);validate(a);
        assert(v.rivalTicks>30*144);
        a.keydown(SDLK_w);validate(a);
        assert(a.hud.reel.open && a.hud.reel.last==v.rivalTicks-1);
        a.keydown(SDLK_END);
        assert(a.review.scene.won);
        a.keydown(SDLK_HOME);
        assert(!a.review.scene.won && a.review.scene.time<.05f);
        a.frame("work/trial-long.png");
        a.keydown(SDLK_ESCAPE);
        assert(a.savedRun.encode()==saved && readText(a.checkpointFile)==onDisk);
        std::cout<<"PASS full-length watch and seek, "<<v.rivalTicks<<" ticks\n";
    }
    if (!send) {
        auto click=[&](int action) {
            auto dims=a.hud.layout(a.world.w,a.world.h,a.mode);
            for(float y=9;y<810;y+=25) for(float x=16;x<dims.width;x+=25) {
                float u=x/dims.width,b=(y+dims.extra)/(810+2*dims.extra);
                a.hud.draw(a.game,a.world,a.mode,u,b,a.muted,0);
                if(a.hud.hot!=action) continue;
                SDL_Event finger{};
                finger.tfinger.fingerId=127;
                finger.tfinger.x=u;
                finger.tfinger.y=b;
                for(auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
                    finger.type=type;
                    a.touchEvent(finger);
                }
                return;
            }
            assert(false && "Unreachable touch action");
        };
        auto old=v.course;
        click(PlanSeedInput);
        click(PlanDigit0+6); click(PlanBack);
        assert(!v.numberPad && old==v.course);
        click(PlanSeedInput);
        for(int j:{0,6,0,9}) click(PlanDigit0+j);
        click(PlanErase);click(PlanDigit0+8);
        a.frame("work/trial-seed-pad.png");
        click(PlanAccept);
        assert(!v.rivalTicks && !v.numberPad && v.course[TrialCourse::Seed]==608);
        click(TrialLaunch);
        a.input.f=1;
        a.physics();
        a.keydown(SDLK_ESCAPE);
        click(Play);
        assert(v.active && a.mode==Mode::Running);
        a.keydown(SDLK_ESCAPE);click(TrialBack);
        assert(v.open && !v.active && a.hud.pad.enabled);
        SDL_Event physical{};
        physical.type=SDL_MOUSEBUTTONDOWN;
        physical.button.which=1;
        a.touchEvent(physical);
        assert(!a.hud.pad.enabled);
        assert(a.savedRun.encode()==saved && readText(a.checkpointFile)==onDisk);
        std::cout<<"PASS portrait touch seed, cancel, edit, launch, pause, resume, return and mouse handoff.\n";
    }
    std::cout<<"PASS watch, copy, rematch, crash, instant retry, disk restore and unchanged campaign checkpoint.\n";
}
