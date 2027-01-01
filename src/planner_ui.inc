void HUD::seedPad(const Theme &p,float x,float y,float h,int entered,int digits) {
    const auto ink=p.ink, paper=p.paper, hotInk=accentText(p);
    const auto legible=legibleAccent(p);
    auto tab = [&](Action a, float dx, float dy, float w, float ht, const std::string &name,
                   bool selected, int pt) {
        const bool over = button(a, {x+dx,y+dy,w,ht});
        const bool mark = selected || over;
        rect(x+dx,y+dy,w,ht,mark ? p.accent : paper);
        center(x+dx+w*.5f,y+dy+ht*.5f+pt*.34f,name,pt,mark ? hotInk : ink);
    };
    center(x+300,y+111,"COURSE SEED",25,paper);
    std::string number = std::to_string(10000+entered).substr(5-digits);
    number.append(4-digits, '-');
    for (int i=0; i<4; ++i)
        center(x+183+78*i,y+176,std::string(1,number[i]),53,i < digits ? legible : paper);
    const float row = h + 18;
    for (int i=0; i<10; ++i)
        tab(Action(PlanDigit0+i),i ? (i-1)%3*202 : 202,212+(i ? (i-1)/3 : 3)*row,194,row-8,
            std::to_string(i),false,34);
    tab(PlanErase,0,212+3*row,194,row-8,"DELETE",false,20);
    tab(PlanAccept,404,212+3*row,194,row-8,"OK",true,24);
    tab(PlanBack,0,197+h*6,600,64,"CANCEL",false,20);
}
// The right edge of Endless is its own tap target. Keep the centre of
// the original launch button as a direct path to the standard route.
void HUD::setupButton(const Renderer &r, float x, float y, float w, float h) {
    auto &p = r.theme();
    bool over = button(EditEndless, {x,y,w,h});
    auto ink = over ? accentText(p) : p.paper;
    rect(x,y,w,h,over ? p.accent : p.ink);
    for (int j = -1; j <= 1; ++j) {
        float mid = y + .5f * h + 8 * j;
        rect(x+w*.5f-12,mid-1,24,2,ink);
        rect(x+w*.5f+(j ? -8 : 3),mid-3,5,6,ink);
    }
}

void HUD::planMenu(const Renderer &r) {
    using P = EndlessPlan;
    const auto &p = r.theme();
    auto &ui = planner;
    const auto &d = ui.draft;
    const auto ink = p.ink, paper = p.paper, hotInk = accentText(p);
    const auto legible = legibleAccent(p);
    float x = width/2 - 300;
    const float h = min(90.f, 68.f + .14f * extra), y = 405 - 133 - h*3;
    auto tab = [&](Action a, float dx, float dy, float w, float ht, const std::string &name,
                   bool selected, int pt) {
        const bool over = button(a, {x+dx,y+dy,w,ht});
        const bool mark = selected || over;
        rect(x+dx,y+dy,w,ht,mark ? p.accent : paper);
        center(x+dx+w*.5f,y+dy+ht*.5f+pt*.34f,name,pt,mark ? hotInk : ink);
    };
    rect(0,-extra,width,810+2*extra,ink,.55f);
    rect(x-16,y-16,632,h*6+298,ink);
    rect(x,y,9,55,p.accent);
    text(x+24,y+47,"ENDLESS",55,paper,true);
    text(x+338,y+23,"CUSTOM FLIGHT",21,legible);
    text(x+338,y+49,"UNRANKED",17,paper);
    if (ui.numberPad) {
        seedPad(p,x,y,h,ui.entered,ui.digits);
        return;
    }
    tab(PlanCourse,0,74,295,54,"01   COURSE",ui.tab == 0,21);
    tab(PlanPilot,305,74,295,54,"02   PILOT",ui.tab == 1,21);
    constexpr const char *names[] = {"SEED","SKY","TURNS","GAPS","AIRCRAFT MOTION","SUPPLIES",
                                     "DIFFICULTY","STARTING GUN","RIG","ENEMY WAVES","REWINDS","CAMERA"};
    auto name = [&](P::Field f) -> std::string {
        int i = d[f];
        constexpr const char *sky[] = {"CHANGING","FAST CYCLE","CLEAR","VALLEY","NIGHT","STORM","WARZONE","SUNRISE"};
        constexpr const char *turns[] = {"CLASSIC","GENTLE","SLALOM","SWEEPING"};
        constexpr const char *gaps[] = {"CLASSIC","SHORT","LONG"};
        constexpr const char *motion[] = {"CLASSIC","STEADY","ROUGH"};
        constexpr const char *rules[] = {"PROFILE","ASSIST","STANDARD","EXPERT","PEACEFUL"};
        constexpr const char *gear[] = {"NONE","SLIP COIL","DEADEYE","FLYWHEEL"};
        constexpr const char *waves[] = {"BUILD UP","LIGHT","LATE GAME","OFF"};
        constexpr const char *view[] = {"STANDARD","CLEAN / FIRST","CLEAN / CHASE"};
        bool locked = ui.locked(f, settings.rules);
        switch (f) {
        case P::Seed: return d.seedLabel();
        case P::Sky: return sky[i];
        case P::Turns: return turns[i];
        case P::Gaps: return gaps[i];
        case P::Motion: return motion[i];
        case P::Supplies: return d.supplyInterval() ? "EVERY "+std::to_string(d.supplyInterval())+" DECKS" : "OFF";
        case P::Difficulty: return i ? rules[i] : std::string("USE ") + FlightRules::names[settings.currentPreset()];
        case P::Weapon: return locked ? "RPG ONLY" : gunName(Riveter+i);
        case P::Rig: return locked ? "NONE" : gear[i];
        case P::Waves: return locked ? "OFF" : waves[i];
        case P::Rewinds: return locked || d.unlimited() ? "INFINITE" : d.lives() ? std::to_string(d.lives()) : "OFF";
        case P::View: return view[i];
        default: return "";
        }
    };
    for (int j = 0; j < P::pageSize; ++j) {
        auto f = P::Field(ui.tab * P::pageSize+j);
        float yy = 141+j*h, mid = y+yy+(h-7)*.5f;
        const bool locked=ui.locked(f,settings.rules);
        if (j==ui.row) rect(x,mid-14,6,28,p.accent);
        text(x+16,mid+7,names[f],20,j == ui.row ? legible : paper);
        if (f == P::Seed) tab(PlanShuffle,100,yy+7,111,h-21,"RANDOM",false,16);
        const auto minus = Action(PlanMinus+2*j), plus = Action(PlanMinus+2*j+1);
        if (!locked) {
            tab(minus,228,yy,59,h-7,"<",false,29);
            tab(plus,541,yy,59,h-7,">",false,29);
            bool hover = button(f == P::Seed ? PlanSeedInput : plus,{x+287,y+yy,254,h-7});
            if (hover) rect(x+291,y+yy+3,246,h-13,p.accent,.18f);
        }
        center(x+414,mid+7,name(f),20,locked || j == ui.row ? legible : paper);
    }
    const float foot=146+h*6;
    rect(x,y+foot,600,2,paper,.4f);
    center(x+300,y+foot+31,pad.enabled ? "TAP A VALUE TO CHANGE IT" : controller.active ?
           "D-PAD  CHANGE    LB / RB  PAGE    START  FLY" :
           "ARROWS  CHANGE    TAB  PAGE    ENTER  FLY",17,paper);
    tab(PlanBack,0,foot+51,122,64,"BACK",false,19);
    tab(PlanReset,132,foot+51,126,64,"RESET",false,19);
    tab(PlanFly,268,foot+51,332,64,"FLY ENDLESS  >",true,24);
}
