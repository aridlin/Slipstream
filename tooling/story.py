"""Generate the portable story edition or build its Linux executable from a local Rookfall 0.24.0 tree."""
from pathlib import Path
import subprocess as sp
import sys
import shlex
import argparse
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--primary', action='store_true', help='use the normal Rookfall saves')
parser.add_argument('--generate-only', action='store_true', help='emit sources for a native build')
parser.add_argument('root', type=Path, help='original Rookfall project')
parser.add_argument('out', type=Path, help='isolated output directory')
args = parser.parse_args()
root, out = args.root.resolve(), args.out.resolve()
if root == out or root/'src' == out:
    parser.error('Choose an output directory separate from the original sources')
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
# Extend only the visitor shader in the generated Rookfall tree.
marker='    if((flags&32)!=0){'
renderer=edit((source/'renderer.hpp').read_text(),marker,r'''    // Aurelia's flat sprite stores RGB555 in the visitor slot. The high
    // bit is reserved for authored colour. Other visitors use indices 1-31.
    if(ink>=128){
      int rgb=((ink-128)<<8)|int(texel.g*255.+.5);
      outColor=vec4(vec3((rgb>>10)&31,(rgb>>5)&31,rgb&31)/31.,1.);
      return;
    }
'''+marker)
(out/'renderer.hpp').write_text(renderer)

app = (source / 'app.cpp').read_text()
app = edit(app, 'static void invoke(int id,bool dance=false){', r'''
static constexpr int titleSlipstream=titleFocusCount;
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

# Freeze simulation, score, menus and ordinary cue playback for the vignette.
# The win is checkpointed exactly as before. Reloading it always resumes the
# normal victory screen rather than repeatedly running the transition.
app = edit(app, 'static float channelGain(VolumeChannel channel){return ',
           '''static bool storyLaunch=false,blackSunActive=false,storyPreview=false;
static std::atomic<float> storyGain{1.f};
static float channelGain(VolumeChannel channel){return storyGain.load(std::memory_order_relaxed)*''')
app = edit(app, ' bool playing=(screen==Screen::WhiteOffer',
           ' bool playing=blackSunActive||(screen==Screen::WhiteOffer')
app = edit(app, '#include "debug_console.hpp"', '#include "black_sun.hpp"\n#include "debug_console.hpp"')
app = edit(app, 'static void render(){', '''#include "black_sun_art.hpp"
static void render(){
 if(blackSunActive){blackSun::paint();return;}''')
app = edit(app, ' if(debugConsoleOpen||tickTrailer(dt))return;', '''
 if(blackSunActive){blackSun::tick(dt);return;}
 if(debugConsoleOpen||tickTrailer(dt))return;''')
app = edit(app, '  if(g.mode==7){\n   if(inIncident())finishIncident(true);', '''
  if(g.mode==7){
   const bool crossover=blackSun::eligible(sandboxRun,coopActive,inIncident(),runWon,court.floor,runFinalFloor);
   if(inIncident())finishIncident(true);''')
app = edit(app, '   show(Screen::Victory,1);\n   victoryFanfarePending=true;', '''
   if(crossover)blackSun::begin(false);
   show(Screen::Victory,1);
   victoryFanfarePending=true;''')
app = edit(app,'static void inputKey(int k,bool down,bool repeat){','''static void inputKey(int k,bool down,bool repeat){
 if(blackSunActive){
  if(k>=0&&k<4)keys[k]=down;
  if(down&&!repeat&&(k==4||k==5))blackSun::advance(k==5);
  return;
 }''')
app = edit(app,' if(finger&&debugTouchInput(phase,p))return;', '''
 if(blackSunActive){blackSun::pointerInput(phase,p);return;}
 if(finger&&debugTouchInput(phase,p))return;''')
# Reuse the shopkeeper's world-space quote, including the tail and type.
counter = (source/'counter_ui.hpp').read_text()
start=counter.index('static void counterTalk(')
block=counter.index(' sign.draw([&]{',start)
end=counter.index('\n}',block)
draw=counter[block:end]
draw=draw.replace('if(!rows[1].empty())fitLabel(9,14,width-18,rows[1].c_str(),counterQuoteScale,black);',
                  'for(size_t row=1;row<rows.size();++row)if(!rows[row].empty())fitLabel(9,5+9*row,width-18,rows[row].c_str(),counterQuoteScale,black);')
counter=counter[:start]+'''template<class Rows> static void worldQuote(const CounterRoomCamera& camera,const CounterBillboard& sign,vec3 anchor,float width,float height,const Rows& rows){
'''+draw+'\n}\n'+counter[start:block]+' worldQuote(camera,sign,anchor,width,height,rows);'+counter[end:]
(out/'counter_ui.hpp').write_text(counter)
debug = (source/'debug_console.hpp').read_text()
debug = debug.replace('UNLOCKS DEFEAT   /   UNLOCKS WIN','AURELIA    UNLOCKS DEFEAT    UNLOCKS WIN')
debug = edit(debug, ' const std::string_view command(debugInput);', '''
 std::string_view command(debugInput);
 while(!command.empty()&&command.front()==' ')command.remove_prefix(1);
 while(!command.empty()&&command.back()==' ')command.remove_suffix(1);
 if(command=="aurelia"||command=="floor 30"){
  if(trailerTake||irisDuration>0||brassPartyAge>=0||onlineMatch()||coopActive||
     (screen!=Screen::Title&&screen!=Screen::Play&&screen!=Screen::Paused)){
   debugStatus="USE AURELIA IN SOLO PLAY OR AT TITLE";return;
  }
  debugConsoleOpen=false;debugStatus="TYPE HELP FOR COMMANDS";
  blackSun::begin(true);return;
 }''')
debug = edit(debug, 'static bool sandboxChordKey(char letter,bool down,bool repeat){',
             '''static bool sandboxChordKey(char letter,bool down,bool repeat){
 if(blackSunActive)return false;''')
(out/'debug_console.hpp').write_text(debug)
android = (source/'android.hpp').read_text()
android = edit(android,'if(debugConsoleOpen)sandboxChordKey(27,true,false);else if(screen==Screen::Title)requestQuit();',
               'if(blackSunActive)blackSun::advance(true);else if(debugConsoleOpen)sandboxChordKey(27,true,false);else if(screen==Screen::Title)requestQuit();')
android = edit(android,'  int key=AKeyEvent_getKeyCode(e);', '''  int key=AKeyEvent_getKeyCode(e);
  if(blackSunActive){
   int dir=key==AKEYCODE_W||key==AKEYCODE_DPAD_UP?2:key==AKEYCODE_S||key==AKEYCODE_DPAD_DOWN?3:
           key==AKEYCODE_A||key==AKEYCODE_DPAD_LEFT?0:key==AKEYCODE_D||key==AKEYCODE_DPAD_RIGHT?1:-1;
   if(dir>=0)platformGameKey(dir,AKeyEvent_getAction(e)==AKEY_EVENT_ACTION_DOWN,AKeyEvent_getRepeatCount(e)!=0);
   if(AKeyEvent_getAction(e)==AKEY_EVENT_ACTION_DOWN&&AKeyEvent_getRepeatCount(e)==0){
    if(key==AKEYCODE_ESCAPE)blackSun::advance(true);
    else if(key==AKEYCODE_ENTER||key==AKEYCODE_SPACE||key==AKEYCODE_NUMPAD_ENTER)blackSun::advance(false);
   }
   return 1;
  }''')
android = edit(android,'void android_main(android_app* app){','''extern "C" bool storyFlight(android_app*,bool,bool);
void android_main(android_app* app){''')
android = edit(android,'  bool presented=runFrame(elapsed);last=now;', '''
  bool presented=runFrame(elapsed);last=now;
  if(storyLaunch){
   bool accepted=storyFlight(app,blackSunActive,storyPreview);
   if(accepted){
    checkpoint(true);
    if(sandboxRun)leaveSandbox();
    show(Screen::Title,1);
   }else saveError=true;
   blackSun::reset();
  }''')
# Preserve the room and player but invalidate geometry owned by a lost
# graphics context. Cancel an interrupted drag along with ordinary input.
android = edit(android,' initGame();eglSwapInterval(display,1);return true;', ''' // The passage grid survives Home, but its wall and floor buffers
 // belong to the previous EGL context. Rebuild them on the next frame.
 blackSun::passage::baked=false;
 initGame();eglSwapInterval(display,1);return true;''')
android = edit(android,'static void mobilePause(){','static void mobilePause(){\n if(blackSunActive)blackSun::pointerInput(3,{});')
patch(' webContextLost=true;\n clearInput();pauseRun();',' webContextLost=true;\n if(blackSunActive)blackSun::pointerInput(3,{});\n clearInput();pauseRun();')
patch(' initGame();\n webContextLost=false;', ' blackSun::passage::baked=false;\n initGame();\n webContextLost=false;')
# The two dialogue voices follow master/effects, independently of the
# passage's fade. Keep streaming on the normal native output device.
for header in ('dialogue.hpp','dialogue_mix.hpp','dialogue_pcm.hpp'):
    shutil.copyfile(Path(__file__).parent.parent/'src'/header,out/header)
patch(' mixGameAudio(dst,frames,audioSampleRate);',''' mixGameAudio(dst,frames,audioSampleRate);
 blackSun::mixSpeech(dst,frames,audioSampleRate);''')
patch('static void setSoundtrack(int track,bool playing){\n requestMusic(track,playing);', '''static void wakeDialogue(){
 openAudio();
 audioUntil=std::max(audioUntil,SDL_GetTicks64()+800);
 wakeDevice();
}
static void setSoundtrack(int track,bool playing){
 requestMusic(track,playing);''')
android=edit(android,' mixGameAudio(out,count,AAudioStream_getSampleRate(device));',''' mixGameAudio(out,count,AAudioStream_getSampleRate(device));
 blackSun::mixSpeech(out,count,AAudioStream_getSampleRate(device));''')
android=edit(android,'void audioWake(){if(sound&&screen==Screen::Play)openAudio();}', '''static void wakeDialogue(){
 openAudio();
 audioUntil=std::chrono::steady_clock::now()+std::chrono::milliseconds(800);
}
void audioWake(){if(sound&&screen==Screen::Play)openAudio();}''')
(out/'android.hpp').write_text(android)
for path in (Path(__file__).parent/'rookfall').glob('*.hpp'):
    shutil.copyfile(path, out/path.name)

patch(' runFrame(elapsed);}prev=now;return true;', r''' runFrame(elapsed);
 if(storyLaunch){
  if(screen==Screen::Play&&!sandboxRun)checkpoint(true);
  EM_ASM({
    const script=document.querySelector('script[src$="rook-runtime.js"]');
    const target=new URL("slipstream/index.html",script ? script.src : window.location.href);
    target.searchParams.set("story","1");
    target.searchParams.set("return",window.location.pathname);
    if($0)target.searchParams.set("black-sun","1");
    else target.searchParams.set("menu","1");
    if($1)target.searchParams.set("preview","1");
    window.location.assign(target.href);
  },int(blackSunActive),int(storyPreview));
  blackSun::reset();
  return false;
 }
 }prev=now;return true;''')
patch('int main(int argc,char** argv){', r'''
#include "story_launch.hpp"
int main(int argc,char** argv){
 const bool directPreview=argc==2 && !strcmp(argv[1],"--preview-ending");
 const bool verifyMenu=argc==2 && !strcmp(argv[1],"--verify-menu");
 const bool verifyEnding=argc==2 && !strcmp(argv[1],"--verify-handoff");
 const bool verifyArt=argc==2 && !strcmp(argv[1],"--verify-aurelia");
 const bool verifyStory=verifyMenu||verifyEnding||verifyArt;
 if(verifyStory){
#ifndef _WIN32
    SDL_setenv("SDL_VIDEODRIVER","offscreen",1);
    SDL_setenv("SDL_VIDEO_DRIVER","offscreen",1);
#endif
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    SDL_setenv("SDL_AUDIO_DRIVER","dummy",1);
 }
''')
if not args.primary:
    patch('SDL_GetPrefPath("aridlin","rookfall")','SDL_GetPrefPath("aridlin","rookfall-story")')
patch(' loadDesktopPrefs();',' if(!verifyStory)loadDesktopPrefs();')
patch(' Uint32 flags=SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI;', '''
 if(verifyStory){windowed.w=1440;windowed.h=810;}
 Uint32 flags=SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI;
 if(verifyStory)flags|=SDL_WINDOW_HIDDEN;''')
patch('\n setDesktopMode(win,borderless,windowed);','\n if(!verifyStory)setDesktopMode(win,borderless,windowed);')
patch(' setWindowIcon(win);',r'''
 setWindowIcon(win);
 if(directPreview){
    int status=previewBlackSun(win);
    if(status!=rookfallMenu){SDL_Quit();return status;}
    returnFromFlight();
 }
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
    if(storyLaunch || blackSunActive)return 12;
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

 if(verifyArt||verifyEnding){
    balance::excludedSession=true;
    int w,h;SDL_GL_GetDrawableSize(win,&w,&h);
    initGame();
    resizeGame(w,h);
    show(Screen::Title,1);
    const int status=verifyBlackSun(verifyArt,w,h);
    if(status||verifyArt){SDL_Quit();return status;}
    int result=verifyFlightReturn(win);
    SDL_Quit();return result;
 }
''')
patch(' loadSaveProfile();initGame();loadSlot();',
      ' loadSaveProfile();if(!directPreview)initGame();loadSlot();')
patch(' bool running=true,suspended=false;', ' int result=0;\n bool running=true,suspended=false;')
patch('  wait=eventWait(presented);', r'''  if(storyLaunch){
   balance::close("suspend");balance::pump();
   checkpoint(true);
   int status=enterFlight(false);
   if(status!=rookfallMenu){result=status;break;}
   returnFromFlight();
   fingers.clear();hasPrimaryFinger=false;cancelSandboxChord();
   for(auto& pad:gamepads)if(pad){SDL_GameControllerClose(pad);pad=nullptr;}
   if(controllerAvailable)for(int device=0;device<SDL_NumJoysticks();++device)connectPad(device);
   wait=0;interval=presentInterval();
   last=nextPresent=SDL_GetPerformanceCounter();
   continue;
  }
  wait=eventWait(presented);''')
patch(' nativeServicesShutdown();SDL_Quit();return 0;',
      ' nativeServicesShutdown();SDL_Quit();return result;')
# The combined executable ships the flight recordings in addition to the
# Rookfall assets. Keep separate launchers independent of the flight binary.
patch('printLaunchInfo(thirdPartyNotices);', '''printLaunchInfo(thirdPartyNotices);
#ifdef ROOK_BUNDLED
 extern const char* slipstreamAudioCredits();
 printLaunchInfo(slipstreamAudioCredits());
#endif
 ''')
(out / 'platform.hpp').write_text(platform)
(out / 'app.cpp').write_text(app)
for name,target in [('embed-soundtrack.py','soundtrack.S'),('embed-notices.py','third_party_notices.hpp')]:
    sp.run([sys.executable,'-B',str(root/'tools'/name),str(out/target)],check=True)
if args.generate_only:
    sys.exit(0)
libs=shlex.split(sp.check_output(['pkg-config','--cflags','--libs','sdl2','glesv2','opusfile','opus'],text=True))
sp.run(['c++','-std=c++17','-Os','-s','-DNDEBUG','-DROOK_EMBED_NOTICES','-ffunction-sections',
        '-fdata-sections','-Wl,--gc-sections','-I'+str(out),'-I'+str(root/'include'),'-I'+str(source),
        str(out/'app.cpp'),str(out/'soundtrack.S'),*libs,'-pthread','-lm','-o',str(out/'Rookfall')],check=True)
