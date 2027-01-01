// The forked silhouette leaves a central gap for the shot line.
// Models are baked once. Only the intake rotors and launcher rings turn.
struct HeavyArt:market::Sculpture {
    Mesh hull, flare, bomber, relay, iris, cover, module, well;
    HeavyArt(){
        using namespace market;
        Ink signal(2), chalk(2.84f,.52f,1), grey(.68f,.53f,3);
        auto annulus=[&](vec3 at,float radius,float gauge,Ink ink,int sections) {
            auto pt=[&](int i){float a=tau*i/sections;return at+vec3(radius*cosf(a),radius*sinf(a),0);};
            for(int i=0;i<sections;++i) rod(pt(i),pt(i+1),gauge,gauge,i%6?ink:soot,6);
        };
        auto pod=[&](vec3 c,float w,float l) {
            oval(c,{w,w,l},grey);
            rod(c-vec3(0,0,l*.72f),c-vec3(0,0,l*.9f),w*.82f,w*.72f,signal,14);
            rod(c-vec3(0,0,l*.91f),c-vec3(0,0,l*.94f),w*.59f,w*.6f,soot,14);
            rod(c+vec3(0,0,l*.69f),c+vec3(0,0,l),w*.77f,w*.6f,soot,12);
        };
        for(float s:{-1.f,1.f}) {
            // Tapered, cranked high wing. A trailing row of exposed flaps.
            for(int i=0;i<10;++i) {
                auto p=[&](int j,bool aft){return vec3(s*(1.15f+j*1.14f),-.08f*j+(j>7?(j-7)*.51f:0),-2.8f+.83f*j+(aft?8.f-.63f*j:0.f));};
                auto a=p(i,false),b=p(i+1,false),c=p(i+1,true),d=p(i,true);
                vec3 h(0,.84f-.067f*i,0);
                panel(a,b,c,d,grey); panel(a+h,b+h,c+h,d+h,i==8?signal:chalk);
                panel(a,b,b+h,a+h,i==8?chalk:soot);
                panel(d,c,c+h,d+h,soot);
                rod(d+vec3(0,0,.24f),c+vec3(0,0,.24f),.2f,.17f,i%3?soot:signal,6);
            }
            pod({s*4.12f,-.5f,.51f},1.27f,4.23f);
            pod({s*6.8f,-.51f,2.1f},.91f,3.8f);
            rod({s*2,.4f,-2},{s*3,.32f,7},1.02f,.56f,grey,8);
            for(float q:{-.09f,.09f}) {
                float x=s*3+q;
                panel({x,.3f,2},{x+s*.91f,3.7f,6},{x+s*.91f,3.77f,7.63f},{x,.48f,7.18f},q>0?signal:soot);
            }
            rod({s*1.38f,-1.2f,0},{s*1.38f,-1.21f,-5},.37f,.24f,soot);
            for(int j=0;j<4;++j) rod({s*1.38f,-1.21f,-4.f-j*.25f},{s*1.38f,-1.21f,-4.12f-j*.25f},.32f,.32f,signal);
        }
        oval({0,.42f,1},{2.54f,1.76f,6.17f},grey);
        oval({0,1.49f,-.18f},{1.36f,1.21f,3.4f},soot);
        rod({0,0,-2},{0,0,-4.7f},2.1f,1.84f,soot,20);
        annulus({0,0,-4.8f},1.6f,.19f,signal,30);
        rod({0,0,-4.8f},{0,0,-5.f},1.18f,1.14f,chalk,24);
        flush(hull);
        annulus({},.85f,.1f,signal,24);
        for(int i=0;i<8;i++){
            float a=tau*i/8;
            rod({.49f*cosf(a),.49f*sinf(a),0},{.9f*cosf(a+.43f),.9f*sinf(a+.43f),0},.17f,.09f,soot);
        }
        flush(iris);
        oval({},{.42f,.42f,.19f},signal);flush(flare);
        for(float s:{-1.f,1.f}){
            pod({s*1.77f,.3f,0},.65f,1.65f);
            panel({0,.26f,-1},{s*3.1f,.77f,.14f},{s*3.34f,.78f,1.24f},{0,.4f,1.3f},chalk);
            rod({s*1.16f,0,-.8f},{s*1.1f,0,1.54f},.19f,.17f,soot);
            for(int j=0;j<3;j++)
                oval({s*.69f,-.46f,.68f*j-.65f},{.32f,.39f,.48f},signal);
        }
        oval({},{.93f,.83f,1.56f},soot);
        rod({0,0,-.47f},{0,-.88f,-1.28f},.39f,.43f,signal,12);
        flush(bomber);
        annulus({},1.18f,.144f,chalk,18);
        for(int i=0;i<3;i++) {
            float a=tau*i/3;
            vec3 p(cosf(a),sinf(a),0);
            rod({},p*1.31f,.17f,.085f,soot);
            pod(p*1.19f,.27f,.78f);
        }
        oval({},{.61f,.61f,.52f},signal);flush(relay);
        rod({0,0,-.215f},{0,0,.215f},.125f,.125f,soot,8);flush(well);
        rod({0,.095f,-.19f},{0,.095f,.19f},.118f,.118f,signal,6);
        for(int j=-1;j<2;++j)rod({-.067f,.201f,j*.08f},{.067f,.201f,j*.08f},.01f,.01f,soot);
        flush(cover);
        rod({0,.085f,-.126f},{0,.085f,.126f},.079f,.079f,chalk,10);
        rod({0,.085f,-.063f},{0,.085f,.058f},.083f,.083f,signal,10);
        flush(module);
    }
};
HeavyArt &heavies(){ static HeavyArt art; return art; }
// A slotted crown around the mortar footprint rises before the front
// expands. Its two rails mark the actual skirt and crest in world space.
// This is an open cylinder, visually distinct from the EMP sphere.
void drawPressure(Renderer &r, const Enemy &e) {
    const bool warm = e.pattern == Enemy::Fuse;
    const float h = warm ? .16f + .38f * ease(1 - e.volley / 1.04f)
                         : .54f + .46f * ease(e.waveAge / Enemy::waveDelay);
    const float lo = Enemy::waveBottom, hi = lo + h * (Enemy::waveTop - lo);
    const float radius = e.radiusAt(e.waveAge);
    auto point = [&](int j, float height, float offset = 0) {
        const float a = j * .09817477f;
        return e.aim + vec3((radius + offset) * cosf(a), height, (radius + offset) * sinf(a));
    };
    auto face = [&](vec3 a, vec3 b, vec3 c, vec3 d, float ink) {
        for (auto v : {a, b, c, a, c, d})
            r.strip.push_back({v, {0, 1, 0}, {ink, 3, 0}});
    };
    for (int j = 0; j < 64; ++j) {
        if (warm && j % 4 >= 2)
            continue;
        const int k = j + 1;
        const float w = Enemy::waveWidth;
        // A horizontal rim remains visible from the wingsuit, while the
        // upright strips can be read from either side at deck height.
        face(point(j, hi, -w), point(j, hi), point(k, hi), point(k, hi, -w), j % 4 == 0 ? 0.f : 3.f);
        face(point(j, hi), point(j, hi, w), point(k, hi, w), point(k, hi), 2.f);
        face(point(j, hi), point(j, hi - .10f), point(k, hi - .10f), point(k, hi), 2.f);
        if (!warm)
            face(point(j, lo), point(k, lo), point(k, lo + .08f), point(j, lo + .08f), 3.f);
        if (j % 4 == 0)
            face(point(j, lo), point(k, lo), point(k + 1, hi), point(k, hi), 2.f);
    }
}
void drawHeavy(Renderer &r,const Enemy &e,mat4 m,float t){
    if (e.pattern == Enemy::Fuse || e.pattern == Enemy::Pressure)
        drawPressure(r, e);
    auto &a=heavies();
    bool boss=e.kind==Cathedral;
    if(e.kind==Relay){
        r.draw(a.relay,m*Z(t*1.4f));
        r.draw(a.iris,m*T({0,0,-.4f})*Z(-t*3.f));
    } else {
        r.draw(boss?a.hull:a.bomber,m);
        if(boss){
            r.draw(a.iris,m*T({0,0,-5.04f})*Z(t*(e.hp<15?4.7f:1.75f)));
            for(float s:{-1.f,1.f})
                r.draw(a.iris,m*T({s*4.12f,-.5f,-3.51f})*Z(t*10*s));
        }
    }
    if(e.hit>.02f || boss || e.locked)
        r.draw(a.flare,glm::scale(m*T({0,0,boss?-5.25f:e.kind==Relay?-.52f:-1.54f}),vec3(e.hit>.02f?1.95f:.84f)));
}
void drawHatch(Renderer &r,const Game &g,mat4 m) {
    auto &a=heavies();
    mat4 deck=T(g.missilePanel())*mat4(mat3(m))*Z(g.clinging?3.14159265f:0.f);
    float open=ease((g.panelProgress-.33f)/.22f);
    r.draw(a.well,deck);
    r.draw(a.cover,deck*T({-.12f,0,0})*Z(1.67f*open)*T({.12f,0,0}));
    if(!g.run.airburst)
        r.draw(a.module,deck*T({0,.23f*ease((g.panelProgress-.55f)/.45f),0}));
}
