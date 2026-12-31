"""Build the separate Linux story edition from a local Rookfall 0.24.0 tree."""
from pathlib import Path
import subprocess as sp
import sys
import shlex

root = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
source = root / 'src'
platform = (source / 'platform.hpp').read_text()
def edit(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected Rookfall source at {old}')
    return text.replace(old, new)


def patch(old, new):
    global platform
    platform = edit(platform, old, new)


# Only the generated translation unit and its adjacent headers change.
# The active profile already records non-sandbox, solo campaign victories.
app = (source / 'app.cpp').read_text()
app = edit(app, 'static void invoke(int id,bool dance=false){', r'''
static constexpr int titleSlipstream=titleFocusCount;
static bool storyLaunch=false;
static bool flightUnlocked(){return profile.lifetime.victories>0;}
static void invoke(int id,bool dance=false){''')
app = edit(app, '  if(id==titleRoster){openRoster();break;}', r'''  if(id==titleSlipstream){
   if(flightUnlocked())storyLaunch=true;
   break;
  }
  if(id==titleRoster){openRoster();break;}''')
app = edit(app, 'screen==Screen::Title?titleFocusCount:',
           'screen==Screen::Title?titleFocusCount+int(flightUnlocked()):')

# Reuse cover keys, including press feedback, keyboard focus and hit boxes.
title = (source / 'title_menu.hpp').read_text()
title = edit(title, ' if(play){', r''' if(id==titleSlipstream){
  const float mark=hot||down?2:spot;
  const float cx=x+w*.5f;
  label(cx-labelWidth(text,1.14f)*.5f,cy-4.3f,text,1.14f,ink);
  // Swept wings and three staggered speed lines in the cover's spot ink.
  const float tip=x+w-8+(hot?engage:0);
  panel({tip-16,cy-1.3f},{tip-5,cy-1.3f},{tip,cy},{tip-16,cy+1.3f},mark);
  for(float side:{-1.f,1.f}){
   panel({tip-7,cy},{tip-13,cy+side*7},{tip-10,cy+side*7},{tip-3,cy},mark);
   panel({tip-17,cy},{tip-19,cy+side*3},{tip-17,cy+side*3},{tip-13,cy},mark);
  }
  for(int i=0;i<3;i++)box(x+7,cy-4+3*i,18-5*i,1.6f,mark);
 }else if(play){''')
title = edit(title, 'static void actions(float x,float y,float w){', r'''static void actions(float x,float y,float w){
 // Narrow layouts fit the new key by reducing row height instead of
 // removing controls or cropping the artwork.
 const bool flight=flightUnlocked();
 const float fit=flight&&uw<310?.8f:1.f;
 auto row=[&](float offset){return y+11+fit*(offset-11);};''')
start = title.index('static void actions(')
end = title.index('static void title()', start)
keys = title[start:end]
keys = edit(keys, ' key(2,x,y+77,third,26,"SETTINGS");', r''' if(flight){
  key(titleSlipstream,x,row(77),w,23*fit,"SLIPSTREAM");
  y+=27*fit;
 }
 key(2,x,y+77,third,26,"SETTINGS");''')
for offset in (41, 77, 107, 145):
    keys = keys.replace(f'y+{offset}', f'row({offset})')
for height in (26, 32):
    keys = keys.replace(f',{height},', f',{height}*fit,')
title = title[:start] + keys + title[end:]
title = edit(title, 'wide?(uh-267)*.5f+83:uh-173;',
             'wide?(uh-267)*.5f+(flightUnlocked()?75:83):uh-173;')
(out / 'title_menu.hpp').write_text(title)

patch('int main(int argc,char** argv){', r'''
#include <unistd.h>
// The story unlock will supply this signal. The normal campaign and
// first victory never set it. Both previews are explicitly requested.
static bool storyEndingReady(bool signal, bool solo, bool victory, float clock) {
    return signal && solo && victory && clock >= victoryResultsAt;
}
static void storyWipe(SDL_Window *window,float amount){
    int w,h;
    SDL_GL_GetDrawableSize(window,&w,&h);
    glEnable(GL_SCISSOR_TEST);
    glClearColor(.055f,.055f,.055f,1);
    for(int i=0;i<32;++i){
        float t=std::clamp(amount*1.35f-.35f*((i*13)%32)/31.f,0.f,1.f);
        int width=std::lround(w*t*t*(3-2*t));
        glScissor(i%2?w-width:0,i*h/32,width,(i+1)*h/32-i*h/32);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
}
static int enterFlight(bool check){
    const auto path=std::filesystem::read_symlink("/proc/self/exe").parent_path()/"Slipstream";
    if(check) execl(path.c_str(),"Slipstream","--verify","story",(char*)nullptr);
    else execl(path.c_str(),"Slipstream","--from-rookfall",(char*)nullptr);
    perror("Cannot start Slipstream alongside Rookfall");
    return 1;
}
int main(int argc,char** argv){
 const bool verifyMenu=argc==2 && !strcmp(argv[1],"--verify-menu");
 const bool verifyEnding=argc==2 && !strcmp(argv[1],"--verify-handoff");
 const bool previewEnding=verifyEnding || (argc==2 && !strcmp(argv[1],"--preview-ending"));
 const bool storySignal=argc==2 && !strcmp(argv[1],"--story-ready");
 bool handoff=false;
 if(verifyMenu||verifyEnding){
    SDL_setenv("SDL_VIDEODRIVER","offscreen",1);
    SDL_setenv("SDL_VIDEO_DRIVER","offscreen",1);
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    SDL_setenv("SDL_AUDIO_DRIVER","dummy",1);
    if(storyEndingReady(false,true,true,60) || storyEndingReady(true,false,true,60) ||
       storyEndingReady(true,true,false,60) || storyEndingReady(true,true,true,0)) return 3;
 }
''')
patch('SDL_GetPrefPath("aridlin","rookfall")','SDL_GetPrefPath("aridlin","rookfall-story")')
patch(' loadDesktopPrefs();',' if(!verifyMenu&&!verifyEnding)loadDesktopPrefs();')
patch(' setWindowIcon(win);',r'''
 setWindowIcon(win);
 if(verifyMenu){
    // Exercise the real render list and both activation paths, without
    // opening the user's save, creating an account or starting Slipstream.
    balance::excludedSession=true;
    initGame();
    resizeGame(960,540);
    show(Screen::Title,1);
    auto key=[](){for(auto b:buttons)if(b.id==titleSlipstream)return b;return Button{0,0,0,0,-1};};
    render();
    if(key().id>=0 || flightUnlocked())return 10;
    recordRunResult(RunResult::Defeat);
    render();
    invoke(titleSlipstream);
    if(key().id>=0 || storyLaunch)return 11;
    recordRunResult(RunResult::Victory);
    if(storyLaunch || storyEndingReady(false,true,true,60))return 12;
    const auto saved=encodeProfile(profile,{});
    profile={};
    decodeProfile(saved,profile,savedRun);
    if(!flightUnlocked())return 13;
    for(int width:{960,540,300}){
        resizeGame(width,540);
        show(Screen::Title,1);
        render();
        auto b=key();
        if(b.id<0 || b.x<0 || b.y<0 || b.x+b.w>uw || b.y+b.h>uh)return 14;
        for(auto other:buttons){
            if(other.id==b.id)continue;
            if(other.x<b.x+b.w && b.x<other.x+other.w &&
               other.y<b.y+b.h && b.y<other.y+other.h)return 15;
        }
        inputKey(3,true,false);
        if(focused!=b.id)return 16;
        inputKey(4,true,false);
        if(storyLaunch)return 17;
        inputKey(4,false,false);
        if(!storyLaunch)return 18;
        storyLaunch=false;
        float px=(b.x+.5f*b.w)/uw,py=(b.y+.5f*b.h)/uh;
        pointer(0,px,py,false);pointer(2,0,0,false);
        if(storyLaunch)return 19;
        pointer(0,px,py,false);pointer(2,px,py,false);
        if(!storyLaunch || glGetError()!=GL_NO_ERROR)return 20;
        storyLaunch=false;
    }
    profile={};
    render();
    if(key().id>=0)return 21;
    puts("Rookfall story menu passed: locked, victory, profile reload, keyboard and mouse at three aspect ratios");
    SDL_Quit();return 0;
 }
 if(previewEnding){
    // Run the real victory renderer without opening saves or network services.
    balance::excludedSession=true;
    int w,h;SDL_GL_GetDrawableSize(win,&w,&h);
    initGame();
    resizeGame(w,h);
    screen=Screen::Victory;
    for(int step=0; step<=186; step+=verifyEnding?6:1){
        SDL_Event event;
        while(SDL_PollEvent(&event))
            if(event.type==SDL_QUIT || (event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE)){
                SDL_Quit();return 0;
            }
        screenAge=endingDuration()+step/60.f;
        render();
        float t=(victoryClock()-victoryResultsAt)/.45f;
        if(t>0) storyWipe(win,t);
        SDL_GL_SwapWindow(win);
        if(!verifyEnding) SDL_Delay(16);
    }
    if(!storyEndingReady(true,true,screen==Screen::Victory,victoryClock())) return 4;
    SDL_Quit();
    return enterFlight(verifyEnding);
 }
''')
patch('  bool presented=runFrame(elapsed);last=now;',r'''
  bool presented=runFrame(elapsed);last=now;
  const float storyTime=accessibilityMode?screenAge:victoryClock();
  if(storyLaunch){handoff=true;running=false;}
  else if(storyEndingReady(storySignal,!coopActive && !sandboxRun,screen==Screen::Victory,storyTime)){
     float t=(storyTime-victoryResultsAt)/.45f;
     storyWipe(win,t);presented=true;renderRequested=true;
     if(t>=1.f){handoff=true;running=false;}
  }
''')
patch(' nativeServicesShutdown();SDL_Quit();return 0;',
      ' nativeServicesShutdown();SDL_Quit();return handoff?enterFlight(false):0;')
(out / 'platform.hpp').write_text(platform)
(out / 'app.cpp').write_text(app)
for name,target in [('embed-soundtrack.py','soundtrack.S'),('embed-notices.py','third_party_notices.hpp')]:
    sp.run([sys.executable,'-B',str(root/'tools'/name),str(out/target)],check=True)
libs=shlex.split(sp.check_output(['pkg-config','--cflags','--libs','sdl2','glesv2','opusfile','opus'],text=True))
sp.run(['c++','-std=c++17','-Os','-s','-DNDEBUG','-DROOK_EMBED_NOTICES','-ffunction-sections',
        '-fdata-sections','-Wl,--gc-sections','-I'+str(root/'include'),'-I'+str(source),'-I'+str(out),
        str(out/'app.cpp'),str(out/'soundtrack.S'),*libs,'-pthread','-lm','-o',str(out/'Rookfall')],check=True)
