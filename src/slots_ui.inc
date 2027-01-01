// Campaign profiles use the same canvas and action targets as Flight School.
// The selection is owned by the input handler. Hover never changes a save.
void HUD::slotMenu(const Renderer &r) {
    const auto &s = slots;
    const auto &p = r.theme();
    const auto ink = p.ink, paper = p.paper, rev = accentText(p), mark = legibleAccent(p);
    const auto &chosen = s.rows[s.index];
    const bool tall = width < 990, guest = s.launch && !s.confirm && !s.error.empty();
    const float cx = width*.5f, w = min(width-46.f,1100.f), x = cx-w*.5f;
    const float expand = tall ? min(130.f,extra) : 0;
    const float y = 44-expand, bottom = 766+expand, start = y+120;
    const float end = bottom-142, gap = 16;
    const float mainX = x+w*.44f, side = mainX-x-gap, mainW = x+w-mainX-18;
    const auto tag = [&](const char *kbd,const char *padKey) -> std::string {
        return pad.enabled ? "" : "[" + std::string(controller.active ? padKey : kbd) + "] ";
    };
    auto fit = [](const std::string &line,float span,float size) {
        return min(size,span/(.62f*max(1,int(line.size()))));
    };
    auto control = [&](Action action,float left,float span,const std::string &label,bool primary) {
        Hit b{left,bottom-86,span,68};
        const bool enabled = action != None;
        const bool over = enabled && button(action,b);
        const unsigned bg = !enabled ? p.disabled : over ? paper : primary ? p.accent : ink;
        const unsigned fg = !enabled || over ? ink : primary ? rev : paper;
        rect(left,b.y,span,b.h,ink);
        rect(left+3,b.y+3,span-6,b.h-6,bg);
        const float size = fit(label,span-22,24);
        center(left+span*.5f,b.y+b.h*.5f+size*.31f,label,size,fg);
    };
    auto message = [&](const std::string &normal) {
        const auto &line = s.error.empty() ? normal : s.error;
        const float size = fit(line,w-70,21);
        if (!s.error.empty() || chosen.damaged) {
            rect(x+18,end+9,w-36,37,ink);
            rect(x+18,end+9,7,37,p.accent);
        }
        center(cx,end+28+size*.31f,line,size,
               s.error.empty() && !chosen.damaged ? ink : paper);
    };
    auto status = [](const CampaignSlots::Info &row) -> std::string {
        if (row.damaged) return "UNREADABLE";
        if (!row.active) return row.used ? "NO ACTIVE RUN" : "EMPTY";
        if (row.aboard) return row.stage%2 ? "AT THE SHOP" : "AT SUPPLIES";
        return labels[clamp(row.difficulty,0,2)];
    };
    auto plane = [&](float ox,float oy,float k) {
        auto q = [=](float u,float v) { return vec2(ox+u*k,oy+v*k); };
        for (int d : {-1,1}) {
            quad(q(-35,68*d),q(-24,68*d),q(30,6*d),q(-6,6*d),paper);
            quad(q(-62,24*d),q(-53,24*d),q(-32,3*d),q(-48,3*d),paper);
            for (float j : {0.f,1.f}) {
                const float v = d*(24+j*18);
                const float u = 9-16*j;
                quad(q(u-17,v-3),q(u+5,v-3),q(u+5,v+3),q(u-17,v+3),paper);
                quad(q(u+1,v-3),q(u+3,v-3),q(u+3,v+3),q(u+1,v+3),ink);
            }
            quad(q(-58,0),q(-55,4*d),q(-11,8*d),q(-11,0),paper);
            quad(q(43,0),q(43,8*d),q(54,6*d),q(64,0),paper);
        }
        rect(ox-12*k,oy-8*k,56*k,16*k,paper);
        for (int d : {-1,1})
            quad(q(45,d),q(47,5*d),q(52,4*d),q(50,d),ink);
        rect(ox-62*k,oy-1.5f*k,17*k,3*k,p.accent);
    };
    auto stripe = [&](float x0,float y0,float span) {
        for (float a=0;a+23<span;a+=22)
            quad({x0+a,y0+12},{x0+a+11,y0},{x0+a+22,y0},{x0+a+11,y0+12},p.accent);
    };
    const std::string slot = "SLOT " + std::to_string(s.index+1);
    const std::string stage = "STAGE " + two(chosen.stage);
    const std::string bank = bank::decimal(chosen.balance,2)+" PLN";
    rect(0,-extra,width,810+2*extra,ink,.60f);
    rect(x+7,y+7,w,bottom-y,ink);
    rect(x,y,w,bottom-y,paper);
    text(x+19,y+80,s.confirm ? "REPLACE RUN?" : s.launch ? "NEW RUN" : "SAVE SLOTS",tall ? 67 : 85,ink,true);
    const std::string badge = s.confirm ? slot : "CURRENT SLOT " + std::to_string(s.current+1);
    const float badgeW = s.confirm ? 134 : 193;
    rect(x+w-badgeW-19,y+35,badgeW,43,ink);
    center(x+w-badgeW*.5f-19,y+63,badge,19,paper);
    rect(x,y+98,w,6,ink);

    if (s.confirm) {
        // Keep Cancel in the previous Choose rectangle. A second tap in
        // the same place can only return to the list.
        const float bx=x+18, bw=w-36, h=end-start;
        rect(bx,start,bw,h,ink);
        stripe(bx+24,start+21,bw-48);
        text(bx+25,start+.21f*h,"CURRENT RUN",20,mark);
        const float font=tall ? 60 : 83;
        const float base=start+.4f*h;
        text(bx+25,base,stage,font,paper,true);
        const float mid=bx+bw*.5f;
        for(int i=0;i<2;++i) {
            const vec2 tip(mid+(i-1)*21,base-.35f*font);
            for(float d:{-1.f,1.f})
                quad(tip,tip+vec2(-20,21*d),tip+vec2(-31,21*d),tip+vec2(-11,0),p.accent);
        }
        text(mid+32,start+.21f*h,"NEW RUN",20,mark);
        text(mid+32,base,"STAGE 01",font,paper,true);
        rect(bx+25,start+.48f*h,bw-50,2,paper,.4f);
        const float note=fit("Bank funds, bank upgrades and beacon parts stay.",bw-50,25);
        text(bx+25,start+.61f*h,"This deletes the current run and its gear.",note,paper);
        text(bx+25,start+.72f*h,"Bank funds, bank upgrades and beacon parts stay.",note,paper);
        const std::string retained=bank+"   /   "+two(chosen.parts)+" OF 24 PARTS";
        text(bx+25,start+.89f*h,retained,fit(retained,bw-50,22),mark);
        message(chosen.damaged ? "Cannot read this slot. Choose another." : "This cannot be undone.");
        control(SlotBack,mainX,mainW,tag("ENTER","B")+"CANCEL",true);
        control(chosen.damaged ? None : SlotReplace,x+18,side-18,tag("Y","Y")+"REPLACE",false);
        return;
    }

    const float list = tall ? w-36 : side-18;
    const float rowH = (tall ? 219+expand*.78f : end-start)/3;
    for (int j=0;j<3;++j) {
        const auto &info=s.rows[j];
        const float top=start+rowH*j, mid=top+rowH*.5f-3;
        const bool selected=j==s.index, over=button(Action(SlotFirst+j),{x+18,top,list,rowH-6});
        const auto color=selected ? rev : over ? paper : ink;
        if (selected || over) rect(x+18,top,list,rowH-6,selected ? p.accent : ink);
        else if (j<2) rect(x+18,top+rowH-5,list,2,ink,.24f);
        text(x+33,mid+(tall?15:23),two(j+1),tall ? 42 : 62,color,true);
        const float line=x+(tall?108:135);
        const auto title=info.active && !info.damaged ? "STAGE "+two(info.stage) : status(info);
        const auto sub=info.damaged ? "CHECK STORAGE" : info.active ? status(info)
                       : info.used ? "PROFILE SAVED" : "NEW PROFILE";
        if (tall) {
            text(line,mid+11,title,32,color,true);
            text(x+list-191,mid+6,sub,18,color);
        } else {
            text(line,mid+1,title,37,color,true);
            text(line,mid+33,sub,19,color);
        }
        if (selected) {
            vec2 tip(x+list-1,mid);
            for(float sign:{-1.f,1.f})
                quad(tip,tip+vec2(-16,15*sign),tip+vec2(-25,15*sign),tip+vec2(-9,0),color);
        }
    }

    const float left = tall ? x+18 : mainX, span = tall ? w-36 : mainW;
    const float top = tall ? start+3*rowH+6 : start, h=end-top;
    const float inside=left+22, available=span-44;
    const bool tiny=h<310;
    rect(left,top,span,h,ink);
    text(inside,top+h*.13f,slot,21,mark);
    const std::string headline = chosen.damaged ? "SAVE ERROR" : chosen.active ? stage :
        chosen.used ? "NO CHECKPOINT" : "FIRST FLIGHT";
    text(inside,top+h*.32f,headline,tiny ? 47 : 61,paper,true);
    if(!chosen.damaged) plane(left+span-104,top+h*.22f,min(.98f,h/367));
    else stripe(left+span-168,top+h*.18f,154);

    const float step=available/stages;
    for(int j=0;j<stages;++j) {
        const bool filled=chosen.active && !chosen.damaged && j<chosen.stage;
        rect(inside+j*step,top+h*.40f,step-((j+1)%5 ? 2 : 5),tiny?11:16,filled?mark:paper,filled?1.f:.25f);
    }
    if (!chosen.damaged) {
        const std::string values[]{two(chosen.parts)+" / 24",two(chosen.convoys),
                                   chosen.best ? two(chosen.best) : "--",bank};
        const char *names[]{"BEACON PARTS","ESCAPES","BEST STAGE","BANK"};
        for (int i=0;i<4;i++) {
            const float dx=inside+(i%2)*available*.5f, dy=top+h*(i<2?.57f:.81f);
            text(dx,dy,names[i],tiny?16:19,mark);
            text(dx,dy+h*.109f,values[i],fit(values[i],available*.5f-15,tiny?21:27),paper);
        }
    } else {
        const std::string reason="This slot cannot be loaded or replaced.";
        text(inside,top+h*.66f,reason,fit(reason,available,22),paper);
        const bool allBroken = std::all_of(s.rows.begin(),s.rows.end(),[](const auto &row) {
            return row.damaged;
        });
        const char *help = allBroken ? (guest ? "An unsaved run keeps no progress."
                                             : "Check storage before trying again.")
                                     : "Choose another slot.";
        text(inside,top+h*.83f,help,fit(help,available,21),paper);
    }

    if (chosen.damaged) message("Check storage or use another slot.");
    else if (s.launch && chosen.active) message("You will confirm before replacing this run.");
    else if (s.launch) message("Start at stage 01 in "+slot+".");
    else message("Switching slots keeps your other runs.");
    control(SlotBack,x+18,side-18,tag("ESC","B")+"BACK",false);
    const bool availableSlot=!chosen.damaged || guest;
    const std::string go = !availableSlot ? "UNAVAILABLE" : guest ? "PLAY UNSAVED" : s.launch ? "NEW RUN" : "USE SLOT";
    control(!availableSlot ? None : guest ? SlotGuest : SlotChoose,
            mainX,mainW,(availableSlot ? tag("ENTER","A") : "")+go,true);
}
