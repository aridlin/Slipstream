// Lay out the complete subtitle before revealing letters. A word must
// never jump between rows as the caption and recorded syllables advance.
void HUD::briefingView(const Renderer &r) {
    const auto &p=r.theme();
    const auto &o=offer;
    const auto &page=o.page();
    const unsigned paper=p.paper, ink=p.ink, mark=legibleAccent(p), reverse=accentText(p);
    const float top=-extra, bottom=810+extra, cx=width/2;
    const bool tall=width<1000;
    const float w=min(width-(tall?52.f:106.f),1032.f), x=cx-w*.5f;
    if(o.countdown>=0) {
        const int beat=std::min(2,int(o.countdown));
        const float phase=o.countdown-beat;
        // A three-second shutter along the simulation's registration marks.
        const float y=405-(tall?160:79);
        const unsigned green=0xa7ffc0;
        const float a=70+19*(1-ease(phase*3));
        rect(cx-54,y-70,108,140,0x051f16,.86f);
        for(float side:{-1.f,1.f}) {
            float u=cx+a*side;
            for(float edge:{-1.f,1.f}) {
                float v=y+edge*68;
                line({u,v},{u-17*side,v},4,green);
                line({u,v},{u,v-17*edge},4,green);
            }
        }
        center(cx,y+34,std::to_string(3-beat),112,green);
        for(int i=0;i<3;i++) {
            rect(cx-54+i*38,y+76,32,7,0x051f16);
            rect(cx-54+i*38,y+76,32*(i==beat?1-phase:i>beat?1.f:0.f),7,green);
        }
        if(o.countdown>2.82f)
            rect(0,top,width,bottom-top,0x081d15,ease((o.countdown-2.82f)/.18f));
        return;
    }
    const float size=tall?29:28;
    const float step=size*glyphs[layoutStrike]['0'].adv/layoutStrike;
    const auto shown=o.visible();
    const std::string words=page.words;
    const size_t limit=size_t(w/step);
    std::array<std::pair<size_t,size_t>,6> rows{};
    int n=0;
    for(size_t begin=0;begin<words.size() && n<int(rows.size());) {
        size_t end=std::min(begin+limit,words.size());
        if(end<words.size()) {
            size_t space=words.rfind(' ',end);
            if(space!=std::string::npos && space>begin) end=space;
        }
        rows[n++]={begin,end};
        begin=end+(end<words.size() && words[end]==' ');
    }
    const float buttonH=tall?82:72;
    const float choiceY=bottom-(tall?93:84);
    const float capEnd=o.choice()?choiceY-buttonH/2-24:bottom-70;
    const float title=capEnd-std::max(1,n)*39-8;
    rect(0,title-40,width,bottom-title+40,ink,.96f);
    const float intensity=o.speaking()||page.sova ? 1.f:.64f;
    const unsigned accent=page.sova ? paper : mark;
    if(!page.sova) {
        for(float j:{0.f,12.f}) {
            vec2 v(x+j,title-7);
            quad(v,v+vec2(11,-8),v+vec2(11,8),v,mark,intensity);
        }
    }
    const float left=x+(page.sova?0:34);
    text(left,title,page.sova?"SOVA":"AURELIA",22,accent);
    rect(left+(page.sova?72:113),title-9,w-(left-x)-(page.sova?72:113),2,paper,.24f);
    for(int row=0;row<n;++row) {
        auto [start,end]=rows[row];
        if(shown>start) text(x,title+44+39*row,words.substr(start,std::min(shown,end)-start),size,paper);
    }
    if(!o.choice() && !o.filled) speech={page.words,shown,o.elapsed,page.sova};
    if(o.choice()) {
        const float gap=16, bw=(std::min(w,804.f)-gap)*.5f;
        const Hit a{cx-bw-gap/2,choiceY-buttonH/2,bw,buttonH};
        const Hit b{cx+gap/2,a.y,bw,buttonH};
        const bool direct=!controller.active && !pad.enabled && (a.has(mouseX,mouseY)||b.has(mouseX,mouseY));
        const bool left=direct?a.has(mouseX,mouseY):o.yes;
        auto choiceButton=[&](Action action,Hit area,bool focus,const char *label) {
            button(action,area);
            rect(area.x,area.y,area.w,area.h,focus?p.accent:paper);
            center(area.x+area.w/2,choiceY+8,label,tall?22:23,focus?reverse:ink);
        };
        choiceButton(OfferYes,a,left,pad.enabled || controller.active?"YES, TRAIN":"[Y] YES, TRAIN");
        choiceButton(OfferNo,b,!left,pad.enabled || controller.active?"NO, GO NOW":"[N] NO, GO NOW");
        return;
    }

    button(OfferNext,{0,top,width,bottom-top});
    const Hit skip{width-181,top+15,165,68};
    const bool hover=button(OfferSkip,skip);
    rect(skip.x,skip.y,skip.w,skip.h,hover?paper:ink,hover?1.f:.86f);
    center(skip.x+skip.w/2,skip.y+41,pad.enabled?"SKIP":controller.active?"[B] SKIP":"[ESC] SKIP",20,hover?ink:paper);
    if(o.line==TrainingOffer::Greeting) {
        rect(16,top+15,303,68,ink,.9f);
        rect(16,top+15,5,68,p.accent);
        text(36,top+42,"FLIGHT SCHOOL   /   01",19,mark);
        text(36,top+67,"Concept by ErRAR_2008",18,paper);
    }
    const auto prompt=pad.enabled?"TAP":controller.active?"[A]":"[ENTER]";
    const auto next=std::string(prompt)+(shown<words.size()?" SHOW LINE":" NEXT");
    text(x+w-next.size()*step*20/size,bottom-27,next,20,mark);
}
