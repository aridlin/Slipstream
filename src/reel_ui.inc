void HUD::drawReel(const Theme &p) {
    auto &v = reel;
    const auto light = legibleAccent(p);
    const auto dark = accentText(p);
    auto buttonAt = [&](Action id, float x, float y, float w, const std::string &name, bool on = false) {
        const bool hot = button(id,{x,y,w,54});
        rect(x,y,w,54,on || hot ? p.accent : p.ink);
        center(x+w*.5f,y+34,name,18,on || hot ? dark : p.paper);
    };
    float span = min(width-30,964.f), left=(width-span)*.5f, top=24-extra, base=810+extra-96;
    auto stamp=[](int tick) {
        int n = (tick*100)/144;
        return std::to_string(n/100) + "." + std::to_string(100+n%100).substr(1);
    };
    rect(left,top,270,54,p.ink);
    rect(left,top,6,54,p.accent);
    text(left+17,top+34,"REPLAY",21,light);
    text(left+104,top+34,stamp(v.tick)+" / "+stamp(v.last+1),17,p.paper);
    if (v.exporting) {
        rect(left+span-322,top,195,54,p.ink);
        center(left+span-224,top+34,v.message,19,light);
        buttonAt(ReelExport,left+span-120,top,120,"CANCEL",true);
        return;
    }
    if (v.canSave) buttonAt(ReelExport,left+span-362,top,122,"SAVE MP4",true);
    if (!v.message.empty()) {
        float size=min(450.f,span-155);
        rect(left+span-size,top+60,size,42,p.ink);
        center(left+span-size*.5f,top+87,v.message,17,p.paper);
    }
    buttonAt(ReelHide,left+span-234,top,110,"HIDE");
    buttonAt(ReelClose,left+span-116,top,116,"BACK");
    if (v.recent() >= 0) {
        rect(left,top+61,144,36,p.ink);
        center(left+72,top+85,v.label(v.recent()),17,light);
    }
    rect(left,base-68,span,62,p.ink);
    const float range = span-42;
    auto x = [&](int tick) { return left+21+range*tick/max(1,v.last); };
    rect(left+21,base-38,range,4,p.paper,.42f);
    rect(left+21,base-38,x(v.tick)-left-21,4,p.accent);
    for (auto m:v.marks) rect(x(m.tick)-1.5f,base-52,3,14,m.event?p.paper:light);
    for (int k:v.keys) rect(x(k)-5,base-29,10,9,light);
    rect(x(v.tick)-4,base-57,8,42,p.paper);
    button(ReelSeek,{left,base-68,span,62});
    const float step = (span+6)/6;
    static constexpr const char *view[]={"FIRST","CHASE","ORBIT","FREE"};
    static constexpr const char *speed[]={"1x","1/2x","1/4x","1/8x"};
    buttonAt(ReelPlay,left,base,step-6,v.playing ? "PAUSE" : v.tick==v.last ? "REPEAT" : "PLAY",true);
    buttonAt(ReelRate,left+step,base,step-6,speed[v.rate]);
    buttonAt(ReelView,left+step*2,base,step-6,view[v.camera]);
    buttonAt(ReelPrev,left+step*3,base,step-6,"< MARK");
    buttonAt(ReelNext,left+step*4,base,step-6,"MARK >");
    bool key = std::find(v.keys.begin(), v.keys.end(), v.tick) != v.keys.end();
    buttonAt(ReelKey,left+step*5,base,step-6,key ? "- KEY" : "+ KEY",key);
    if (!pad.enabled && span > 760) {
        rect(left,base+60,span,30,p.ink,.94f);
        center(width*.5f,base+81,controller.active ?
            "A  PLAY    D-PAD  SEEK    Y  CAMERA    X  KEY    LB  SPEED    RB  SAVE    B  BACK" : v.camera < 2 ?
            "SPACE  PLAY    ARROWS  SEEK    V  CAMERA    H  HIDE    ESC  BACK" :
            "DRAG  LOOK    WASD + QE  MOVE    WHEEL  ZOOM    K  KEYFRAME    H  HIDE",15,p.paper);
    }
}
