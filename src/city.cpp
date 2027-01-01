#include "render.hpp"

// A run of fixed city blocks passes under the convoy. The long-lived street
// meshes and short-lived smoke share the sky's neutral plates. Only fires,
// runway signals and gunfire pick up the pilot's spot ink.
namespace {
constexpr float span = 96.f;
enum Print { Plain, Tenement, Office, Mill, Roof, Bands, Smoke, Flame, Asphalt };
constexpr char streetsVS[] = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 detail;
layout(location=2) in vec3 material;
uniform mat4 vp;
uniform vec3 offset,eye;
out vec3 world,st;
flat out vec3 paint;
void main(){
    world=position+offset;
    st=detail;
    paint=material;
    gl_Position=vp*vec4(position+(offset-eye),1.);
}
)GLSL";
constexpr char streetsFS[] = R"GLSL(#version 330 core
uniform sampler2D plates;
uniform float pixel;
uniform int skyMode;
uniform vec3 eye,spot,paper;
in vec3 world,st;
flat in vec3 paint;
out vec4 color;

float plate(float gray, int row, vec2 p){
    float v=3.*clamp(gray,0.,1.);
    vec2 cell=vec2(floor(fract(v)*8.+.5),float(row))*8.+mod(p,8.);
    float high=step(.5,texelFetch(plates,ivec2(cell),0).r);
    const float greys[4]=float[4](.103,.365,.625,.919);
    return greys[clamp(int(floor(v)+high),0,3)];
}

float pulse(float x,float width,float aa){
    return 1.-smoothstep(width-aa,width+aa,abs(fract(x)-.5));
}

// Smooth, advected value noise. Each plume has continuous contours even
// while the plume bends across a roof or turns away from the viewer.
float ash(vec2 p){
    vec2 i=mod(floor(p),97.);
    vec2 f=fract(p); f=f*f*(3.-2.*f);
    vec4 x=vec4(i.x,mod(i.x+1.,97.),i.x,mod(i.x+1.,97.));
    vec4 y=vec4(i.y,i.y,mod(i.y+1.,97.),mod(i.y+1.,97.));
    vec4 h=fract(x*.1031+y*.11369);
    h*=h+33.33;
    h=fract(h*(h+h));
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}

)GLSL" SLIP_FLIGHT_DEPTH R"GLSL(
void main(){
    gl_FragDepth=flightDepth();
    int kind=int(paint.y+.5);
    float r=distance(world,eye);
    vec2 px=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    vec2 aa=max(fwidth(st.xy)*.5,vec2(.0001));
    if(r>419.) discard;
    if(r>367. && skyMode!=1 && plate(smoothstep(367.,419.,r),0,px)>.62) discard;
    float gray=paint.x,accent=0.;
    int row=3;
    if(kind==6){
        // The entire column is one carved mask. Break off slivers of
        // soot at its leading edge and tear the downwind end into wisps.
        float x=st.x, y=st.y;
        vec2 flow=vec2(1.7*x+paint.x,8.*y-st.z);
        float bulge=ash(flow);
        float curl=ash(flow*2.35+bulge*1.35+vec2(-.37*y,.2*st.z));
        float soot=ash(flow*6.8+1.6*curl);
        float density=.36+.55*bulge+.34*curl+.16*soot-abs(x);
        density-=1.18*smoothstep(.57,1.,y);
        density-=.44*smoothstep(.54,.91,y)*(1.-soot);
        if(density<.09 || y>.994) discard;
        gray=.058+.149*step(density,.48)+.17*step(density,.27)+
             .10*step(.59,curl)+.16*smoothstep(.27,.96,y);
        if(density<.14)gray=.154;
        if(y<.17 && .19*curl+.072*soot>y+.098){
            accent=1.;
            gray=0.;
        }
        row=4;
    }else if(kind==7){
        accent=1.;
    }else if(kind==8){
        // Asphalt, shoulder bars and staggered touchdown markings.
        float x=abs(st.x-st.z*.5);
        gray+=.038*step(3.,mod(st.y,6.));
        if((x<.23 && mod(st.y,12.)<6.) || abs(x-10.6)<.155 ||
           (abs(x-6.)<1.6 && st.y<9. && mod(x,.92)<.49) ||
           (abs(x-7.5)<.59 && abs(st.y-34.)<3.)) gray=.94;
        row=1;
    }else if(kind>0){
        vec2 border=min(st.xy,vec2(st.z,paint.z)-st.xy);
        float edge=min(border.x,border.y);
        if(kind<4){
            vec2 unit=vec2(kind==1?3.2:kind==2?5.:2.1,kind==3?5.:3.4);
            vec2 cell=st.xy/unit;
            vec2 d=min(aa/unit,vec2(.48));
            float window=pulse(cell.x,kind==1?.26:kind==2?.48:.35,d.x)*
                         pulse(cell.y,kind==3?.31:.24,d.y);
            float fade=(1.-smoothstep(.19,.62,max(d.x,d.y)))*smoothstep(.4,1.3,edge);
            float shade=fract(dot(floor(cell),vec2(.742,.16))+paint.x*13.);
            float lit=step(.897,shade);
            gray=mix(gray,.066+.74*lit,fade*window);
            if(kind==3)gray-=.15*pulse(cell.x+.5,.065,d.x);
            gray-=.12*(1.-smoothstep(0.,2.,st.y));
            if(border.y<.46)gray*=.56;
        }else if(kind==4){
            gray-=.075*pulse(st.x*.25,.043,aa.x*.25);
            if(edge<.49)gray=.165;
            else if(edge<.75)gray=.944;
            row=4;
        }else if(kind==5){
            gray=mix(.15,.83,step(.58,fract(st.y*.141)));
            row=1;
        }
        gray=mix(gray,.078,1.-smoothstep(.03,.24+aa.x*.11,edge));
    }
    // Air perspective lowers the contrast behind the aircraft without
    // tinting the whites. Retire the fine hatching first in the distance.
    float fog=smoothstep(28.,415.,r);
    float hatch=skyMode==1?0.:(skyMode==2?.96:.63)*(1.-.85*fog);
    gray=mix(clamp(gray,.08,.936),plate(gray,row,px),hatch);
    vec3 rgb=mix(vec3(gray),mix(spot,paper,kind==6?0.:paint.x),accent);
    float wash=mix(.075,.89,pow(fog,.69));
    if(kind==6)wash*=.77;
    if(kind==7)wash*=.53;
    color=vec4(mix(rgb,vec3(.864),wash),1.);
}
)GLSL";

struct Blocks {
    std::vector<Vertex> &mesh;
    void face(vec3 a, vec3 b, vec3 c, vec3 d, float gray, Print kind = Plain) {
        float w = glm::length(b - a), h = glm::length(d - a);
        vec3 tone(gray, float(kind), h);
        Vertex tl{a, {0, 0, w}, tone}, tr{b, {w, 0, w}, tone}, br{c, {w, h, w}, tone}, bl{d, {0, h, w}, tone};
        mesh.insert(mesh.end(), {tl, tr, br, tl, br, bl});
    }
    void floor(vec3 at, float w, float d, float gray, Print kind = Plain) {
        vec3 u(w, 0, 0), v(0, 0, d);
        face(at - u - v, at + u - v, at + u + v, at - u + v, gray, kind);
    }
    void box(vec3 at, float w, float h, float d, float gray, Print kind = Plain) {
        vec3 u(w, 0, 0), v(0, h, 0), z(0, 0, d);
        for (float s : {-1.f, 1.f}) {
            vec3 a = at + s * z, b = at + s * u;
            face(a - u, a + u, a + u + v, a - u + v, gray + .085f * s, kind);
            face(b - z, b + z, b + z + v, b - z + v, gray - .17f * s, kind);
        }
        floor(at + v, w, d, min(.9f, gray + .37f), kind == Plain ? Plain : Roof);
    }
    void chimney(vec3 at, float h, float base, float top, Print kind) {
        auto edge = [](int j) {
            float a = j * .7853981634f;
            return vec3(cosf(a), 0, sinf(a));
        };
        for (int i = 0; i < 8; i++) {
            vec3 a = edge(i), b = edge(i + 1), up(0, h, 0);
            face(at + a * base, at + b * base, at + b * top + up, at + a * top + up, .36f - .23f * a.x, kind);
            face(at + up, at + up + top * a, at + up + top * b, at + up, .1f);
        }
    }
};

// Populate one cross section in local coordinates. The number is a world
// address, independent of flight time, camera motion and endless rebasing.
void layOut(District::Band &band, Blocks b, int number, unsigned style, vec2 corridor) {
    band.number = number;
    band.style = style;
    band.fires.clear();
    uint32_t seq = uint32_t(number) * 0x6da18d25u + style * 0x48cbab15u;
    auto noise = [&]() {
        seq = seq * 1664525u + 1013904223u;
        return float(seq >> 8) * (1.f / 16777216.f);
    };
    b.floor({0, -.04f, 0}, 510, 48, .565f);
    b.floor({0, 0, 0}, 12, 48, .23f, Asphalt);
    for (float side : {-1.f, 1.f}) {
        // Concrete taxi lanes, service railway, quays and flyovers.
        b.floor({side * 14, .03f, 0}, 1.95f, 48, .68f);
        b.floor({side * 26, .06f, 0}, 4.75f, 48, .235f);
        b.floor({side * 39, .05f, 0}, 3.38f, 48, .36f);
        for (float x : {23.f, 29.f, 38.2f, 39.8f})
            b.floor({side * x, .11f, 0}, .145f, 48, .84f);
        for (int j = 0; j < 8; j++) {
            b.floor({side * 26, .15f, 12 * j - 47.f}, .13f, 2.4f, .91f);
            b.floor({side * 13, .16f, 12 * j - 45.f}, .72f, .24f, .2f);
        }
        b.floor({side * 234, .016f, -47.6f}, 216, 2.6f, .26f);
        b.floor({side * 234, .016f, 47.6f}, 216, 2.6f, .26f);
        if (noise() > .38f) {
            for (int j = 0; j < 5; j++)
                b.box({side * 39, .1f, -34.f + j * 12.f}, 1.55f, 1.8f + noise(), 5.85f,
                      .22f + .27f * noise());
        }
        // Fire sites are outside the entire swept air lane, including
        // the wider late-game transfers and both halves of a fork.
        float lane = side < 0 ? corridor.x : corridor.y;
        int firstFire = max(1, int(ceilf((lane + (side < 0 ? 49.f : 25.f) - 54) / 31)));
        const int burning = firstFire + int(noise() * 2.75f);
        const int lot = int(noise() * 3);
        const bool works = noise() < .49f;
        const int spire = 4 + int(noise() * 3);
        for (int j = 0; j < 12; j++) {
            float x = 57.f + j * 31.f + (j >= 2 ? 6.f : 0.f);
            bool high = x > max(lane + 26, 105.f);
            int count = j < 6 ? 3 : 2;
            if (x > 350 && noise() < .27f)
                continue;
            for (int m = 0; m < count; m++) {
                const bool fire = j == burning && m == lot;
                const bool factory = works && j == 2 && !fire;
                const bool crown = high && j == spire && m == 0;
                float z = (m + .5f) * span / count - 48 + (noise() - .5f) * 3.2f;
                vec3 at((x + noise() * 3) * side, 0, z);
                float w = 8.7f + noise() * 4.1f, d = (count == 2 ? 12 : 8) + noise() * 4.2f;
                float h = high ? 16.f + noise() * (works ? 24.f : 39.f) : 7 + noise() * 15;
                if (j == 0)
                    h *= .67f;
                if (j == 1)
                    w *= .79f;
                if (j == 2)
                    w = min(10.85f, w);
                if (crown)
                    h = 60 + noise() * 22;
                if (fire)
                    h = min(h, 23.f);
                if (factory)
                    h = 11;
                float tone = .27f + .22f * noise();
                Print pattern = (factory || j == 0) ? Mill : (noise() < .44f ? Office : Tenement);
                // A long diagonal on the street anchors each facade.
                float reach = .37f * h;
                vec3 a = at + vec3(w, .20f, d), c = at + vec3(-w, .20f, -d);
                vec3 shade(reach, 0, -.62f * reach);
                vec3 corner = at + vec3(w, .20f, -d);
                b.face(a, a + shade, corner + shade, corner, .265f);
                b.face(c, corner, corner + shade, c + shade, .265f);
                b.box(at, w, h, d, fire ? tone * .69f : tone, pattern);
                vec3 roof = at + vec3(0, h, 0);
                if (crown && !fire) {
                    // Two setbacks, a radio lantern and its spire.
                    b.box(roof, w * .74f, 8, d * .74f, .43f, Office);
                    b.box(roof + vec3(0, 8, 0), w * .42f, 5, d * .45f, .34f, Tenement);
                    b.box(roof + vec3(0, 13, 0), 1.85f, 4, 1.85f, .21f);
                    b.box(roof + vec3(0, 17, 0), .47f, 9, .47f, .17f);
                    b.box(roof + vec3(0, 26, 0), .57f, .98f, .57f, 0, Flame);
                } else if (factory) {
                    for (int i : {-1, 1}) {
                        vec3 p = roof + vec3(4 * side, 0, i * 3.7f);
                        b.chimney(p, high ? 29.f : 16.f, 2.05f, 1.14f, Bands);
                    }
                    // Sawtooth north lights.
                    vec3 l(0, 0, d - .7f);
                    for (int i = 0; i < 3; i++) {
                        vec3 v = roof + vec3(-8 + i * 3.3f, .04f, 0);
                        vec3 ridge = v + vec3(2.46f, 2.3f, 0);
                        vec3 lip = v + vec3(3.3f, 0, 0);
                        b.face(v - l, v + l, ridge + l, ridge - l, .71f);
                        b.face(ridge - l, ridge + l, lip + l, lip - l, .18f);
                    }
                } else if (fire) {
                    band.fires.push_back(roof + vec3(-side * 3, .17f, 0));
                    b.floor(roof + vec3(-2 * side, .06f, 0), w * .63f, d * .86f, .109f);
                    b.box(roof + vec3(side * 4, 0, 1), 2.6f, 2, d * .58f, .185f);
                    // A broken parapet and a strip of fire in the windows
                    // tie the flame to the building underneath it.
                    for (int e = 0; e < 4; e++) {
                        float px = side * (e * 2.35f - 6.6f);
                        b.box(roof + vec3(px, 0, d - .78f), .88f, 1.f + noise() * 2.75f, .36f, .134f);
                        vec3 p = roof + vec3(px, -3.3f, d + .09f);
                        vec3 u(.68f, 0, 0), v(0, 1.35f, 0);
                        b.face(p - u, p + u, p + u + v, p - u + v, .1f, Flame);
                    }
                } else if (j < 7) {
                    b.box(roof + vec3(w * .42f, 0, -2), w * .29f, 2.7f, d * .46f, .31f);
                    if (noise() < .29f) {
                        vec3 tank = roof + vec3(-4, 0, 3.8f);
                        b.chimney(tank, 1, 1.74f, 1.74f, Plain);
                        b.chimney(tank + vec3(0, 1, 0), 4, 2.55f, 2.55f, Plain);
                        b.chimney(tank + vec3(0, 5, 0), 1.83f, 2.75f, .15f, Plain);
                    } else if (noise() < .48f) {
                        b.box(roof + vec3(-4, 0, 3), 2.36f, 1.43f, 2.3f, .29f);
                        b.box(roof + vec3(-4, 1.43f, 3), .15f, 3.85f, .15f, .14f);
                    }
                }
            }
        }
        if (!works) {
            for (int m = 0; m < 5; m++)
                b.box({side * 107, 0, -40.f + 20 * m}, 1.5f, 6, 1.6f, .24f);
            b.box({side * 107, 6, 0}, 4.8f, 1.38f, 48, .2f);
            b.floor({side * 107, 7.44f, 0}, 4.49f, 48, .29f);
            for (float q : {-3.8f, 3.8f})
                b.floor({side * 107 + q, 7.51f, 0}, .14f, 48, .93f);
        }
    }
}

void plume(Blocks b, vec3 source, float clock, float phase, const mat4 &view, vec3 eye, vec2 corridor) {
    vec3 right(view[0]);
    float scale = .93f + .27f * cosf(phase);
    float h = 49 + 15 * cosf(phase * .73f), drift = 52 + 24 * sinf(phase * 1.67f);
    // Turn the downwind end of a plume parallel to the runway before
    // it could cross the convoy. No smoke vertex can reach a landing.
    float room = source.x < 0 ? -source.x - corridor.x : source.x - corridor.y;
    float across = source.x < 0 ? min(drift, max(4.f, room - 42)) : drift;
    float along = 19 + 8 * cosf(phase) + (drift - across) * .86f;
    // Cold wind shears the crest. Each station is perpendicular to the
    // local tangent seen from the camera, so the plume reads from above too.
    auto column = [&](float u) {
        float bend = u * u;
        float swirl = 3 * u * sinf(11 * u + phase - clock * 1.3f);
        return source +
               vec3(3 * u + across * bend + swirl, h * u * (1.55f - .55f * u), bend * along + swirl * .7f);
    };
    vec3 prevAxis = right;
    Vertex prevA{}, prevB{};
    for (int i = 0; i <= 22; i++) {
        float u = i / 22.f;
        vec3 p = column(u);
        vec3 n = glm::cross(column(u + .01f) - column(u - .01f), eye - p);
        vec3 axis = glm::length(n) > .01f ? glm::normalize(n) : prevAxis;
        if (glm::dot(axis, prevAxis) < 0)
            axis = -axis;
        axis = glm::normalize(prevAxis * .23f + axis * .77f);
        float remaining = p.x < 0 ? -p.x - corridor.x : p.x - corridor.y;
        float width = min(scale * (5.2f + 23 * u), remaining / 1.32f);
        vec3 ink(phase, Smoke, 0);
        auto edge = [&](float x) {
            return Vertex{p + axis * (x * width), {x, u, phase + clock * .91f}, ink};
        };
        auto a = edge(-1.32f), d = edge(1.32f);
        if (i)
            b.mesh.insert(b.mesh.end(), {prevA, prevB, d, prevA, d, a});
        prevA = a;
        prevB = d;
        prevAxis = axis;
    }
    // Taper the hot core into a handful of swept, curling tongues.
    for (int i = 0; i < 9; i++) {
        float a = 2.4f * i + phase;
        vec3 lateral(cosf(a), 0, sinf(a));
        vec3 root = source + 3.4f * lateral;
        float flicker = clock * 5.2f + a;
        float height = scale * (8.1f + 2.f * sinf(flicker) + 2.65f * cosf(a * 5));
        auto tongue = [&](float t) {
            return root + vec3(3.2f * t * t, height * t, 1.15f * t * cosf(flicker)) +
                   lateral * (1.8f * t * sinf(7 * t + flicker));
        };
        vec3 side(lateral.z, 0, -lateral.x);
        vec3 p = root, u = side * 2.22f;
        for (int k = 1; k <= 5; k++) {
            float t = k * .2f;
            vec3 q = tongue(t), v = side * ((1 - t) * (2.2f - .73f * t));
            b.face(p - u, p + u, q + v, q - v, k == 1 ? .24f : 0.f, Flame);
            p = q;
            u = v;
        }
        vec3 core = root + lateral * .47f;
        b.face(core - side * 1.3f, core + side * 1.3f, tongue(.59f) + lateral * .44f, tongue(.54f), .97f,
               Flame);
        float age = fmodf(clock * .78f + i * .11f + phase, 1.f);
        vec3 fleck = p + vec3(8 * age * age, age * 10, age) + lateral * 2.f;
        vec3 w = right * (.37f * (1 - age)), t = vec3(.65f * age, 1.1f, 0);
        b.face(fleck - w, fleck + w, fleck + t, fleck + t, 0, Flame);
    }
}
} // namespace

void District::init() { program = shader(streetsVS, streetsFS); }
void District::draw(const Renderer &r, const Game &game, const mat4 &camera) {
    glUseProgram(program);
    auto loc = [&](const char *id) { return glGetUniformLocation(program, id); };
    glUniform3fv(loc("eye"), 1, glm::value_ptr(r.eye));
    glUniformMatrix4fv(loc("vp"), 1, GL_FALSE, glm::value_ptr(r.relativeVP));
    glUniform1i(loc("skyMode"), int(r.sky.mode));
    glUniform1f(loc("pixel"), r.h >= 970 ? 2 : 1);
    glUniform1i(loc("plates"), 0);
    glUniform3fv(loc("spot"), 1, glm::value_ptr(channels(r.theme().accent) / 255.f));
    glUniform3fv(loc("paper"), 1, glm::value_ptr(channels(r.theme().paper) / 255.f));
    int originLoc = loc("offset");
    auto submit = [&](const Mesh &street, vec3 offset) {
        glUniform3fv(originLoc, 1, glm::value_ptr(offset));
        glBindVertexArray(street.vao);
        glDrawArrays(GL_TRIANGLES, 0, street.n);
    };
    // Endless bounds the steering path at 21 m plus one 15.4 m
    // transfer. Use a constant envelope across its sliding deck window.
    vec2 corridor = game.convoy.active ? vec2(68.f) : vec2(30.f);
    if (!game.convoy.active)
        for (const auto &d : game.fleet) {
            corridor.x = max(corridor.x, 30 + ceilf(-d.base.x));
            corridor.y = max(corridor.y, 30 + ceilf(d.base.x));
        }
    unsigned style = game.seed + (uint32_t(corridor.x) + 257u * uint32_t(corridor.y)) * 0x15fe889u;
    const float ground = game.battlefield(), origin = game.originZ(), clock = game.weatherClock();
    int index = int(floorf((r.eye.z - origin) / span + .5f));
    // The eleven resident bands cover the draw radius in both directions.
    // Flying forward only ever replaces the single band left behind.
    for (int i = -5; i <= 5; i++) {
        int n = index + i;
        auto &band = bands[(n % 11 + 11) % 11];
        if (!band.street.vao || band.number != n || band.style != style) {
            batch.clear();
            layOut(band, {batch}, n, style, corridor);
            band.street.upload(batch.data(), int(batch.size()));
        }
        vec3 offset(0, ground, origin + span * n);
        auto planes = glm::transpose(r.relativeVP * T(offset - r.eye));
        bool seen = true;
        for (int axis = 0; axis < 3; axis++)
            for (float s : {-1.f, 1.f}) {
                auto p = planes[3] + s * planes[axis];
                if (glm::dot(vec3(p), band.street.center) + p.w +
                        glm::dot(glm::abs(vec3(p)), band.street.extent) <
                    0)
                    seen = false;
            }
        if (seen)
            submit(band.street, offset);
    }
    batch.clear();
    Blocks b{batch};
    for (auto &band : bands) {
        vec3 offset(0, ground, origin + span * band.number);
        for (auto fire : band.fires) {
            vec3 at = fire + offset;
            if (glm::distance(r.eye, at) > 508.f)
                continue;
            float phase = (band.number & 127) * .75f + abs(fire.x) * .18f;
            plume(b, at, clock, phase, camera, r.eye, corridor);
        }
    }
    if (game.shellLeft > 0) {
        vec3 at = game.battery;
        b.box(at - vec3(0, 5, 0), 4.8f, 2.4f, 4.2f, .17f);
        b.box(at - vec3(0, 2.6f, 0), 2.6f, 2.15f, 2.65f, .34f);
        vec3 axis = glm::normalize(game.impact - at);
        vec3 across = glm::normalize(glm::cross(axis, vec3(0, 1, 0)));
        for (float side : {-1.f, 1.f}) {
            vec3 start = at + side * .85f * across - vec3(0, .61f, 0);
            vec3 tube = axis * 6.f;
            for (vec3 width : {across * .47f, .47f * glm::cross(across, axis)})
                b.face(start - width, start + width, start + tube + width, start + tube - width, .1f);
            b.box(start, .66f, .6f, .68f, 0, Flame);
        }
    }
    if (!batch.empty()) {
        moving.upload(batch.data(), int(batch.size()), true);
        submit(moving, vec3(0));
    }
    glUseProgram(r.prog);
}
