// Match the existing chamfered key caps. Keep the pointer legible on both
// dark ink and bare paper. No overlay is drawn during flight or clip export.
void HUD::controllerLayer() {
    auto &nav=controller;
    auto &cfg=settings.controller;
    using C=Settings::Controller;
    constexpr unsigned ink=0x141311, paper=0xfff6df, accent=0xff7034;
    if (nav.open) {
        constexpr const char *names[]{"Jump / Glide","Slide / Dive","Interact / Ride","EMP","Dash","RPG","Right hand","Left hand",
                                      "Time slip","Camera / Revive","Contracts","Restart","Stow left","Stow right",
                                      "Dead zone","Look speed","Invert Y"};
        static_assert(std::size(names)==C::Slots+3);
        float w=min(760.f,width-16), x=(width-w)*.5f;
        rect(0,-extra,width,810+2*extra,ink,.68f);
        rect(x,18,w,774,paper);
        rect(x+3,21,w-6,768,ink);
        text(x+23,66,"CONTROLLER",32,paper,true);
        text(x+23,97,"LEFT STICK   MOVE   /   RIGHT STICK   LOOK",17,paper);
        for(int i=0;i<C::Slots+3;i++) {
            const float top=112+i*33.f;
            const bool hot=i==nav.row;
            const bool capture=hot && nav.waiting;
            const auto color=hot?ink:paper;
            if(hot) rect(x+17,top,w-34,32,capture?accent:paper);
            std::string value=i<C::Slots ? C::names[cfg.key[i]] : i==C::Slots ? std::to_string(cfg.dead)+"%" :
                              i==C::Slots+1 ? std::to_string(cfg.speed)+"%" : cfg.invert?"YES":"NO";
            text(x+29,top+23,names[i],20,color);
            center(x+w-110,top+23,capture?"PRESS INPUT":i<C::Slots?value:"< "+value+" >",19,color);
        }
        text(x+24,699,nav.waiting?"PRESS A FLIGHT INPUT TO SWAP   /   VIEW   CANCEL":
                          "A   REBIND     LEFT / RIGHT   ADJUST     VIEW   DONE",16,paper);
        text(x+24,733,"HOLD TIME SLIP + CONTRACTS   LEAVE AN ECHO",16,paper);
        text(x+24,761,"CO-OP   VIEW + LEFT / RIGHT   PASS GUN / SCRAP",16,paper);
        return;
    }
    if (!nav.pointer) return;
    vec2 p{nav.pos.x*width,nav.pos.y*(810+2*extra)-extra};
    auto arrow=[&](vec2 v, float scale,unsigned c) {
        quad(v,v+vec2(0,25)*scale,v+vec2(8,15)*scale,v+vec2(22,15)*scale,c);
    };
    float k=max(1.f,1.f/pixelScale);
    arrow(p,k,ink);
    arrow(p+vec2(2,4)*k,k*.64f,paper);
}
