#include "room.hpp"
#include "briefing.hpp"
#include "packed.hpp"
#include "materials.hpp"
#include "itemgeometry.hpp"
#include <cstring>
#include <png.h>
#include <stdexcept>

INCLUDE_ASSET(aureliaData, "aurelia.xz");
INCLUDE_ASSET(lastFrame, "rookfall.png");

// The bundled desktop game passes the actual final view, including the
// selected skin and palette. Other platforms have a matching local plate.
static std::vector<unsigned char> board;
static unsigned boardWidth, boardHeight;
unsigned char *slipstreamBoard(unsigned width, unsigned height) {
    boardWidth = width;
    boardHeight = height;
    board.resize(size_t(width) * height * 4);
    return board.data();
}

namespace {
using namespace market;
constexpr float pi = tau * .5f;
float ramp(float t, float a, float b) {
    return ease((t - a) / (b - a));
}
float beat(float t, float a, float b, float c, float d) {
    return ramp(t, a, b) * (1 - ramp(t, c, d));
}
void inks(GLuint program, const Renderer &r) {
    auto &theme = r.theme();
    const vec3 rgb[] = {channels(theme.ink), channels(theme.shadow), channels(theme.accent),
                        channels(theme.paper)};
    glUniform3fv(glGetUniformLocation(program, "inks[0]"), 4, glm::value_ptr(rgb[0]));
    glUniform1f(glGetUniformLocation(program, "pixel"), r.h >= 970 ? 2 : 1);
    glUniform3fv(glGetUniformLocation(program, "camera"), 1, glm::value_ptr(r.eye));
    glUniformMatrix4fv(glGetUniformLocation(program, "vp"), 1, GL_FALSE, glm::value_ptr(r.vp));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r.plate);
}

// Adapted from the supplied Relia.glb. The packed skin starts with two
// counts and the 40 bind-space joint pivots, followed by 24-byte vertices,
// 16-bit indices and three RGB layers (two eyes and the face). The source
// weights, UVs and independent blink and smile morphs drive the performance.
struct Actor {
    GLuint program{}, vao{}, skin{}, faces{}, atlas{};
    int count = 0;
    vec3 joint[40];
    mat4 pose[40];
    Actor() {
        auto data = packed::expand(aureliaData, aureliaData_end);
        unsigned sizes[2];
        constexpr int layer = 768, stride = 24;
        if (data.size() < 8 + sizeof joint)
            throw std::runtime_error("Missing character rig");
        std::memcpy(sizes, data.data(), 8);
        std::memcpy(joint, data.data() + 8, sizeof joint);
        size_t bytes = size_t(sizes[0]) * stride, indices = size_t(sizes[1]) * 2;
        if (data.size() != 8 + sizeof joint + bytes + indices + layer * layer * 9)
            throw std::runtime_error("Invalid character rig");
        count = int(sizes[1]);
        auto *v = data.data() + 8 + sizeof joint;
        // Ivory horn pair. Each tip follows the head joint, with a swept
        // centreline and a dark split face to read in the three-ink print.
        struct Point {
            int16_t p[3];
            int8_t n[3], ink;
            uint8_t bone[2], weight, pad;
            uint16_t uv[2];
            int16_t shape[3];
        };
        static_assert(sizeof(Point) == stride);
        std::vector<Point> mesh(sizes[0]);
        std::memcpy(mesh.data(), v, bytes);
        std::vector<uint16_t> tris(sizes[1]);
        std::memcpy(tris.data(), v + bytes, indices);
        for (float side : {-1.f, 1.f}) {
            const int first = int(mesh.size());
            for (int j = 0; j <= 9; ++j) {
                float u = j / 9.f;
                const float radius = .162f * powf(1 - u, .77f) + .001f;
                vec3 centre(side * (.425f + .15f * u + .062f * sinf(pi * u)), 4.902f + .495f * u,
                            -.019f - .09f * u);
                for (int i = 0; i < 14; ++i) {
                    float a = 2 * pi * i / 14;
                    vec3 radial(cosf(a), 0, sinf(a));
                    vec3 p = centre + radius * radial;
                    Point vert{};
                    for (int q = 0; q < 3; ++q) {
                        vert.p[q] = int16_t(lroundf(p[q] * 6000));
                        vert.n[q] = int8_t(lroundf(radial[q] * 127));
                    }
                    vert.bone[0] = 5;
                    vert.weight = 255;
                    vert.ink = 7;
                    mesh.push_back(vert);
                    if (j) {
                        int k = first + (j - 1) * 14;
                        uint16_t l = uint16_t(k + i), r = uint16_t(k + (i + 1) % 14);
                        tris.insert(tris.end(),
                                    {l, uint16_t(l + 14), r, r, uint16_t(l + 14), uint16_t(r + 14)});
                    }
                }
            }
        }
        count = int(tris.size());
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &skin);
        glBindBuffer(GL_ARRAY_BUFFER, skin);
        glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(Point), mesh.data(), GL_STATIC_DRAW);
        auto attr = [](int n, int size, GLenum type, size_t offset) {
            glEnableVertexAttribArray(n);
            glVertexAttribPointer(n, size, type, GL_FALSE, stride, reinterpret_cast<const void *>(offset));
        };
        attr(0, 3, GL_SHORT, 0);
        attr(1, 4, GL_BYTE, 6);
        attr(2, 3, GL_UNSIGNED_BYTE, 10);
        attr(3, 2, GL_UNSIGNED_SHORT, 14);
        attr(4, 3, GL_SHORT, 18);
        glGenBuffers(1, &faces);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, faces);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, tris.size() * sizeof(uint16_t), tris.data(), GL_STATIC_DRAW);
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE1);
        glGenTextures(1, &atlas);
        glBindTexture(GL_TEXTURE_2D_ARRAY, atlas);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, layer, layer, 3, 0, GL_RGB, GL_UNSIGNED_BYTE,
                     v + bytes + indices);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glActiveTexture(GL_TEXTURE0);
        program = shader(R"(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec4 normalInk;
layout(location=2) in vec3 joints;
layout(location=3) in vec2 st;
layout(location=4) in vec3 shape;
uniform mat4 bone[40],vp,model;
uniform vec3 expression;
out vec3 localP,localN,w,n;
out vec2 uv;
flat out int kind;
void main(){
    kind=int(normalInk.w);
    mat4 m=model*(bone[int(joints.x)]*joints.z/255.+bone[int(joints.y)]*(1.-joints.z/255.));
    localP=point/6000.;
    if(kind>=3&&kind<=5)localP+=shape*(expression[kind-3]/30000.);
    if(kind==2||kind==6){
        float fringe=smoothstep(.22,.47,localP.z)*smoothstep(4.53,4.75,localP.y);
        localP.y-=fringe*(.128-.16*localP.x);
        localP.z+=fringe*.028;
    }
    localN=normalInk.xyz/127.;
    w=(m*vec4(localP,1.)).xyz;
    n=mat3(m)*localN;
    uv=st/65535.;
    gl_Position=vp*vec4(w,1.);
}
)",
                         (std::string("#version 330 core\n") + materialGLSL + R"(
in vec3 w,n;
in vec2 uv;
flat in int kind;
out vec4 color;
uniform sampler2D plate;
uniform sampler2DArray face;
uniform vec3 camera,inks[4];
uniform vec3 expression;
uniform float pixel;
uniform vec3 voice;
uniform vec2 gaze;
void main(){
    vec3 N=normalize(n),V=normalize(camera-w);
    if(dot(V,N)<0.)N=-N;
    float rim=abs(dot(V,N));
    float light=dot(N,normalize(vec3(-.25,.78,.62)));
    vec3 detail=vec3(1.,4.,.4);
    float t=.05+.29*max(0.,light);
    if(kind==7){
        t=localN.x<.18&&rim>.23?3.:0.;
        detail.z=0.;
    }else if(kind==2||kind==6){
        detail=vec3(2.,2.,.25);
        t=1.68+.34*smoothstep(-.46,.22,light)+.47*smoothstep(.75,1.,light);
        if(kind==6)t-=.33;
    }else if(kind>=3&&kind<=5){
        detail.z=0.;
        vec3 texel=texture(face,vec3(uv,float(kind-3))).rgb;
        t=3.*smoothstep(.24,.63,texel.g)-.19*(1.-smoothstep(-.72,.1,light));
        t-=min(.86,max(0.,texel.r-texel.g)*6.);
        // The glints stay on the curved eye plates and disappear under
        // the lids. Their offset leads the glance before her head follows.
        if(kind!=5 && localP.z>.26 && t<.24 && expression[kind-3]<.72){
            vec2 glint=localP.xy-vec2(kind==3?.285:-.171,4.418)-gaze;
            glint.y+=.038*expression[kind-3];
            if(max(abs(glint.x),abs(glint.y))<.015)t=3.;
        }
        if(kind==5&&localP.z>.31){
            vec2 lip=localP.xy-vec2(.004,4.145);
            // Feather out the painted resting line on the original mesh.
            float lipMask=length(lip/vec2(.174,.11));
            t=mix(t,3.,1.-smoothstep(.76,1.,lipMask));
            float x=lip.x/((.115+expression.z*.018)*voice.x);
            if(abs(x)<1.){
                float arc=1.-x*x;
                float smile=(.009+.021*expression.z)*(1.-.86*voice.z);
                float y=lip.y-smile*x*x+(.004+.012*voice.y)*x*(1.-voice.z);
                float edge=mix(arc,sqrt(arc),voice.z);
                float top=(.008+voice.y*.021)*edge;
                float bottom=-(.009+voice.y*.060)*edge;
                if(y<=top&&y>=bottom){
                    t=0.;
                    if(voice.y>.21&&voice.z<.52&&abs(x)<.84&&y>top-.023*voice.y-.005&&y<top-.005)t=3.;
                    if(voice.y>.52&&y<bottom+.016*(1.-3.*x*x)&&y>bottom+.003)t=1.7;
                }
            }
        }
    }
    t+=.27*surfaceDetail(N,V,detail,length(camera-w));
    if(kind<3||kind==6||kind==5)t*=smoothstep(.075,.20,rim);
    if(kind==0)t+=.6*(1.-smoothstep(.12,.33,rim));
    t=clamp(t,0.,3.);
    vec2 xy=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    float d=floor(fract(t)*8.+.5);
    float dotInk=texelFetch(plate,ivec2(vec2(d,3.)*8.+mod(xy,8.)),0).r;
    // Dither shadow into the accent using the same three inks as the dungeon.
    if(t<2.){
        float dots=floor(t*4.+.5);
        dotInk=texelFetch(plate,ivec2(vec2(dots,3.)*8.+mod(xy,8.)),0).r;
        t=2.*step(.5,dotInk);
    }else t=clamp(floor(t)+step(.5,dotInk),2.,3.);
    color=vec4(inks[int(t)]/255.,1.);
}
)")
                             .c_str());
        glUseProgram(program);
        for (auto pair : {std::pair{"face", 1}, std::pair{"normalMaps", 4}, std::pair{"roughMaps", 5}})
            glUniform1i(glGetUniformLocation(program, pair.first), pair.second);
    }
    // Width, lower lip travel and lip rounding, keyed at syllable centres.
    // The small closures between vowels are as important as the open poses.
    static vec3 speech(float t, bool greet) {
        struct Key {
            float at;
            char sound;
        };
        constexpr Key orders[] = {
            {5.96f, '-'},  {6.09f, 'e'},  {6.23f, 'l'},  {6.39f, 'o'},  {6.56f, '-'}, // hello
            {6.86f, 'a'},  {7.04f, 'l'},  {7.21f, 'e'},  {7.36f, 'l'},  {7.55f, '-'},  {10.77f, '-'},
            {10.88f, 'u'}, {11.07f, 'l'}, {11.22f, 'e'}, {11.38f, 'a'}, {11.54f, 's'}, {11.72f, 'e'},
            {11.86f, 's'}, {12.02f, 'e'}, {12.14f, 'm'}, {12.24f, 'a'}, {12.43f, 'l'}, {12.66f, 'o'},
            {12.83f, 'm'}, {12.96f, 'e'}, {13.1f, 'f'},  {13.25f, 'o'}, {13.4f, 's'},  {13.57f, 'a'},
            {13.76f, '-'}, {14.19f, '-'}, {14.29f, 'a'}, {14.5f, 'e'},  {14.61f, 'l'}, {14.76f, 'u'},
            {14.95f, 's'}, {15.09f, 'e'}, {15.23f, 'l'}, {15.41f, 'i'}, {15.53f, 'l'}, {15.7f, 'e'},
            {15.82f, 'm'}, {15.94f, 'i'}, {16.09f, 'a'}, {16.22f, 'm'}, {16.38f, '-'}};
        constexpr Key aboard[] = {{2.8f, '-'},   {2.92f, 'a'},  {3.09f, 'u'},  {3.31f, 'o'},  {3.54f, '-'},
                                  {3.7f, 'm'},   {3.8f, 'u'},   {3.94f, 'l'},  {4.09f, 'i'},  {4.23f, 'l'},
                                  {4.37f, 'e'},  {4.52f, 'm'},  {4.66f, 'i'},  {4.78f, 'a'},  {4.91f, 'm'},
                                  {5.08f, 'i'},  {5.31f, '-'},  {7.9f, '-'},   {8.07f, 'a'},  {8.24f, 's'},
                                  {8.37f, 'm'},  {8.5f, 'e'},   {8.63f, 'f'},  {8.77f, 'o'},  {9.01f, 'u'},
                                  {9.22f, 'm'},  {9.41f, 'e'},  {9.61f, 'l'},  {9.82f, 'a'},  {10.03f, 'l'},
                                  {10.32f, 'e'}, {10.61f, 'm'}, {10.85f, '-'}, {11.4f, '-'},  {11.54f, 'e'},
                                  {11.68f, 'l'}, {11.83f, 'o'}, {12.00f, '-'}, {12.18f, 'a'}, {12.34f, 'l'},
                                  {12.55f, 'e'}, {12.76f, 'l'}, {13.02f, '-'}};
        auto pose = [](char c) -> vec3 {
            switch (c) {
            case 'a':
                return {1.02f, .97f, .15f};
            case 'i':
                return {1.06f, .28f, .0f};
            case 'e':
                return {1.12f, .55f, .01f};
            case 'o':
                return {.61f, .83f, .92f};
            case 'u':
                return {.49f, .44f, 1.f};
            case 's':
                return {1.f, .17f, 0.f};
            case 'l':
                return {.88f, .34f, .19f};
            case 'f':
                return {.87f, .11f, .07f};
            case 'm':
                return {.84f, 0.f, .03f};
            default:
                return {1.f, 0.f, 0.f};
            }
        };
        auto sample = [&](auto &line) {
            for (size_t i = 1; i < std::size(line); ++i) {
                auto a = line[i - 1], b = line[i];
                if (t <= b.at)
                    return glm::mix(pose(a.sound), pose(b.sound), ramp(t, a.at, b.at));
            }
            return pose('-');
        };
        return greet ? sample(orders) : sample(aboard);
    }
    static vec3 briefingMouth(const TrainingOffer &o) {
        if(o.speaking() && o.visible()) {
            const char c=o.page().words[o.visible()-1];
            const bool round=c=='u' || c=='o';
            if(c>='A') return {round?.67f:1.f,.31f+.25f*sinf(o.elapsed*31.f),round?.85f:.07f};
        }
        return {1,0,0};
    }
    void perform(Renderer &r, const mat4 &base, float t, bool greet, const TrainingOffer *scene=nullptr) {
        float wake = greet ? ramp(t, 4.55f, 5.25f) : 1.f;
        float glance = greet ? beat(t, 8.35f, 9.23f, 9.8f, 10.48f) : 0;
        float look = greet ? beat(t, 8.03f, 8.23f, 9.48f, 9.75f) : beat(t, 5.35f, 5.61f, 7.03f, 7.34f);
        float query = greet ? beat(t, 9.22f, 9.64f, 10.02f, 10.68f) : beat(t, 6.29f, 6.71f, 7.05f, 7.67f);
        float hip = greet ? ramp(t, 8.49f, 9.31f) : ramp(t, 6.96f, 7.89f);
        float offer = greet ? beat(t, 10.49f, 11.51f, 13.43f, 14.4f) : beat(t, 3.37f, 4.27f, 5.63f, 6.64f);
        float insist = greet ? beat(t, 13.73f, 14.64f, 16.22f, 16.84f) : 0;
        float emphasis =
            offer * (greet ? beat(t, 12.42f, 12.68f, 12.77f, 13.25f) : beat(t, 4.59f, 4.86f, 4.99f, 5.4f));
        float nod =
            greet ? 0
                  : .18f * beat(t, 2.72f, 3.11f, 3.16f, 3.57f) + .114f * beat(t, 9.55f, 9.86f, 9.94f, 10.46f);
        float grin = greet ? ramp(t, 5.16f, 5.85f) - .71f * ramp(t, 7.77f, 8.77f) + .44f * offer +
                                 .52f * ramp(t, 15.92f, 16.54f)
                           : .73f;
        float lift = greet ? beat(t, 5.18f, 6.12f, 7.44f, 8.82f) : 0;
        float windup = greet ? beat(t, 5.03f, 5.24f, 5.24f, 5.53f) : 0;
        float flick = greet ? beat(t, 5.86f, 6.21f, 7.15f, 7.7f) * sinf((t - 5.86f) * 10.15f) : 0;
        float blink = greet ? beat(t, 4.99f, 5.06f, 5.10f, 5.20f) + beat(t, 8.11f, 8.18f, 8.22f, 8.33f)
                            : beat(fmodf(t, 3.8f), 1.48f, 1.56f, 1.59f, 1.71f);
        if (greet)
            blink += beat(t, 10.01f, 10.08f, 10.12f, 10.27f) + beat(t, 13.77f, 13.87f, 13.96f, 14.13f) +
                     beat(t, 16.23f, 16.31f, 16.35f, 16.47f);
        float wink = greet ? beat(t, 6.62f, 6.78f, 7.12f, 7.31f) : 0.f;
        vec3 mouth = speech(t, greet);
        if(scene) {
            using B=TrainingOffer;
            const auto &o=*scene;
            const float a=o.elapsed;
            const float rest=o.choice()?1.f:beat(a,0,.32f,o.page().seconds-.32f,o.page().seconds);
            const bool concerned=o.line>=B::Refuse && o.line<=B::Farewell;
            const float nodTime=a+(o.line==B::Respect?.2f:0.f);
            wake=1.f;
            hip=.63f;
            glance=0;
            wink=o.line==B::Exactly ? beat(a,.11f,.25f,.54f,.72f) : 0;
            blink=beat(fmodf(t,3.83f),1.1f,1.19f,1.22f,1.32f);
            look=.11f*sinf(t*1.05f);
            query=(o.line==B::Training || o.line==B::Session)?.78f*rest:0;
            grin=concerned?.07f:.47f+.44f*wink;
            lift=o.line==B::Greeting?beat(a,.37f,.93f,2.1f,2.69f):0;
            windup=flick=0;
            offer=(o.line==B::WarmUp || o.line==B::Rewind || o.line==B::Offer || o.choice())?.88f*rest:0;
            insist=(o.line==B::Mission || o.line==B::PartWays)?.78f*rest:0;
            emphasis=o.line==B::Rewind?beat(a,.42f,.77f,.88f,1.31f):0;
            nod=(o.line==B::Wonderful || o.line==B::Respect || o.line==B::Farewell)
                ?.12f*beat(nodTime,.1f,.42f,.5f,.88f):0;
            // Keep the mouth aligned with the actual caption pace, including
            // punctuation holds and player fast-forward.
            mouth=briefingMouth(o);
        }
        const float talk = mouth.y;
        auto bend = [&](int child, int parent, mat4 turn) {
            pose[child] = pose[parent] * T(joint[child]) * turn * T(-joint[child]);
        };
        auto limb = [&](int child, int parent, mat4 turn) {
            // Preserve the wrist and elbow contact points as the palm rolls.
            vec3 centre = vec3(pose[parent] * glm::vec4(joint[child], 1));
            pose[child] = T(centre) * turn * T(-joint[child]);
        };
        std::fill_n(pose, 40, mat4(1));
        float breath = sinf(t * 2.7f);
        float tilt = .05f + .13f * lift - .055f * windup + .014f * breath - .17f * glance - .15f * query - .123f * offer +
                     .07f * insist;
        bend(2, 1,
             Z(.044f + .038f * lift - .076f * offer + .023f * glance) * X(.015f * breath + .135f * insist));
        bend(3, 2,
             Y(-.085f - .12f * lift - .18f * glance - .09f * offer) *
                 X(.043f + .014f * breath - .05f * offer));
        bend(4, 3, Y(.09f));
        bend(5, 4,
             Z(tilt) * Y(.13f * lift - .33f * (1 - wake) - .43f * glance + .09f * offer) *
                 X(.085f + .08f * wink + .027f * talk + .162f * glance - .086f * insist + .056f * emphasis +
                   nod));
        for (int k : {6, 7})
            bend(k, 5, Z(.044f * sinf(t * 4.6f) + .063f * flick) * X(.05f * tilt));
        bend(8, 3, Z(.02f * breath));
        // Her knuckles settle under her chin while Sova is speaking. Lead
        // with the elbow and release the fingers before the next gesture.
        float listen = greet ? beat(t, 7.88f, 8.65f, 9.96f, 10.64f) : beat(t, 5.63f, 6.37f, 7.19f, 7.86f);
        if(scene) listen=scene->page().sova ? beat(scene->elapsed,0,.45f,scene->page().seconds-.39f,scene->page().seconds) : 0;
        bend(9, 8,
             Y(glm::mix(.21f + .24f * offer, 1.31f, listen)) *
                 Z(glm::mix(.74f - .32f * offer, .40f, listen)));
        limb(10, 9,
             Y(glm::mix(.4f + .32f * offer, -.82f, listen)) *
                 Z(glm::mix(1.21f - 2.37f * offer - .15f * emphasis, 4.25f, listen)));
        limb(11, 10,
             Y(glm::mix(.17f - .22f * offer, .25f, listen)) *
                 Z(glm::mix(.96f - 1.48f * offer - .2f * emphasis, 3.79f, listen)) *
                 X(glm::mix(-.48f - .47f * offer, -.2f, listen)));
        bend(20, 3, Z(.04f * lift));
        bend(21, 20, Y(-.26f) * Z(-.64f + .89f * lift - .1f * windup + .46f * hip));
        limb(22, 21, Y(-.40f + 1.31f * hip) * Z(-.92f + 2.65f * lift + .06f * flick - 1.30f * hip));
        limb(23, 22,
             Y(.36f * hip) * Z(-1.68f + 3.16f * lift + .21f * flick - .43f * hip) *
                 X(-.53f - 1.04f * lift - .38f * hip) * Z(.49f));
        for (int b : {11, 23}) {
            float spread = b == 23 ? lift : offer;
            for (int j = 0; j < 4; j++) {
                int k = b + 1 + 2 * j;
                bend(k, b,
                     Y((j - 1) * (b == 23 ? .13f : -.23f) * spread) * Z(j == 3 ? 0.f : -.16f * (1 - spread)));
                bend(k + 1, k, Z(-.14f * (1 - spread) - (b == 11 ? 1.26f * listen : 0)));
            }
        }
        // A planted stance, toe out on the weight-bearing side.
        for (int leg : {32, 36}) {
            float side = leg == 32 ? -1.f : 1.f;
            bend(leg, 1, Z(.08f * side));
            bend(leg + 1, leg, X(.025f * side));
            bend(leg + 2, leg + 1, Y(.21f * side) * Z(-.08f * side));
            pose[leg + 3] = pose[leg + 2];
        }
        submit(r,base,blink,wink,listen,grin,look,offer,query,mouth);
    }
    // The instructor has her own blocking. Keep the two story performances
    // and their dialogue keys independent of the simulator's timeline.
    void lead(Renderer &r, const mat4 &base, float t, float steps, float walk, float start, const TrainingOffer &scene) {
        const float arrive = ramp(t,2.52f,3.21f);
        const float swing = sinf(pi*steps)*walk, breathe = sinf(2.61f*t);
        const float point = beat(t,.02f,.36f,.51f,.97f) + beat(start,-.01f,.51f,1.63f,2.13f);
        const float shift = .044f*swing + .025f*arrive;
        auto bend = [&](int k,int parent,mat4 rot) {
            pose[k]=pose[parent]*T(joint[k])*rot*T(-joint[k]);
        };
        std::fill_n(pose,40,mat4(1));
        bend(2,1,Z(shift)*Y(.14f*swing));
        bend(3,2,X(.08f*walk+.016f*breathe)*Y(-.21f*point));
        bend(4,3,Y(.11f*arrive));
        bend(5,4,Y(-.42f*beat(t,.08f,.32f,.48f,.78f)+.74f*beat(t,2.27f,2.62f,2.82f,3.3f)+.22f*point)
             *Z(.069f*arrive-.036f*swing)*X(.06f+.023f*breathe+.14f*beat(start,0,.2f,.25f,.53f)));
        for(int k:{6,7}) bend(k,5,Z(.044f*sinf(t*5.f)-.062f*swing));
        for(int side:{-1,1}) {
            const int arm=side<0?8:20, leg=side<0?32:36;
            const float reach=side>0?point:0.f;
            const float gait=side*cosf(pi*steps)*walk;
            bend(arm,3,Z(.019f*breathe));
            bend(arm+1,arm,X(.41f*gait-.43f*reach)*Z(side*(-.89f+.67f*reach)));
            bend(arm+2,arm+1,X(-.26f-.26f*reach)*Z(.13f*side));
            bend(arm+3,arm+2,X(-.29f)*Z(.10f*side*reach));
            for(int j=0;j<4;++j){
                int k=arm+4+2*j;
                bend(k,arm+3,Z(-.22f*side*(1-reach)));
                bend(k+1,k,Z(-.18f*side*(1-reach)));
            }

            // Solve each knee from its ankle. Travel backwards at deck
            // speed during support, lifting the boot only on the return.
            float u=fmodf(steps+(side<0?1.f:0.f),2.f);
            float lift=u<1?0.f:sinf(pi*(u-1));
            float z=(u<1?.5f-u:ease(u-1)-.5f)*1.43f*walk;
            float down=2.06f-walk*(.156f+.32f*lift);
            float k=acosf(std::clamp((down*down+z*z-.98f*.98f-1.08f*1.08f)/(2*.98f*1.08f),-1.f,1.f));
            float thigh=-atan2f(z,down)-atan2f(1.08f*sinf(k),.98f+1.08f*cosf(k));
            bend(leg,1,Z(side*.075f)*X(thigh));
            bend(leg+1,leg,X(k));
            bend(leg+2,leg+1,X(-thigh-k+.14f*lift*walk)*Z(-side*.075f)*Y(side*.12f));
            pose[leg+3]=pose[leg+2];
        }
        float blink=beat(fmodf(t+.73f,3.43f),.88f,.95f,.99f,1.09f);
        submit(r,base,blink,0,0,.59f,0,point,0,briefingMouth(scene));
    }
    void submit(Renderer &r, const mat4 &base, float blink, float wink, float listen, float grin,
                float look, float offer, float query, vec3 mouth) {
        glUseProgram(program);
        bindMaterials();
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D_ARRAY, atlas);
        inks(program, r);
        auto loc = [&](const char *name) { return glGetUniformLocation(program, name); };
        glUniformMatrix4fv(loc("model"), 1, GL_FALSE, glm::value_ptr(glm::scale(base, vec3(.35f))));
        glUniformMatrix4fv(loc("bone[0]"), 40, GL_FALSE, glm::value_ptr(pose[0]));
        glUniform3f(loc("expression"), max(blink, max(wink, .56f * listen)), max(blink, .56f * listen), grin);
        glUniform2f(loc("gaze"), -.068f * look - .019f * offer, -.033f * look + .013f * query);
        glUniform3f(loc("voice"), mouth.x, mouth.y, mouth.z);
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr);
        glBindVertexArray(0);
        glUseProgram(r.prog);
    }
};
Actor &aurelia() {
    static Actor actor;
    return actor;
}

// The screen is a physical panel in the room. Frame zero projects exactly
// onto the viewport so the last Rookfall shot can continue across executables.
constexpr float screenY = 1.15f;
struct Quarters : Sculpture {
    Mesh set, monitor, door, tag;
    GLuint program{}, frame{}, lcd{};
    void updateBoard() {
        png_image img{};
        std::vector<unsigned char> data;
        if (!board.empty()) {
            img.width = boardWidth;
            img.height = boardHeight;
            data.swap(board);
            size_t stride = img.width * 4;
            for (unsigned row = 0; row < img.height / 2; ++row) {
                auto a = data.begin() + row * stride;
                std::swap_ranges(a, a + stride, data.begin() + (img.height - 1 - row) * stride);
            }
        } else {
            img.version = PNG_IMAGE_VERSION;
            if (!png_image_begin_read_from_memory(&img, lastFrame, lastFrame_end - lastFrame))
                throw std::runtime_error("Missing Rookfall still");
            img.format = PNG_FORMAT_RGBA;
            data.resize(PNG_IMAGE_SIZE(img));
            if (!png_image_finish_read(&img, nullptr, data.data(), 0, nullptr))
                throw std::runtime_error("Invalid Rookfall still");
        }
        glActiveTexture(GL_TEXTURE0);
        if (!frame)
            glGenTextures(1, &frame);
        glBindTexture(GL_TEXTURE_2D, frame);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     data.data());
        png_image_free(&img);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    Quarters() {
        updateBoard();
        lcd = shader(R"(#version 330 core
layout(location=0) in vec3 position;
out vec2 uv;
uniform mat4 vp;
void main(){
    gl_Position=vp*vec4(position,1.);
    uv=.5+(position.xy-vec2(0.,1.15))/vec2(.72,-.405);
}
)",
                     R"(#version 330 core
uniform sampler2D screen;
uniform float pull;
in vec2 uv;
out vec4 color;
void main(){
    vec3 glass=texture(screen,uv).rgb;
    float streak=1.-smoothstep(.0,.14,abs(uv.x+.39*uv.y-.25));
    color=vec4(glass+vec3(pull*(.039+.046*streak)),1.);
}
)");
        program = shader(R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 tint;
uniform mat4 vp,model;
out vec3 localP,localN,w,n;
flat out vec3 style;
void main(){
    localP=position;
    localN=normal;
    w=(model*vec4(position,1.)).xyz;
    n=mat3(model)*normal;
    style=tint;
    gl_Position=vp*vec4(w,1.);
}
)",
                         (std::string("#version 330 core\n") + materialGLSL + R"(
in vec3 w,n;
flat in vec3 style;
uniform vec3 camera,inks[4];
uniform sampler2D plate;
uniform float pixel,house;
out vec4 color;
void main(){
    vec3 N=normalize(n),V=normalize(camera-w);
    if(dot(V,N)<0.)N=-N;
    vec3 object=style;
    float t=object.x;
    float grain=surfaceDetail(N,V,object,length(camera-w));
    // Raking light from the half-open venetian blinds. The wood grain
    // and light slats sit in the room, the press pattern stays on paper.
    if(style.z>.01){
        float band=w.y+.24*w.x-.38*w.z;
        if(w.y<.781f&&w.y>.777f){
            t-=.84*(1.-smoothstep(.049,.084,distance(w.xz,vec2(-.43,.21))));
            t-=.69*(1.-smoothstep(.084,.137,distance(w.xz,vec2(-.61,-.028))));
            t-=.68*(1.-smoothstep(.094,.159,distance(w.xz,vec2(.565,.013))));
            t-=.62*(1.-smoothstep(.094,.199,length(w.xz*vec2(.74,1.25)-vec2(.03,-.05))));
        }
        float window=1.-smoothstep(.61,.7,abs(band-1.42));
        float daylight=window*(.19+.81*smoothstep(.15,.26,abs(fract(band*7.1)-.5)));
        float spot=1.-smoothstep(.04,.65,distance(w,vec3(-.57,1.08,-.01)));
        float key=dot(N,normalize(vec3(-.81,.51,.29)));
        float direct=dot(N,normalize(vec3(.32,.68,-.06)-w+vec3(-.91,.54,.11)));
        float lit=.85*max(0.,key)*daylight+.72*max(0.,direct)*spot;
        t+=style.z*(1.79*lit+.64*key-.81+grain);
        if(style.y==6.){
            vec2 g=abs(N.x)>.65 ? localP.zy:localP.xz;
            g.y+=.003*sin(19.*g.x+4.*sin(18.*g.y))+.0009*sin(g.x*71.);
            t+=.077*sin(545.*g.y)+.066*cos(1450.*g.y+2.*g.x);
        }
        t-=(1.-smoothstep(.015,.14,dot(N,V)))*.57;
    }
    t=clamp(t,0.,3.);
    vec2 px=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    float d=floor(fract(t)*8.+.5);
    float f=texelFetch(plate,ivec2(vec2(d,style.y==4.?4.:3.)*8.+mod(px,8.)),0).r;
    float k=floor(t)+step(.5,f);
    // Warm grey surroundings keep the actress and the inked marks distinct.
    vec3 room=mix(inks[0],inks[3],k*.31);
    vec3 hue=inks[clamp(int(k),0,3)];
    color=vec4(mix(room,hue,style.y==5.?1.:.09)*(house/255.),1.);
}
)")
                             .c_str());
        glUseProgram(program);
        for (auto pair : {std::pair{"normalMaps", 4}, std::pair{"roughMaps", 5}})
            glUniform1i(glGetUniformLocation(program, pair.first), pair.second);
        panel({-.36f, screenY - .2025f, 0}, {.36f, screenY - .2025f, 0}, {.36f, screenY + .2025f, 0},
              {-.36f, screenY + .2025f, 0}, chalk);
        flush(monitor);
        buildDoor();
        flush(door);
        pass();
        flush(tag);
        console();
        walls();
        flush(set);
    }

    static constexpr Ink steel{1.14f, .73f, 3}, paper{2.83f, .21f, 3}, pine{1.54f, .64f, 6}, red{2.f, 0.f, 5},
        rubber{.46f, .33f, 4};
    void line(vec3 a, vec3 b, float radius, Ink k) { rod(a, b, radius, radius, k); }
    void cable(vec3 a, vec3 b, vec3 c, float radius, Ink k) {
        vec3 p = a;
        for (int i = 1; i <= 16; i++) {
            float s = i / 16.f;
            vec3 q = (1 - s) * (1 - s) * a + 2 * s * (1 - s) * b + s * s * c;
            line(p, q, radius, k);
            p = q;
        }
    }
    void disc(vec3 p, float radius, Ink k, float depth = .001f) {
        rod(p - vec3(0, 0, depth), p, radius, radius, k, 40);
    }
    void eclipse(vec3 p, float r) {
        disc(p, r, red);
        disc(p + vec3(.11f * r, .04f * r, .001f), r * .9f, soot);
        for (int i = 0; i < 20; i++) {
            float a = tau * i / 20;
            vec3 d(sinf(a), cosf(a), 0);
            line(p + d * (r * 1.11f), p + d * (r * (i % 5 == 0 ? 1.52f : 1.28f)), r * .034f, red);
        }
    }
    void stroke(vec3 p, float h, const char *label, Ink k) {
        // Narrow single-stroke stamp used by the quartermaster's pass.
        for (; *label; label++, p.x += .85f * h) {
            const char *path = "";
            switch (*label) {
            case 'S':
                path = "340402323000";
                break;
            case 'O':
                path = "0030340400";
                break;
            case 'V':
                path = "04102034";
                break;
            case 'A':
                path = "00043430 0232";
                break;
            case 'D':
                path = "00042433312000";
                break;
            case 'E':
                path = "34040030 0222";
                break;
            case 'T':
                path = "0434 1410";
                break;
            case 'I':
                path = "0030 1014 0434";
                break;
            case 'N':
                path = "00043034";
                break;
            case 'Y':
                path = "041234 1210";
                break;
            case 'F':
                path = "000434 0222";
                break;
            }
            vec3 a = p;
            bool pen = false;
            for (; *path;) {
                if (*path == ' ') {
                    pen = false;
                    path++;
                    continue;
                }
                vec3 b = p + vec3((path[0] - '0') * .184f, (path[1] - '0') * .25f, 0) * h;
                if (pen)
                    line(a, b, .074f * h, k);
                a = b;
                pen = true;
                path += 2;
            }
        }
    }
    void pass() {
        box({0, -.055f, 0}, {.172f, .111f, .008f}, soot);
        box({0, -.054f, .004f}, {.16f, .098f, .003f}, chalk);
        box({-.046f, -.049f, .006f}, {.055f, .065f, .002f}, soot);
        eclipse({-.046f, -.048f, .0076f}, .018f);
        box({.034f, -.026f, .006f}, {.078f, .016f, .002f}, red);
        stroke({-.002f, -.031f, .008f}, .0105f, "DESTINY", soot);
        stroke({-.004f, -.063f, .008f}, .023f, "SOVA", soot);
        stroke({-.004f, -.085f, .008f}, .014f, "SF", soot);
        for (int j = 0; j < 20; j++)
            box({.024f + .0025f * j, -.08f, .006f}, {j % 3 ? .0011f : .002f, .017f, .002f}, soot);
        box({0, -.004f, .007f}, {.032f, .012f, .004f}, rubber);
        line({-.01f, .009f, 0}, {.01f, .009f, 0}, .005f, steel);
        box({0, .007f, .003f}, {.021f, .017f, .004f}, steel);
    }

    void console() {
        // Split oak planks and the shallow tray that catches the leads.
        box({0, .74f, .16f}, {1.78f, .05f, .82f}, soot);
        for (int i = 0; i < 6; i++)
            box({0, .771f, -.176f + i * .136f}, {1.78f, .018f, .134f}, pine);
        for (float x : {-.84f, .84f})
            for (float z : {-.18f, .51f})
                box({x, .35f, z}, {.06f, .74f, .06f}, steel);
        box({0, .785f, .362f}, {.805f, .009f, .35f}, rubber);
        box({0, .79f, .506f}, {.794f, .001f, .002f}, wood);
        box({-.072f, .801f, .345f}, {.44f, .023f, .162f}, soot);
        for (int j = 0; j < 6; j++) {
            float z = .277f + j * .026f;
            for (int i = 0; i < 17; i++) {
                if (j == 5 && i >= 4 && i < 10)
                    continue;
                bool space = (j == 5 && i == 10);
                float x = -.072f + (i - 8) * .025f - (space ? .075f : 0);
                Ink key = (j == 0 && i == 0) || (j == 3 && i == 14)
                              ? red
                              : (i >= 15 || i == 0 || j == 0 ? steel : paper);
                box({x, .819f, z}, {space ? .171f : .021f, .017f, .021f}, key);
                if (!space)
                    box({x - .003f, .8276f, z - .004f}, {.006f, .0006f, .002f}, soot);
            }
        }
        cable({-.216f, .805f, .273f}, {-.36f, .784f, .196f}, {-.156f, .788f, -.29f}, .003f, soot);
        cable({.297f, .795f, .314f}, {.185f, .789f, .12f}, {.38f, .792f, -.21f}, .003f, soot);
        oval({.297f, .802f, .365f}, {.04f, .026f, .061f}, soot, 16);
        for (float x : {.281f, .313f})
            oval({x, .817f, .355f}, {.015f, .012f, .043f}, steel, 14);
        line({.294f, .823f, .335f}, {.30f, .823f, .335f}, .01f, red);
        // Chunky stand, vented shell, status lights, webcam with tape.
        box({0, .792f, .009f}, {.29f, .021f, .16f}, steel);
        box({0, .984f, -.073f}, {.077f, .37f, .066f}, rubber);
        for (float y : {.843f, .88f})
            box({0, y, -.040f}, {.046f, .005f, .004f}, soot);
        box({0, screenY, -.05f}, {.668f, .386f, .076f}, rubber);
        box({0, screenY, -.016f}, {.753f, .442f, .026f}, steel);
        box({0, screenY, -.002f}, {.738f, .419f, .002f}, soot);
        box({0, .927f, -.012f}, {.752f, .023f, .019f}, rubber);
        for (int i = 0; i < 5; i++)
            disc({.352f - .013f * i, .927f, .001f}, .0036f, i ? steel : red, .004f);
        box({0, 1.382f, -.012f}, {.069f, .027f, .036f}, rubber);
        disc({.003f, 1.382f, .009f}, .011f, soot, .005f);
        box({.011f, 1.383f, .010f}, {.033f, .016f, .003f}, paper);
        cable({.356f, 1.373f, -.014f}, {.462f, 1.268f, .093f}, {.425f, 1.076f, .151f}, .005f, red);
        cable({.374f, 1.214f, -.02f}, {.407f, 1.12f, .092f}, {.425f, 1.076f, .151f}, .005f, soot);
        // Radio with whip aerial, knurled dial and shoulder unit cord.
        box({.535f, .878f, .037f}, {.152f, .196f, .096f}, hide);
        box({.535f, .925f, .086f}, {.128f, .045f, .004f}, soot);
        for (int i = 0; i < 7; i++)
            box({.512f, .811f + .012f * i, .086f}, {.081f, .006f, .004f}, steel);
        for (float x : {.57f, .597f}) {
            line({x, .981f, .048f}, {x, 1.004f, .048f}, .012f, soot);
            disc({x, .868f, .094f}, .009f, red, .009f);
        }
        for (int i = 0; i < 16; i++)
            box({.493f + .005f * i, .917f, .089f}, {.003f, (i % 4 ? .007f : .016f), .002f}, red);
        line({.518f, .974f, .034f}, {.549f, 1.369f, .034f}, .0054f, soot);
        line({.518f, .974f, .034f}, {.524f, 1.048f, .034f}, .010f, rubber);
        // A battered enamel cup, coffee and pencil on the open field diary.
        vec3 cup(-.437f, .781f, .21f);
        loft(cup,
             {{0, .047f, .047f},
              {.015f, .051f, .051f},
              {.106f, .052f, .052f},
              {.108f, .049f, .049f},
              {.08f, .048f, .048f}},
             paper, 28);
        line(cup + vec3(0, .1f, 0), cup + vec3(0, .103f, 0), .053f, soot);
        line(cup + vec3(0, .104f, 0), cup + vec3(0, .106f, 0), .047f, soot);
        cable(cup + vec3(-.043f, .088f, 0), cup + vec3(-.131f, .071f, 0), cup + vec3(-.043f, .021f, 0), .009f,
              paper);
        eclipse(cup + vec3(0, .059f, .053f), .022f);
        box({.533f, .787f, .353f}, {.202f, .014f, .274f}, soot);
        box({.535f, .797f, .354f}, {.184f, .008f, .256f}, paper);
        for (int j = 0; j < 11; j++)
            box({.53f, .8011f, .255f + .019f * j}, {.136f, .0005f, .001f}, steel);
        line({.466f, .807f, .427f}, {.598f, .807f, .305f}, .005f, red);
        // Task lamp, twin tension arms, stamped shade and lower diffuser.
        vec3 a(-.629f, .8f, -.046f), b(-.767f, 1.105f, -.138f), c(-.519f, 1.391f, .001f);
        rod(a - vec3(0, .018f, 0), a, .105f, .089f, steel, 28);
        for (float i : {-.014f, .014f}) {
            vec3 off(i, 0, .002f);
            line(a + off, b + off, .008f, steel);
            line(b + off, c + off, .008f, steel);
        }
        for (vec3 p : {a, b, c}) {
            line(p - vec3(0, 0, .032f), p + vec3(0, 0, .032f), .026f, rubber);
            disc(p + vec3(0, 0, .035f), .012f, red, .006f);
        }
        vec3 low = c + vec3(.047f, -.125f, .047f);
        rod(c, low, .039f, .116f, steel, 30);
        vec3 d = glm::normalize(low - c);
        line(low, low + .01f * d, .117f, soot);
        line(low + .01f * d, low + .014f * d, .109f, chalk);
        oval(low + vec3(0, -.013f, 0), vec3(.035f), chalk, 20);
    }

    void walls() {
        box({0, 1.39f, -.41f}, {6.f, 2.78f, .1f}, Ink{1.06f, .64f, 4});
        box({0, 2.69f, 1.35f}, {6.f, .05f, 4.4f}, wood);
        box({0, 1.33f, 3.54f}, {6.f, 2.75f, .08f}, rubber);
        for (int i = 0; i < 23; i++)
            box({0, -.026f, -.35f + i * .178f}, {5.45f, .052f, .175f}, pine);
        // Conduit and a half-open blind behind the monitor.
        for (int j : {0, 1}) {
            line({-1.6f, 1.73f + .041f * j, -.309f}, {2.54f, 1.73f + .041f * j, -.309f}, .015f, steel);
            line({.704f + .042f * j, .03f, -.313f}, {.704f + .042f * j, 2.7f, -.313f}, .015f, steel);
        }
        box({-.83f, 1.57f, -.318f}, {1.4f, 1.44f, .118f}, soot);
        box({-.83f, 1.57f, -.248f}, {1.31f, 1.37f, .05f}, chalk);
        for (int j = 0; j < 20; j++) {
            float y = .933f + .068f * j;
            box({-.83f, y, -.211f}, {1.32f, .048f, .028f}, Ink{.51f, .45f});
            box({-.83f, y + .023f, -.211f}, {1.32f, .005f, .036f}, steel);
        }
        for (float x : {-1.4f, -.25f})
            line({x, .875f, -.192f}, {x, 2.24f, -.192f}, .004f, soot);
        // Doorway cut through the wall, jambs and sunlit passage beyond.
        for (float side : {-1.f, 1.f}) {
            float z = 2.26f + .57f * side;
            box({2.71f, 1.34f, z + side}, {.19f, 2.68f, 2.f}, Ink{1.23f, .59f, 4});
            box({2.6f, 1.106f, z}, {.25f, 2.21f, .09f}, pine);
            box({2.464f, 1.106f, z + .049f * side}, {.037f, 2.21f, .032f}, steel);
            box({2.575f, .11f, z + side}, {.109f, .22f, 2.f}, steel);
            for (int i = 0; i < 10; i++)
                box({2.6f, .462f, z + side * (.136f + .20f * i)}, {.044f, .924f, .193f}, pine);
            box({2.57f, .938f, z + side}, {.12f, .034f, 2.f}, wood);
        }
        box({2.71f, 2.45f, 2.26f}, {.19f, .56f, 1.15f}, rubber);
        box({2.52f, 2.20f, 2.26f}, {.14f, .13f, 1.36f}, pine);
        box({4.35f, 1.4f, 1.15f}, {.09f, 3.3f, 4.f}, Ink{2.18f, .37f, 4});
        box({3.62f, -.02f, 1.15f}, {1.99f, .04f, 3.2f}, wood);
        for (int i = 0; i < 5; i++)
            box({4.29f, 1.48f, 1.79f + .26f * i}, {.05f, 1.8f, .026f}, steel);
        box({4.27f, 1.8f, 2.26f}, {.037f, .041f, 2.f}, steel);
        // Perforated locker, issue number slot and ventilation louvres.
        for (int i = 0; i < 2; i++) {
            float z = .207f - i * .437f;
            box({2.32f, 1.01f, z}, {.49f, 1.925f, .428f}, rubber);
            box({2.075f, 1.01f, z}, {.031f, 1.88f, .395f}, steel);
            for (int j = 0; j < 7; j++) {
                box({2.057f, 1.67f + .029f * j, z}, {.014f, .012f, .28f}, soot);
                box({2.052f, 1.677f + .029f * j, z}, {.019f, .005f, .28f}, steel);
            }
            box({2.044f, 1.52f, z}, {.035f, .09f, .18f}, soot);
            box({2.024f, 1.52f, z}, {.008f, .061f, .147f}, paper);
            line({2.02f, .957f, z + .154f}, {2.02f, 1.168f, z + .154f}, .015f, paper);
            for (float y : {.957f, 1.168f})
                line({2.02f, y, z + .154f}, {2.063f, y, z + .154f}, .015f, steel);
        }
        // Barracks coat pegs. A field jacket and its folded sleeves hang
        // in place, the helmet is balanced on the top of the locker.
        box({2.56f, 1.79f, .895f}, {.134f, .136f, .709f}, pine);
        for (float z : {.63f, .94f, 1.15f}) {
            line({2.52f, 1.79f, z}, {2.397f, 1.79f, z}, .015f, steel);
            line({2.397f, 1.79f, z}, {2.379f, 1.82f, z}, .015f, steel);
        }
        loft({2.414f, 1.781f, .638f},
             {{-.878f, 0, 0},
              {-.845f, .146f, .192f},
              {-.377f, .112f, .158f},
              {-.155f, .143f, .217f},
              {-.076f, .09f, .116f},
              {.038f, .056f, .064f},
              {.038f, 0, 0}},
             hide, 24);
        for (float d : {-1.f, 1.f})
            rod({2.364f, 1.619f, .633f + .133f * d}, {2.325f, 1.1f, .622f + .194f * d}, .083f, .058f, rubber,
                16);
        line({2.266f, 1.632f, .633f}, {2.267f, .966f, .633f}, .005f, steel);
        loft({2.226f, 1.979f, .196f},
             {{0, .193f, .177f},
              {.078f, .16f, .16f},
              {.129f, .136f, .129f},
              {.164f, .088f, .094f},
              {.18f, .042f, .048f},
              {.182f, 0, 0}},
             hide, 20);
        box({2.062f, 2.026f, .196f}, {.039f, .069f, .096f}, steel);
        cable({2.086f, 1.992f, .134f}, {2.015f, 1.651f, .193f}, {2.086f, 1.992f, .244f}, .009f, hide);
    }
    void buildDoor() {
        box({0, 1.07f, -.508f}, {.066f, 2.14f, 1.015f}, pine);
        for (float y : {.58f, 1.552f}) {
            box({-.038f, y, -.508f}, {.018f, .839f, .737f}, rubber);
            box({-.05f, y, -.508f}, {.037f, .808f, .704f}, pine);
        }
        box({-.047f, .976f, -.912f}, {.048f, .253f, .081f}, steel);
        line({-.069f, 1.023f, -.912f}, {-.13f, 1.023f, -.912f}, .028f, steel);
        line({-.13f, 1.023f, -.912f}, {-.13f, 1.023f, -.757f}, .021f, brass);
        line({-.077f, .934f, -.912f}, {-.08f, .934f, -.912f}, .015f, soot);
        for (float y : {.29f, 1.06f, 1.88f})
            line({-.021f, y, 0}, {-.021f, y + .108f, 0}, .028f, steel);
    }

    void draw(Renderer &r, float t, float pull) {
        glUseProgram(program);
        bindMaterials();
        inks(program, r);
        glUniform1f(glGetUniformLocation(program, "house"), ramp(t, .32f, 1.27f));
        auto drawPart = [&](Mesh &m, const mat4 &model) {
            glUniformMatrix4fv(glGetUniformLocation(program, "model"), 1, GL_FALSE, glm::value_ptr(model));
            glBindVertexArray(m.vao);
            glDrawArrays(GL_TRIANGLES, 0, m.n);
        };
        drawPart(set, mat4(1));
        float knock = max(t - 3.52f, 0.f);
        float sway = .096f * sinf(knock * 10.f) * expf(-knock * 2.7f);
        drawPart(tag, T({.425f, 1.076f, .151f}) * Y(-.46f) * X(-.24f) * Z(-.132f + sway));
        float creak = ramp(t, 3.52f, 4.63f);
        drawPart(door, T({2.59f, 0, 2.77f}) * Y(.27f + .39f * creak - .025f * ramp(t, 4.61f, 5.08f)));
        glUseProgram(lcd);
        glUniformMatrix4fv(glGetUniformLocation(lcd, "vp"), 1, GL_FALSE, glm::value_ptr(r.vp));
        glUniform1f(glGetUniformLocation(lcd, "pull"), pull);
        glBindTexture(GL_TEXTURE_2D, frame);
        glBindVertexArray(monitor.vao);
        glDrawArrays(GL_TRIANGLES, 0, monitor.n);
    }
};
} // namespace
void drawAurelia(Renderer &r, const mat4 &base, float t) {
    aurelia().perform(r, base, t, false);
}

void drawRoom(Renderer &r, float t, const TrainingOffer *scene) {
    static Quarters room;
    // A second visit reuses the context but has its own final board.
    if (!board.empty())
        room.updateBoard();
    if(scene) {
        // A face-to-face conversation at the desk. Push in on the decision,
        // keeping her eyes clear of the dialogue area in both orientations.
        const float aspect=r.w/float(r.h);
        const float narrow=1-ramp(aspect,.6f,1.31f);
        const float push=.08f*ramp(t,0,5)+.027f*sinf(t*.43f);
        r.eye={.041f+push,1.46f+.006f*sinf(t*2.7f),1.018f+.044f*sinf(t*.51f)};
        const vec3 focus(1.43f,1.388f-.15f*narrow,1.13f);
        r.vp=glm::perspective(1.015f+.205f*narrow,aspect,.015f,12.f)*glm::lookAt(r.eye,focus,vec3(0,1,0));
        room.draw(r,7,1);
        aurelia().perform(r,T({1.43f,0,1.13f})*Y(-1.662f),t,false,scene);
        glDisable(GL_DEPTH_TEST);
        return;
    }
    float pull = ramp(t, .32f, 3.35f), startle = beat(t, 3.55f, 3.76f, 3.76f, 4.04f);
    float turn = ramp(t, 3.8f, 4.94f), settle = ramp(t, 4.89f, 5.31f);
    float listen = ramp(t, 7.88f, 10.43f), lean = ramp(t, 11.9f, 16.3f);
    float aspect = r.w / float(r.h), fov = .89f + .104f * pull - .063f * turn - .062f * lean;
    float z = max(.405f, .72f / aspect) * .5f / tanf(.89f / 2);
    r.eye = {.027f * pull - .101f * turn + .044f * listen + .098f * lean,
             screenY + .155f * pull - .066f * turn - .019f * startle + .006f * turn * sinf(t * 2.7f),
             z + (.938f - z) * pull + .072f * turn - .036f * settle};
    float yaw = 1.722f * turn - .057f * settle - .021f * startle + .012f * turn * sinf(t * .91f);
    float pitch = -.256f * pull + .392f * turn - .047f * settle - .048f * startle + .066f * lean -
                  .036f * beat(t, 8, 8.52f, 8.55f, 9.12f);
    float roll = -.029f * pull + .047f * startle - .104f * sinf(turn * pi) + .052f * settle;
    vec3 dir(sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch));
    r.vp =
        glm::perspective(fov, aspect, .015f, 12.f) * Z(roll) * glm::lookAt(r.eye, r.eye + dir, vec3(0, 1, 0));
    room.draw(r, t, pull);
    aurelia().perform(r, T({1.43f, 0, 1.13f}) * Y(-1.662f), t, true);
    glDisable(GL_DEPTH_TEST);
}

#include "simulation.inc"
