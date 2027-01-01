// A miniature flight chart uses the same four inks as the aircraft. Its
// dashed trace describes intent, never a path that drives the player.
namespace {
void schoolChart(HUD &ui, Hit area, int id, const Theme &p) {
    const auto paper=p.paper, ink=p.ink, accent=legibleAccent(p);
    const float k=min(area.w/480.f,area.h/180.f);
    auto point=[&](float x,float y) {
        return vec2(area.x+area.w*.5f+(x-240)*k,area.y+area.h*.5f+(y-90)*k);
    };
    auto segment=[&](float x,float y,float a,float b,float w,unsigned c) {
        ui.line(point(x,y),point(a,b),w*k,c);
    };
    auto jet=[&](float x,float y,float s,unsigned c) {
        // Side elevation of swept fin, fuselage, wing and two engine pods.
        auto q=[&](float u,float v){return point(x+u*s,y+v*s);};
        ui.quad(q(-76,-7),q(44,-7),q(70,0),q(-68,5),c);
        ui.quad(q(-68,2),q(69,-1),q(57,7),q(-34,9),c);
        ui.quad(q(-65,-5),q(-78,-29),q(-66,-29),q(-36,-5),c);
        ui.quad(q(-8,-2),q(-49,17),q(-22,17),q(27,0),c);
        ui.line(q(-19,13),q(9,13),5*s*k,c);
        ui.line(q(33,-4),q(46,-4),3*s*k,ink);
        ui.line(q(-97,0),q(-77,0),2*k,c);
        ui.line(q(-111,6),q(-86,6),1.6f*k,c);
    };
    for(int i=1;i<=5;++i)
        for(int j=1;j<=15;++j) {
            auto a=point(j*30,i*30);
            ui.rect(a.x,a.y,2*k,2*k,paper,.32f);
        }
    auto arc=[&](vec2 a,vec2 control,vec2 b) {
        auto at=[&](float t) {
            vec2 v=a*(1-t)*(1-t)+control*(2*t*(1-t))+b*t*t;
            return point(v.x,v.y);
        };
        for(int i=0;i<13;++i) ui.line(at(i/13.f),at((i+.6f)/13),4*k,accent);
        vec2 d=normalize(at(1)-at(.99f))*k, n(-d.y,d.x), last=at(1);
        ui.quad(last,last-17.f*d+10.f*n,last-13.f*d,last-17.f*d-10.f*n,accent);
    };
    if(id==Lesson::Reel || id==Lesson::Winch) {
        jet(110,139,1,paper);
        jet(367,71,.95f,paper);
        auto pilot=[&](float x,float y,unsigned c) {
            auto v=point(x,y);
            ui.rect(v.x-5*k,v.y-37*k,10*k,10*k,c);
            segment(x,y-25,x+2,y-13,10,c);
            segment(x+1,y-22,x+14,y-19,4,c);
            segment(x+1,y-15,x+7,y,5,c);
            segment(x+1,y-15,x-6,y,5,c);
        };
        pilot(127,130,accent);
        pilot(360,62,paper);
        segment(138,110,225,79,2,paper);
        segment(253,69,355,36,2,paper);
        if(id==Lesson::Reel) {
            segment(224,79,254,69,2,paper);
            arc({339,32},{232,26},{161,84});
        } else {
            for(int i=-1;i<=1;++i) segment(233+9*i,62,240+9*i,85,4,accent);
            arc({115,88},{86,43},{46,60});
        }
    } else {
        const float y=id==Lesson::Glide ? 72 : 137;
        const float end=id==Lesson::Jump ? 132 : id==Lesson::Glide ? 147 : 78;
        jet(110,y,1,paper);
        jet(375,end,.98f,paper);
        if(id==Lesson::Recover) {
            arc({139,119},{209,42},{291,85});
            arc({304,91},{308,18},{354,58});
        } else if(id==Lesson::Ride) {
            arc({127,120},{156,54},{213,83});
            segment(208,93,260,93,9,accent);
            segment(201,83,214,92,5,accent);
            segment(201,103,214,94,5,accent);
            for(int i=0;i<3;++i) segment(165+i*4,87+i*6,195,87+i*6,2,paper);
            arc({255,78},{316,-8},{377,60});
        } else {
            arc({127,y-16},{217,id==Lesson::Lift ? -46.f : id==Lesson::Glide ? 4.f : -14.f},{374,end-15});
            if(id==Lesson::Lift) {
                for(int i=-2;i<=2;++i) segment(127+i*6,114,127+i*13,91+abs(i)*6,4,accent);
            }
        }
        segment(348,end-11,400,end-11,4,accent);
    }
}
} // namespace

void HUD::schoolView(const Game &g,const Renderer &r,Mode mode) {
    const auto &p=r.theme();
    const auto ink=p.ink, paper=p.paper, mark=legibleAccent(p), rev=accentText(p);
    const auto &s=school;
    const int id=s.index;
    const float cx=width/2;
    const bool tall=width<990;
    const auto time=[](int ticks) { return timeText(ticks*timestep); };
    const auto tag=[&](const char *name,const char *button) -> std::string {
        return pad.enabled ? "" : "["+std::string(controller.active ? button : name)+"] ";
    };
    auto fit=[](const std::string &name,float span,float size) {
        return min(size,span/(.62f*max(1,int(name.size()))));
    };
    auto label=[&](float x,float y,float w,const std::string &str,float size,unsigned c) {
        center(x,y,str,fit(str,w,size),c);
    };
    auto control=[&](Action a,Hit b,const std::string &name,bool main=false) {
        const bool over=button(a,b);
        const auto color=over?ink:main?rev:paper;
        rect(b.x,b.y,b.w,b.h,over?paper:main?p.accent:ink);
        if(!over && !main) rect(b.x,b.y+b.h-3,b.w,3,paper,.4f);
        const float size=fit(name,b.w-22,22);
        center(b.x+b.w*.5f,b.y+b.h*.5f+.31f*size,name,size,color);
    };
    auto rank=[&](float x,float y,int n,unsigned color,float size) {
        // Countable chevrons remain distinct in monochrome and colour filters.
        for(int i=0;i<3;++i) {
            vec2 mid(x+(i-1)*size,y);
            const float a=.64f*size,d=.35f*size,alpha=i<n?1.f:.22f;
            for(float b:{-a,a}) quad(mid+vec2(-d,b),mid+vec2(d,0),mid+vec2(-.12f*size,0),
                                        mid+vec2(-.82f*size,b),color,alpha);
        }
    };
    const auto route=two(id+1)+" / "+two(Lesson::Count);
    const auto record=s.records[id];
    auto bindings=[&]() -> std::string {
        if(pad.enabled) {
            switch(id) {
            case Lesson::Glide: return "STICK FORWARD    HOLD JUMP";
            case Lesson::Recover: return "STICK FORWARD    JUMP    HOLD GRIP    JUMP";
            case Lesson::Lift: return "RPG    STICK FORWARD";
            case Lesson::Reel: return "HOLD FIRE    RELEASE TO DROP";
            case Lesson::Winch: return "JUMP    DASH TO BREAK";
            case Lesson::Ride: return "JUMP    HOLD USE    JUMP";
            default: return "STICK FORWARD    JUMP";
            }
        }
        const std::string go=key(Settings::Forward), jump=key(Settings::Jump);
        switch(id) {
        case Lesson::Glide: return go+" RUN    HOLD "+jump+" GLIDE";
        case Lesson::Recover: return go+" RUN   "+jump+" JUMP   "+gripKey(g)+" GRIP   "+jump+" VAULT";
        case Lesson::Lift: return key(Settings::Rocket)+" RPG    "+go+" FORWARD";
        case Lesson::Reel: return "HOLD "+triggerKey(g)+" FIRE    RELEASE TO DROP";
        case Lesson::Winch: return jump+" JUMP    "+key(Settings::Dash)+" BREAK CABLE";
        case Lesson::Ride: return jump+" JUMP    "+key(Settings::Board)+" BOARD    "+jump+" LAUNCH";
        default: return go+" RUN    "+jump+" JUMP";
        }
    };
    if(mode==Mode::Running) {
        const float y=17-extra, w=min(width-48,704.f);
        if(s.guided && s.hints) {
            const float top=y+(pad.enabled?76:104);
            rect(cx-w/2,top,w,32,ink);
            rect(cx-w/2,top,6,32,p.accent);
            label(cx,top+22,w-28,"AURELIA    /    "+route+"    "+Lesson::title(id),18,mark);
        }
        // Keep the approach clear. The target follows the moving aircraft
        // and stays out of the missile sightline during the boarding phase.
        if(s.hints && g.fleet.size()>1 && id!=Lesson::Winch && id!=Lesson::Reel &&
           (id!=Lesson::Ride || s.drill.ticks>0)) {
            const vec3 target=g.fleet[1].pose.world({id==Lesson::Recover ? -6.8f : 0.f,1.35f,0});
            glm::vec4 q=r.vp*glm::vec4(target,1);
            if(q.w>4.f) {
                vec2 m(cx+cx*q.x/q.w,405-(405+extra)*q.y/q.w);
                if(m.y>y+164 && m.y<748+extra) {
                    for(float sign:{-1.f,1.f}) {
                        line(m+vec2(0,-11),m+vec2(sign*14,-22),8,ink);
                        line(m+vec2(0,-11),m+vec2(sign*14,-22),4,mark);
                    }
                }
            }
        }
        for(int i=0;i<4;++i) {
            vec2 d(i==0?-1:i==1?1:0,i==2?-1:i==3?1:0), c(cx,405);
            line(c+d*5.f,c+d*12.f,4,ink);
            line(c+d*6.f,c+d*11.f,2,paper);
        }
        if(s.hints) {
            const float h=pad.enabled?76:104;
            rect(cx-w/2,y,w,h,ink,.95f);
            rect(cx-w/2,y,6,h,p.accent);
            const char *cue=s.drill.hint();
            if(s.guided && id==Lesson::Jump && g.floor==0)
                cue=!s.drill.ticks ? "Run along the spine of this plane, Agent." :
                    s.drill.ticks >= 12 ? "Jump now. Keep moving forward!" :
                    "Keep running. Jump just before the nose.";
            label(cx,y+(pad.enabled?28:39),w-32,cue,24,paper);
            label(cx,y+(pad.enabled?61:79),w-32,bindings(),20,mark);
        }
        if(pad.enabled) pad.draw(*this,p,g);
        else {
            const std::string status=two(id+1)+"   "+Lesson::title(id)+"    "+time(s.drill.ticks);
            const float bar=756+extra;
            rect(cx-w*.5f,bar,w,40,ink);
            text(cx-w*.5f+16,bar+26,status,17,paper);
            center(cx+w*.5f-112,bar+26,key(Settings::Restart)+" RETRY",17,mark);
        }
        return;
    }
    const std::string hints=tag("H","Y")+(s.hints ? "HINTS ON" : "HINTS OFF");
    static const char *names[]={"","BRONZE","SILVER","GOLD"};
    const std::string best=record.medal ? std::string("BEST  ")+names[record.medal]+"   /   "+time(record.ticks) : "NO FINISH YET";
    rect(0,-extra,width,810+2*extra,ink,s.flying?.43f:.82f);
    if(s.flying) {
        const float w=min(724.f,width-42), x=cx-w*.5f;
        const int n=s.earned();
        const bool last=id==Lesson::Count-1;
        const char *result=!s.graded() ? "PAUSED" : !n ? "TRY AGAIN" : names[n];
        rect(x,183,w,442,paper);
        rect(x,183,w,52,ink);
        text(x+24,216,route+"   "+Lesson::title(id),20,paper);
        text(x+w-120,216,time(s.drill.ticks),19,mark);
        text(x+24,328,result,92,ink,true);
        if(n) rank(x+w-110,296,n,ink,39);
        std::string feedback=s.graded()?s.drill.hint():Lesson::brief(id);
        if(n) {
            char buffer[96];
            const char *stat=id==Lesson::Recover ? "Vault %.2f s" : id==Lesson::Winch ? "Break %.2f s"
                : id==Lesson::Reel ? "Pulled %.2f m" : "%.2f m from centre";
            std::snprintf(buffer,sizeof(buffer),stat,s.drill.measure);
            feedback=buffer;
            if(n<3) feedback+=n==1 ? std::string("   /   Silver  ")+Lesson::silver(id) :
                                     std::string("   /   Gold  ")+Lesson::medal(id);
        }
        text(x+26,373,feedback,fit(feedback,w-56,22),ink);
        rect(x+26,400,w-52,2,ink);
        text(x+26,436,s.saveError ? "RECORD NOT SAVED   /   CHECK FREE SPACE" :
             (s.improved ? "NEW BEST   /   " + std::string(names[record.medal])+"   /   "+time(record.ticks) : best),19,ink);
        const bool retry=s.graded() && !n;
        const float mid=(w-62)*.5f;
        if(!retry) control(SchoolRetry,{x+24,466,mid,64},tag("R","X")+"RETRY");
        control(SchoolGo,{retry?x+24:cx+7,466,retry?w-48:mid,64},
                tag("ENTER","A")+(!s.graded() ? "RESUME" : retry ? "RETRY" : last ? "FINISH" : "NEXT DRILL"),true);
        control(SchoolBack,{x+24,543,mid,58},tag("ESC","B")+(s.mission ? "MISSION" : "LESSONS"));
        control(SchoolHints,{cx+7,543,mid,58},hints);
        return;
    }

    const float w=min(width-46,1190.f), x=cx-w/2;
    const float room=tall?min(130.f,extra):0.f;
    const float y=32-room, bottom=778+room;
    const float list=tall?w:w*.435f, left=tall?x:x+list+22, detail=tall?w:w-list-22;
    const float start=y+125, end=tall?start+338+room:bottom-89;
    const float row=(end-start)/int(Lesson::Count);
    const float top=tall?end+10:start, low=bottom-89;
    rect(x,y,w,bottom-y,paper);
    text(x+19,y+80,"FLIGHT SCHOOL",tall?70:86,ink,true);
    const std::string count=two(s.cleared())+" / "+two(Lesson::Count);
    text(x+w-161,y+56,count,27,ink);
    text(x+w-161,y+81,"CLEARED",18,ink);
    rect(x,y+104,w,6,ink);
    rect(x,y+104,w*s.cleared()/int(Lesson::Count),6,p.accent);
    for(int i=0;i<Lesson::Count;++i) {
        float a=start+i*row,b=a+row*.5f;
        bool selected=i==id;
        bool over=button(Action(SchoolFirst+i),{x,a,list,row-2});
        unsigned fg=selected ? rev : over?paper:ink;
        if(selected || over) rect(x,a,list,row-2,selected?p.accent:ink);
        else if(i!=Lesson::Count-1) rect(x+20,a+row-3,list-40,2,ink,.23f);
        text(x+21,b+6,two(i+1),18,fg);
        text(x+68,b+(tall?10:13),Lesson::title(i),tall?29:37,fg,true);
        rank(x+list-52,b,s.records[i].medal,fg,15);
    }
    const float leftPad=left+22, space=detail-44;
    const float chartH=tall ? max(0.f,low-top-183):min(225.f,low-top-265);
    rect(left,top,detail,low-top,ink);
    if(chartH>70) schoolChart(*this,{leftPad,top+6,space,chartH-6},id,p);
    float v=top+(chartH>70?chartH+28:32);
    if(!tall) {
        text(leftPad,v+25,Lesson::title(id),57,paper,true);
        v+=72;
    }
    const std::string brief=Lesson::brief(id);
    text(leftPad,v,brief,fit(brief,space,21),paper);
    rect(leftPad,v+17,space,2,paper,.4f);
    for(int tier:{2,3}) {
        const float a=v+51+(tier-2)*35;
        rank(leftPad+19,a-6,tier,mark,11);
        text(leftPad+54,a,names[tier],18,mark);
        text(leftPad+150,a,tier==2?Lesson::silver(id):Lesson::medal(id),18,paper);
    }
    text(leftPad,low-22,s.saveError ? "RECORD NOT SAVED   /   CHECK FREE SPACE" : best,18,paper);
    const float side=(w-70)*.25f;
    control(SchoolBack,{x+17,bottom-72,side,56},tag("ESC","B")+"BACK");
    control(SchoolHints,{x+29+side,bottom-72,side,56},hints);
    control(SchoolBriefing,{x+41+side*2,bottom-72,side,56},tag("T","X")+"BRIEFING");
    control(SchoolGo,{x+53+side*3,bottom-72,w-70-side*3,56},tag("ENTER","A")+"FLY",true);
}
