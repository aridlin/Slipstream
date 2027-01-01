// Wardrobe is a local visual preference. Verify it against the real title,
// isolated display and checkpoint writers rather than a fabricated menu.
#define main archivedGame
#include "main.cpp"
#undef main
#include <cassert>
int main() {
    App a;
    a.portraitCheck=true;
    a.init(77,1,true);
    assert(std::string(SDL_GetCurrentVideoDriver()) == "offscreen");
    std::string folder="work/suit-test-"+std::to_string(savefile::processId())+"/";
    assert(std::filesystem::create_directories(folder));
    a.logPath=folder+"beacon.txt"; a.scorePath=folder+"times.txt"; a.themePath=folder+"theme.txt";
    a.suitFile=folder+"suit-v1.txt";
    a.loadCheckpoint();
    a.act(Play);
    a.act(Home);
    const auto checkpoint=a.savedRun.encode();
    auto &v=a.hud.wardrobe;
    auto shot=[&](std::string name) {
        a.frame("work/suit-"+name+".png");
        assert(glGetError()==GL_NO_ERROR);
    };
    shot("title");
    a.keydown(SDLK_i);
    assert(v.open && v.preview==0);
    shot("stock");
    a.keydown(SDLK_RIGHT);
    a.keydown(SDLK_RETURN);
    assert(a.world.suitDesign==0 && v.preview==1 && !std::filesystem::exists(a.suitFile));
    a.keydown(SDLK_g);a.keydown(SDLK_v);a.keydown(SDLK_p);a.keydown(SDLK_e);
    assert(v.open && !a.hud.stunt.active() && !a.hud.trial.open && !a.hud.room.active());
    shot("locked");
    a.keydown(SDLK_ESCAPE);
    assert(!v.open);
    for(int stage: {0,4,5,14,15,29,30}) {
        a.log.bestStage=stage;
        a.act(SuitOpen);
        for(int suit=0;suit<4;++suit) {
            a.act(SuitFirst+suit);
            int before=a.world.suitDesign;
            a.act(SuitEquip);
            int expect=stage>=std::array{0,5,15,30}[suit]?suit:before;
            assert(v.preview==suit && a.world.suitDesign==expect && !v.saveError);
            a.world.suitDesign=0;
            a.readSuit();
            assert(a.world.suitDesign==expect);
            if(stage==30) {
                shot(std::to_string(suit));
                a.keydown(SDLK_TAB);
                assert(v.airborne);
                shot("glide-"+std::to_string(suit));
                a.keydown(SDLK_SPACE);
                assert(!v.airborne);
            }
        }
        a.act(SuitBack);
    }
    assert(a.savedRun.encode()==checkpoint);
    a.log.bestStage=5;
    a.readSuit();
    assert(a.world.suitDesign==0);
    for (const char *bad: {"SUIT1 -1","SUIT1 99999999999999","SUIT1 1x","SUIT2 1","SUIT1 2","SUIT1 1 1"}) {
        assert(savefile::write(a.suitFile,bad));
        a.readSuit(); assert(a.world.suitDesign==0);
    }
    a.act(SuitOpen);a.act(SuitFirst+1);
    a.suitFile=folder+"no-dir/file";
    a.act(SuitEquip);
    assert(v.saveError && a.world.suitDesign==0);
    a.suitFile=folder+"suit-v1.txt";
    a.act(SuitEquip);
    assert(!v.saveError && a.world.suitDesign==1);
    a.act(SuitBack);
    a.log.bestStage=30;
    for(auto size: {vec2(720,1280),vec2(630,1400),vec2(800,840),vec2(960,720),vec2(1280,800)}) {
        SDL_SetWindowSize(a.window,int(size.x),int(size.y));
        a.hud.pad.enabled=true;
        const std::string id=std::to_string(int(size.x));
        shot("title-"+id);
        auto tap=[&](Action action) {
            for(int y=10;y<size.y;y+=12)for(int x=12;x<size.x;x+=16) {
                float u=x/size.x,t=y/size.y;
                // Bound the search to the top strip. The first target
                // changes with the aspect ratio and toolbar size.
                if (y>size.y*.14f) assert(false);
                a.hud.draw(a.game,a.world,a.mode,u,t,false,0);
                if (a.hud.hot!=action) continue;
                for(auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
                    SDL_Event e{}; e.type=type;e.tfinger.fingerId=3;e.tfinger.x=u;e.tfinger.y=t;
                    a.touchEvent(e);
                }
                return;
            }
            assert(false);
        };
        tap(SuitOpen);
        assert(v.open);
        a.keydown(SDLK_DOWN);
        for(int n=0;n<18;n++)a.advance(1.f/60);
        shot("card-"+id);
        a.act(SuitPose);
        shot("wing-"+id);
        tap(SuitBack);
        assert(!v.open);
    }
    assert(a.savedRun.encode()==checkpoint);
    // Sample depth at the exact panel borders. The full model must remain
    // inside the viewport, including the outstretched gloves in flight.
    a.keydown(SDLK_i);
    a.act(SuitFirst+3);
    int samples = 0;
    for (auto size : {vec2(1440,810),vec2(720,1280),vec2(630,1400),vec2(800,840),vec2(1002,810)}) {
        SDL_SetWindowSize(a.window,int(size.x),int(size.y));
        a.frame();
        for (int pose=0;pose<2;pose++) {
            for (int k=0;k<8;++k) {
                v.angle = v.target + k * .78539816f;
                a.hud.draw(a.game,a.world,a.mode,0,0,false,0);
                auto f=a.hud.suitViewport;
                int w=f.z,h=f.w;
                assert(w>100 && h>170);
                std::vector<float> z(w*h);
                glReadPixels(f.x,f.y,w,h,GL_DEPTH_COMPONENT,GL_FLOAT,z.data());
                assert(glGetError()==GL_NO_ERROR);
                int painted=0, edge=0;
                for(int y=0;y<h;++y) for(int x=0;x<w;++x) if(z[x+y*w]<.99999f) {
                    painted++;
                    if(x<2 || x>=w-2 || y<2 || y>=h-2) edge++;
                }
                if (painted<500 || edge)
                    std::cerr<<size.x<<" x "<<size.y<<", pose "<<pose<<", turn "<<k
                             <<": painted "<<painted<<", clipped "<<edge<<"\n";
                assert(painted>=500 && !edge);
                samples++;
            }
            a.act(SuitPose);
        }
    }
    // Time presentation separately from PNG encoding and the depth readback
    // above. Fence every frame so this includes the 3D preview's GPU work.
    SDL_SetWindowSize(a.window,1280,720);
    a.act(SuitPose);
    std::array<double,120> ms{};
    for(int i=-12;i<int(ms.size());++i) {
        v.angle=v.target=float(i)*.05235988f;
        const auto start=std::chrono::steady_clock::now();
        a.frame();
        glFinish();
        if(i>=0)
            ms[i]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    }
    std::sort(ms.begin(),ms.end());
    std::cout<<"Offscreen glide preview 1280x720, 120 single frames with glFinish. "
             <<"Median "<<ms[59]<<" ms, p95 "<<ms[113]<<" ms, max "<<ms.back()<<" ms.\n";
    a.act(SuitBack);
    // Deliver via the same settlement and launch paths as a campaign. Simulate
    // the landing tick so this can run independently from the long pilot tape.
    a.log={};
    a.readProfile();
    a.loadCheckpoint();
    a.readSuit();
    assert(a.log.bestStage==0 && a.world.suitDesign==0);
    a.act(ContinueRun);
    auto deliver=[&] {
        assert(a.mode==Mode::Running);
        a.game.started=a.game.won=true;
        a.game.elapsed=a.game.time=a.game.goal()*.874f;
        a.finish();
        assert(!a.hud.saveFailed && !a.bookDirty);
    };
    SDL_SetWindowSize(a.window,1280,720);
    a.hud.pad.enabled=false;
    for(int stage=1; stage<=stages; ++stage) {
        assert(a.game.run.stage==stage);
        deliver();
        const int design=stage==5 ? 1 : stage==15 ? 2 : stage==30 ? 3 : 0;
        assert(v.award==design && a.log.bestStage==stage);
        if(design) {
            a.game.shopTime=4;
            if(stage==stages) {
                a.keydown(SDLK_RETURN);
                for(int n=0;n<24;n++) a.advance(1.f/60.f);
                assert(a.mode==Mode::Finish && !a.entryWipe && v.award==3);
            }
            shot("award-"+std::to_string(stage));
            a.act(Home);
            const auto prior=a.savedRun.encode();
            a.act(SuitOpen);
            assert(v.open);
            a.act(SuitFirst+design);
            a.act(SuitEquip);
            a.act(SuitBack);
            assert(a.world.suitDesign==design);
            a.log={};
            a.world.suitDesign=0;
            a.readProfile();
            a.loadCheckpoint();
            a.readSuit();
            assert(a.log.bestStage==stage && a.world.suitDesign==design && !a.hud.saveFailed);
            assert(a.savedRun.encode()==prior);
            if(stage==stages) break;
            a.act(ContinueRun);
            assert(a.mode==Mode::Shop && !v.award);
        }
        a.act(Depart);
    }
    a.act(Play);
    for(int stage=1; stage<=5; ++stage) {
        deliver();
        assert(!v.award && a.world.suitDesign==3);
        a.act(Depart);
    }
    std::cout<<"PASS 30 settlements, 3 profile reloads, durable suits and no repeat award.\n";
    std::cout<<"PASS "<<samples<<" views, standing and gliding, zero cropped pixels at viewport edges.\n";
    std::cout<<"PASS 28 reward boundaries, legacy import, corrupt preference, save failure, 5 touch layouts, unchanged checkpoint.\n";
}
