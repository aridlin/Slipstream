static std::string raceTime(int ticks) {
    const int ms=(ticks*1000+72)/144;
    return two(ms/60000)+":"+two(ms/1000%60)+"."+std::to_string(1000+ms%1000).substr(1);
}
static std::string raceDelta(int ticks) {
    return (ticks>0?"+":ticks<0?"-":"")+raceTime(abs(ticks)).substr(abs(ticks)>=8640?0:3);
}
void HUD::trialMenu(const Game &g,const Theme &p) {
    const auto &v=trial;
    using T=TrialCourse;
    const auto &d=v.course;
    auto ink=p.ink, paper=p.paper, light=legibleAccent(p), rev=accentText(p);
    const float x=width*.5f-304, y=v.active?121:34;
    auto tab=[&](Action id,float a,float b,float w,float h,const std::string &name,int pt,bool selected=false) {
        bool over=button(id,{x+a,y+b,w,h});
        rect(x+a,y+b,w,h,selected||over?p.accent:paper);
        center(x+a+w*.5f,y+b+h*.5f+.34f*pt,name,pt,selected||over?rev:ink);
    };
    rect(0,-extra,width,810+2*extra,ink,.5f);
    rect(x-15,y-14,638,v.active?595:766,ink);
    rect(x-15,y-14,638,6,p.accent);
    text(x+6,y+34,"GHOST RACE",38,paper,true);
    auto seed=std::to_string(10000+d[T::Seed]).substr(1);
    text(x+348,y+30,"FLIGHT "+two(d[T::Flight]+1)+"    SEED "+seed,17,light);
    rect(x,y+53,608,2,paper,.4f);
    if(v.numberPad) {
        seedPad(p,x+4,y,75,v.entered,v.digits);
        return;
    }
    if(v.active) {
        const auto title=!v.result?"PAUSED":g.won? (v.rivalTicks && v.ticks<v.rivalTicks?"GHOST BEATEN":"FINISH"):
            g.dead?"FLIGHT LOST":"TIME LIMIT";
        text(x+5,y+121,title,57,light,true);
        text(x+211,y+166,"FLIGHT TIME",17,paper);
        text(x+434,y+166,"PEAK STYLE",17,paper);
        auto result=[&](float a,std::string name,int ticks,int score,unsigned color) {
            text(x+5,y+a,name,23,color);
            text(x+212,y+a,raceTime(ticks),24,color);
            text(x+436,y+a,std::to_string(score),24,color);
        };
        result(209,"YOU",v.ticks,v.peak,paper);
        if(v.rivalTicks) {
            result(250,"GHOST",v.rivalTicks,v.rivalPeak,light);
            if(g.won) {
                int pts=v.peak-v.rivalPeak;
                rect(x+1,y+269,605,2,paper,.38f);
                text(x+214,y+302,raceDelta(v.ticks-v.rivalTicks),20,paper);
                text(x+436,y+302,(pts>0?"+":"")+std::to_string(pts),20,paper);
            }
        } else if(v.result && g.won) text(x+5,y+252,"COPY YOUR RUN TO CHALLENGE A FRIEND",18,light);
        else text(x+6,y+254,"DECK  "+two(g.last+1)+"  /  "+two(int(g.fleet.size())),20,light);
        center(x+304,y+342,v.message.empty() && v.best?"SAVED AS LAST RACE":v.message,18,light);
        if(v.result && g.won) {
            tab(TrialCopy,0,368,v.files?183:299,55,"COPY RUN",19);
            if(v.files) tab(TrialSave,193,368,177,55,"SAVE .SLIP",19);
            tab(TrialRematch,v.files?380:309,368,v.files?228:299,55,"RACE YOUR RUN",19);
        } else if(!v.result) tab(Play,0,368,608,55,"RESUME",23,true);
        if(reel.available) tab(ReelOpen,0,435,608,53,"REPLAY",21);
        tab(TrialBack,0,501,220,59,"SETUP",21);
        tab(TrialLaunch,230,501,378,59,pad.enabled?"RETRY":controller.active?"RETRY   [X]":"RETRY   [R]",24,true);
        return;
    }
    const char *names[]{"FLIGHT","SEED","ROUTE","DIFFICULTY","PRIMARY","RIG"};
    const char *gear[]{"NONE","SLIP COIL","DEADEYE","FLYWHEEL"};
    std::string values[]{two(d[T::Flight]+1)+" / 30",seed,labels[d[T::Route]],FlightRules::names[d.preset()],
        d.quiet()?"RPG ONLY":d[T::Flight]<2 && !d[T::Weapon]?"FREE HANDS":gunName(Riveter+d[T::Weapon]),gear[d[T::Rig]]};
    for(int j=0;j<T::Count;j++) {
        const float row=72.f+j*64;
        if(v.row==j) rect(x,y+row+8,6,37,p.accent);
        unsigned color=v.row==j?light:paper;
        text(x+17,y+row+33,names[j],19,color);
        if(j==T::Seed) tab(TrialRoll,101,row+5,119,42,"RANDOM",17);
        if(!v.locked(j)) {
            const Action change=Action(TrialMinus+2*j+1);
            tab(Action(TrialMinus+2*j),235,row,53,52,"<",26);
            tab(change,555,row,53,52,">",26);
            if(button(j==T::Seed?PlanSeedInput:change,{x+288,y+row,267,52})) rect(x+289,y+row,263,52,p.accent,.18f);
        }
        center(x+421,y+row+33,values[j],20,color);
    }
    rect(x,y+462,608,2,paper,.36f);
    if (v.rivalTicks) {
        text(x+6,y+500,"GHOST",19,light);
        text(x+104,y+500,raceTime(v.rivalTicks),22,paper);
        text(x+280,y+500,"STYLE "+std::to_string(v.rivalPeak),18,paper);
        tab(TrialWatch,457,473,151,42,"WATCH",18);
    } else center(x+304,y+500,"ONE TAKE    /    3 MIN LIMIT    /    UNRANKED",17,paper);
    if (v.files && v.rivalTicks) {
        tab(TrialCopy,0,533,138,53,"COPY RUN",17);
        tab(TrialSave,148,533,145,53,"SAVE .SLIP",17);
        tab(TrialRead,303,533,147,53,"PASTE CODE",17);
        tab(TrialMine,460,533,148,53,"LAST RACE",17);
    } else {
        tab(TrialCopy,0,533,195,53,v.rivalTicks?"COPY RUN":"COPY COURSE",18);
        tab(TrialRead,205,533,198,53,"PASTE CODE",18);
        tab(TrialMine,413,533,195,53,"LAST RACE",18);
    }
    center(x+304,y+627,v.message.empty()?(pad.enabled?"TAP TO CHANGE":controller.active?"D-PAD  CHANGE    X  WATCH    Y  LAST    START  RACE":"ARROWS  CHANGE    V  PASTE    ENTER  RACE"):v.message,17,light);
    tab(TrialBack,0,660,187,63,v.checking?"CANCEL":"BACK",21);
    if(!v.checking) tab(TrialLaunch,197,660,411,63,v.rivalTicks?"RACE GHOST  >":"SET A TIME  >",24,true);
}
