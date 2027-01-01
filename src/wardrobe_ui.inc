// The preview uses the same skinned suit and ink plate as the chase camera.
// Keep the fitting pose out of the running game, world camera and replay.
namespace {
glm::ivec4 fitSuit(Renderer &r, const Wardrobe &v, Hit area, float scale) {
    const int w = max(1, int(area.w * scale)), h = max(1, int(area.h * scale));
    const int x = int(area.x * scale), y = int(r.h * .5f + (405 - area.y - area.h) * scale);
    static Game stand;
    stand.floor = -1;
    stand.p = vec3(0);
    stand.time = v.clock;
    stand.yaw = v.angle;
    stand.gait = .7f;
    stand.weapon = 0;
    stand.gliding = v.airborne;
    stand.wingPose = stand.airborne = v.airborne ? 1.f : 0.f;
    float ratio = float(w) / h;
    float range = v.airborne ? max(1.22f, 1.32f / ratio) : max(1.02f, .52f / ratio);
    const vec3 target(0, v.airborne ? .88f : .91f, 0);
    const vec3 camera = target + vec3(0, v.airborne ? 3.9f : .36f, 4.f);
    auto lens = glm::ortho(-range * ratio, range * ratio, -range, range, .02f, 10.f) *
                glm::lookAt(vec3(0), target - camera, vec3(0,1,0));
    auto uniform = [&](const char *name) { return glGetUniformLocation(r.prog, name); };
    glViewport(x, y, w, h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, w, h);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(r.prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r.plate);
    glUniform1i(uniform("iconPass"), 1);
    glUniformMatrix4fv(uniform("vp"), 1, GL_FALSE, glm::value_ptr(lens));
    glUniform3fv(uniform("camera"), 1, glm::value_ptr(camera));
    glUniform1f(uniform("pixel"), 1);
    const int original = r.suitDesign;
    const bool following = r.following;
    const auto avatar = r.avatar;
    const float form = r.form;
    r.suitDesign = v.preview;
    r.following = true;
    r.avatar = Avatar::Sova;
    r.form = 0;
    drawSuit(r, stand);
    r.suitDesign = original;
    r.following = following;
    r.avatar = avatar;
    r.form = form;
    glBindVertexArray(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, r.w, r.h);
    glUniform1i(uniform("iconPass"), 0);
    glUniformMatrix4fv(uniform("vp"), 1, GL_FALSE, glm::value_ptr(r.relativeVP));
    glUniform3fv(uniform("camera"), 1, glm::value_ptr(r.eye));
    glUniform1f(uniform("pixel"), r.h >= 970 ? 2 : 1);
    return {x,y,w,h};
}
} // namespace

void HUD::suitMenu(Renderer &r) {
    const auto &v = wardrobe;
    const auto &t = r.theme();
    const auto ink = t.ink, paper = t.paper, accent = t.accent, reverse = accentText(t);
    const bool column = width < 1000;
    const float side = max(26.f, (width - 1272) * .5f);
    const float span = width - 2*side;
    const float top = 29 - extra, end = 781 + extra;
    const float list = column ? span : min(512.f, span * .45f);
    const float gap = column ? 6 : 10, card = column ? 61 : 95;
    const float row = column ? end - 4*(card+gap) - 78 : top + 152;
    const Hit field{column ? side : side+list+28, top + 85,
                    column ? span : span - list - 28, (column ? row - top - 162 : end - top - 153)};
    const bool hoverBack = button(SuitBack, {width-side-133,top,133,57});
    rect(0,-extra,width,810+2*extra,ink);
    text(side,top+49,"FLIGHT SUITS",62,paper,true,-.04f);
    rect(width-side-133,top,133,57,hoverBack ? accent : paper);
    center(width-side-66,top+35,pad.enabled ? "BACK" : controller.active ? "[B] BACK" : "[ESC] BACK",17,hoverBack ? reverse : ink);
    rect(side,top+71,span,2,paper);
    if (!column) {
        text(side,top+119,"SOVA",27,paper,true);
        int owned = 0;
        for (auto &p : v.patterns) owned += v.best >= p.flight;
        text(side+list-158,top+116,two(owned)+" / 04 EARNED",18,paper);
    }
    for (int i=0; i<v.count; ++i) {
        const auto &p = v.patterns[i];
        const float y = row + i*(card+gap), mid = y+card*.5f;
        const bool hotCard = button(Action(SuitFirst+i),{side,y,list,card});
        const bool focus = i == v.preview;
        const unsigned bg = focus ? accent : hotCard ? paper : ink;
        const unsigned fg = focus ? reverse : hotCard ? ink : paper;
        rect(side,y,list,card,bg);
        if (!focus && !hotCard) rect(side,y+card-2,list,2,paper,.28f);
        const float x = side+15;
        if (i == 0) {
            for (int j=0;j<3;j++) {
                float u=mid-13+j*10;
                quad({x,u},{x+36-9*j,u},{x+30-9*j,u+6},{x,u+6},fg);
            }
        } else if (i == 1) {
            quad({x,mid-13},{x+38,mid-13},{x+21,mid+1},{x+6,mid+1},fg);
            quad({x+8,mid+4},{x+19,mid+4},{x+13,mid+15},{x+12,mid+15},fg);
        } else if (i == 2) {
            quad({x+18,mid-17},{x+33,mid-17},{x+18,mid+3},{x+2,mid+3},fg);
            quad({x+17,mid-4},{x+33,mid-4},{x+10,mid+19},{x+9,mid+19},fg);
        } else {
            for(int j=0;j<3;j++) {
                float u=x+11*j;
                quad({u,mid+13},{u+10,mid-13},{u+17,mid-13},{u+7,mid+13},fg);
            }
        }
        text(side+66,mid+11,p.name,34,fg,true,-.035f);
        std::string status = v.worn == i ? "EQUIPPED" : v.best >= p.flight ? "READY" : "FLIGHT "+two(p.flight);
        const float size = list < 470 ? 15.f : 17.f;
        text(side+list-17-.6f*size*status.size(),mid+6,status,size,fg);
    }
    bool ready = v.earned(v.preview,v.best);
    float base=end-68;
    bool equip = ready && button(SuitEquip,{side,base,list,68});
    std::string offer = !ready ? "CLEAR FLIGHT "+two(v.patterns[v.preview].flight)+" TO UNLOCK"
                      : v.saveError ? "SAVE FAILED   /   RETRY" :
                        v.worn==v.preview ? "EQUIPPED" : pad.enabled ? "EQUIP" : controller.active ? "[A] EQUIP" : "[ENTER] EQUIP";
    rect(side,base,list,68,equip ? accent : paper);
    center(side+list*.5f,base+42,offer,list<470 ? 20 : 23,equip ? reverse : ink);

    // Registration marks and a circular ink screen behind the moving figure.
    rect(field.x,field.y,field.w,field.h,paper);
    const vec2 c{field.x+field.w*.5f, field.y+field.h*.45f};
    const float radius = min(field.w*.387f,field.h*.366f);
    for (int j=0;j<78;j++) {
        const float h=2*radius/78;
        float offset = j*h-radius;
        float a = sqrtf(max(0.f,radius*radius-offset*offset));
        float b = sqrtf(max(0.f,radius*radius-(offset+h)*(offset+h)));
        quad(c+vec2(-a,offset),c+vec2(a,offset),c+vec2(b,offset+h),c+vec2(-b,offset+h),accent,.42f);
        if (j>35) rect(c.x-a,c.y+offset,2*a,.015f*(j-35)*h,paper);
    }
    for (int j=0;j<=16;j++) {
        float y=field.y+24+j*(field.h-48)/16;
        float len=j%4 ? 6 : 15;
        for (float x : {field.x+10,field.x+field.w-10-len}) rect(x,y,len,2,ink,.68f);
    }
    if (!v.airborne) {
        float y=field.y+field.h*.941f;
        float x=c.x;
        quad({x-78,y},{x-46,y-6},{x+84,y-6},{x+65,y},ink,.28f);
    }
    const float by = field.y+field.h+9, middle = field.w-166;
    auto tab = [&](int id,float x,float w,const char *label) {
        bool over=button(Action(id),{x,by,w,59});
        rect(x,by,w,59,over ? accent : paper);
        center(x+w*.5f,by+37,label,21,over ? reverse : ink);
    };
    tab(SuitLeft,field.x,74,"<");
    tab(SuitPose,field.x+83,middle,v.airborne ? "STANDING" : "WINGSUIT");
    tab(SuitRight,field.x+field.w-74,74,">");
    flushDraw();
    suitViewport=fitSuit(r,v,field,pixelScale);
}
