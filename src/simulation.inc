// A curved chroma sweep, removable stage plates and a projection of the
// actual flight deck. Everything shares the room's linear depth buffer.
namespace {
struct Soundstage : market::Sculpture {
    Mesh shell, door;
    GLuint program;
    static constexpr Ink steel{1.23f,.69f}, enamel{2.51f,.53f}, rubber{.48f,.23f,4};
    static constexpr Ink screen{0,0,8}, light{3,0,9}, plateInk{1.69f,.42f,7};

    Soundstage() {
        program = shader(R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 tint;
uniform mat4 vp,model;
out vec3 localP,localN,w,n;
flat out vec3 style;
void main(){
    localP=position; localN=normal;
    w=(model*vec4(position,1.)).xyz;
    n=mat3(model)*normal;
    style=tint;
    gl_Position=vp*vec4(w,1.);
}
)", (std::string("#version 330 core\n")+materialGLSL+R"(
in vec3 w,n;
flat in vec3 style;
uniform vec3 camera, inks[4], mark;
uniform float pixel, fire;
uniform int projection;
uniform sampler2D plate;
out vec4 color;
void main(){
    vec3 N=normalize(n),V=normalize(camera-w);
    if(dot(V,N)<0.)N=-N;
    vec2 px=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    vec3 black=inks[0], white=inks[3], green=vec3(57.,190.,106.);
    float t=style.x, foil=0.;
    float wave=fire*5.+w.z-.4*w.y;
    float run=smoothstep(-.3,.3,wave);
    float edge=1.-smoothstep(.0,.13,abs(wave));
    if(projection==1){
        float scan=(fire-1.10)*1.6-w.y+.31;
        if(scan<0.) discard;
        t=1.1+dot(N,normalize(vec3(-.2,.9,.5)))+.43*style.x;
        t+=2.2*(1.-smoothstep(.02,.13,scan));
        foil=.47;
    }else if(style.y==8.){
        // Maintain a single sheet across the toe of the cyclorama.
        vec2 p=vec2(w.x,w.y-w.z);
        vec2 line=abs(fract(p+.5)-.5);
        vec2 width=max(fwidth(p),vec2(.0001));
        vec2 g=line/width;
        float grid=1.-smoothstep(.2,1.3,min(g.x,g.y));
        bool crosshair=min(line.x,line.y)<.013 && max(line.x,line.y)<.086;
        // Side lamps rake across the sweep, leaving a dark toe where
        // the floor turns upward. Broad banks reveal as the scan passes.
        float height=max(0.,4.18-w.y);
        float beam=abs(abs(w.x)-2.89+.31*height);
        float cone=1.-smoothstep(.65+.39*height,1.31+.46*height,beam);
        float pool=1.-smoothstep(1.3,6.2,length(vec2(w.x,w.y-2.)));
        t=1.36+.56*pool+(.36+.24*run)*cone+.27*run-.35*max(N.y,0.);
        t-=.24*exp(-abs(w.z+7.13)*2.1)*min(1.,height);
        if(w.z>0.) t=1.28-.31*grid;
        t+=grid*(.13+.34*run)+edge;
        if(crosshair && w.z<=0.) t=run>.5?3.:.72;
        foil=w.z>0.?0.:1.;
    }else if(style.y==9.){
        t=run>.5?3.:2.;
        foil=1.;
    }else{
        float grain=surfaceDetail(N,V,style,length(camera-w));
        float key=dot(N,normalize(vec3(-.41,.7,.53)));
        t+=style.z*(1.12*key-.59+grain);
        if(style.y==7.){
            t-=.62*step(.486,abs(fract(w.z*1.25)-.5));
            t-=.76*step(.49,abs(fract(w.x*.75)-.5));
            t-=1.51*(1.-smoothstep(.11,.38,length((w.xz-mark.xz)*vec2(.87,1.35))));
            foil=.17+.25*run;
        }
    }
    t=clamp(t,0.,3.);
    float d=floor(fract(t)*8.+.5);
    float f=texelFetch(plate,ivec2(vec2(d,3.)*8.+mod(px,8.)),0).r;
    float k=min(3.,floor(t)+step(.5,f));
    vec3 silver=mix(black,white,k/3.);
    vec3 chroma=k<2.?mix(black,green,k*.52):mix(green,vec3(184.,255.,204.),k-2.);
    color=vec4(mix(silver,chroma,foil)/255.,1.);
}
)").c_str());
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"normalMaps"),4);
        glUniform1i(glGetUniformLocation(program,"roughMaps"),5);
        // Twin pocket doors with ivory kick plates and diagonal louvres.
        box({.65f,1.3f,0},{1.30f,2.6f,.14f},steel);
        box({.62f,1.42f,.085f},{1.06f,1.9f,.09f},enamel);
        box({.092f,1.3f,.103f},{.105f,2.59f,.071f},rubber);
        for(int i=0;i<6;i++) {
            float x=.23f+.137f*i;
            panel({x,.71f,.135f},{x+.074f,.71f,.135f},{x+.16f,.84f,.135f},{x+.086f,.84f,.135f},soot);
        }
        box({.083f,1.37f,.149f},{.024f,1.59f,.028f},light);
        flush(door);

        panel({-8,-.086f,4},{8,-.086f,4},{8,-.086f,-7},{-8,-.086f,-7},screen);
        vec3 a(-8,-.086f,-7), across(16,0,0);
        for(int i=1;i<=16;i++) {
            float u=i*pi/32;
            vec3 b(-8,.914f-cosf(u),-7-sinf(u));
            panel(a,a+across,b+across,b,screen);
            a=b;
        }
        panel(a,a+across,{8,5.4f,-8},{-8,5.4f,-8},screen);
        box({0,5.53f,-2},{16,.26f,12},rubber);
        box({0,-.071f,.1f},{2.92f,.142f,7.44f},plateInk);
        // Reverse face of the threshold. Inset hose channels and the
        // warning teeth remain visible until the camera clears the lock.
        for(float s:{-1.f,1.f}) {
            for(int j=0;j<4;++j){
                float x=s*(1.71f+j*.877f);
                box({x,1.24f,.235f},{.77f,2.44f,.14f},steel);
                box({x,1.16f,.315f},{.63f,1.69f,.04f},rubber);
                for(float h:{.56f,1.81f}) {
                    box({x,h,.341f},{.59f,.04f,.04f},steel);
                    box({x,h+.07f,.345f},{.59f,.014f,.043f},chalk);
                }
                rod({x-.16f,1.69f,.36f},{x-.16f,.75f,.36f},.057f,.057f,enamel);
                rod({x+.16f,1.69f,.36f},{x+.16f,.75f,.36f},.057f,.057f,enamel);
                for(int k=0;k<6;k++)
                    box({x,2.08f+.055f*k,.32f},{.58f,.031f,.05f},soot);
            }
        }
        box({0,3.98f,0},{16,2.8f,.42f},rubber);
        box({0,2.64f,.21f},{2.98f,.19f,.36f},steel);
        box({0,2.63f,.41f},{1.67f,.037f,.024f},chalk);

        for(float s:{-1.f,1.f}) {
            box({4.625f*s,1.29f,0},{6.75f,2.58f,.40f},rubber);
            box({1.33f*s,1.24f,.167f},{.21f,2.51f,.46f},steel);
            box({1.23f*s,1.24f,.412f},{.045f,2.42f,.036f},chalk);
            box({s*8,2.67f,-4},{.16f,5.46f,8},screen);
            // Tracks carry the launch strip out into the volume.
            box({1.36f*s,.008f,.12f},{.117f,.031f,7.39f},steel);
            box({1.13f*s,.005f,.12f},{.043f,.01f,7.39f},chalk);
            for(int j=0;j<14;j++){
                float z=3.45f-.525f*j;
                box({1.365f*s,.029f,z},{.06f,.012f,.312f},light);
                box({1.22f*s,.012f,z},{.065f,.024f,.024f},soot);
            }
            // Overhead rails, three paired banks of flood lamps, and the
            // tension posts that hold the portable screen.
            box({s*2.88f,5.05f,-4},{.18f,.18f,8},steel);
            for(float z:{-1.6f,-4.32f,-7.21f}){
                vec3 top(s*2.88f,4.76f,z);
                box(top,{1.9f,.42f,.35f},soot);
                for(int i=-2;i<=2;++i){
                    vec3 p=top+vec3(i*.36f,0,.2f);
                    rod(p,p+vec3(0,-.09f,.09f),.14f,.155f,steel,16);
                    rod(p+vec3(0,-.09f,.09f),p+vec3(0,-.099f,.099f),.125f,.125f,chalk,16);
                }
            }
            for(float x:{4.77f,5.06f,7.56f}) {
                rod({s*x,-.12f,-7.26f},{s*x,5.25f,-7.26f},.055f,.055f,steel);
                for(int j=0;j<5;++j)
                    box({s*x,.56f+j,-7.2f},{.091f,.41f,.045f},light);
            }
            for(int j=0;j<9;++j)
                rod({4.77f*s,.37f+.5f*j,-7.26f},{5.06f*s,.87f+.5f*j,-7.26f},.025f,.025f,steel);
        }
        box({0,4.42f,-7.34f},{15.92f,.144f,.185f},steel);
        for(int i=-6;i<=6;++i)
            box({i*1.1f,4.42f,-7.23f},{.88f,.055f,.049f},light);
        flush(shell);
    }
    void draw(Renderer &r,float t,float count,vec3 actor) {
        glUseProgram(program);
        bindMaterials();
        inks(program,r);
        auto uni=[&](const char *name){return glGetUniformLocation(program,name);};
        glUniform1f(uni("fire"), count);
        glUniform3fv(uni("mark"),1,glm::value_ptr(actor));
        glUniform1i(uni("projection"),0);
        auto drawPart=[&](Mesh &obj,const mat4 &m) {
            glUniformMatrix4fv(uni("model"),1,GL_FALSE,glm::value_ptr(m));
            glBindVertexArray(obj.vao);
            glDrawArrays(GL_TRIANGLES,0,obj.n);
        };
        drawPart(shell,mat4(1));
        for(float s:{-1.f,1.f})
            drawPart(door,T({1.38f*s*ramp(t,.19f,1.18f),0,0})*glm::scale(mat4(1),vec3(s,1,1)));
        if(count>1.f) {
            glUniform1i(uni("projection"),1);
            float push=ramp(count,1.73f,3.04f);
            mat4 deck=T({0,1.22f+.094f*sinf(count*3),-5.31f})*
                Y(.59f*(1-push))*Z(-.126f*(1-push))*X(.096f);
            drawPart(r.planes[0],glm::scale(deck,vec3(.132f+.05f*push)));
        }
        glBindVertexArray(0);
    }
};
} // namespace

void drawSimulation(Renderer &r,const TrainingOffer &scene) {
    const float t=scene.walk, countdown=scene.countdown;
    static Soundstage stage;
    float aspect=float(r.w)/r.h;
    const float narrow=1-ramp(aspect,.6f,1.33f);
    float walk=beat(t,.53f,.89f,2.52f,2.95f);
    // Eight steps. Integrate the smooth start/finish ramps so the feet
    // retain a consistent stride through the doors.
    auto slide=[](float x,float a,float b) {
        float q=std::clamp((x-a)/(b-a),0.f,1.f);
        return (b-a)*q*q*q*(1-.5f*q)+max(0.f,x-b);
    };
    float advance=(slide(t,.53f,.89f)-slide(t,2.52f,2.95f))/2.025f;
    // Take two more steps to clear the flight path while the
    // projection rises. Turn the shoulders ahead of the first footfall.
    float aside=(slide(countdown,1.22f,1.39f)-slide(countdown,1.93f,2.1f))/.71f;
    float retreat=beat(countdown,1.22f,1.39f,1.93f,2.1f);
    walk+=retreat;
    float steps=advance*8+2.f*aside;
    float stride=sinf(pi*steps);
    float motion=ramp(t,.71f,3.43f);
    float ready=ramp(countdown,.04f,1.6f);
    float launch=ramp(countdown,2.08f,3.13f);
    float exit=ramp(t,2.18f,3.21f);
    vec3 guide(-.18f-.45f*advance-.11f*exit+.019f*walk*stride-.89f*aside,
               -walk*(.053f-.016f*stride*stride)-.085f*ramp(aside,.78f,.98f),1.39f-3.98f*advance+.32f*aside);
    float yaw=-pi*ramp(t,.24f,.83f)+.118f*walk+(pi+.39f)*ramp(t,2.52f,3.19f);
    yaw-=1.55f*beat(countdown,.99f,1.40f,1.93f,2.32f);
    float sway=beat(t,.91f,1.44f,2.8f,3.35f);
    r.eye={.168f-.22f*motion+.052f*ready+.02f*sway*sinf(t*6.2f),
           1.53f+.017f*sway*sinf(12.4f*t)+.006f*sinf(t*2.7f)+.19f*launch,
           3.13f-3.66f*motion-.45f*ready-1.11f*launch};
    float center=glm::mix(guide.x,-.14f-.22f*narrow,exit);
    vec3 focal(center,1.12f+.14f*motion,guide.z);
    focal=glm::mix(focal,vec3(0,1.43f,-5.27f),ready);
    float lens=1.097f+.26f*narrow+.082f*walk-.047f*launch;
    r.vp=glm::perspective(lens,aspect,.033f,30.f)*glm::lookAt(r.eye,focal,vec3(0,1,0));
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    stage.draw(r,t,countdown,guide);
    aurelia().lead(r,T(guide)*Y(yaw),t,steps,walk,countdown,scene);
    glDisable(GL_DEPTH_TEST);
}
