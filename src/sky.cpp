#include "sky.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct Random {
    uint32_t seed;
    float next() {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) * (1.f / 16777216);
    }
};

// Three independent, wraparound panoramas. Each ring stores premultiplied
// brightness and coverage so the snow line filters cleanly against the sky.
// The nearest shoulders drift faster than the peaks on the far horizon.
GLuint makeMountains() {
    constexpr int width = 8192, height = 512, layers = 3, mask = width - 1;
    using Strip = std::array<float, width>;
    std::vector<uint8_t> pixels(width * height * layers * 2);
    Random rng{81451};
    auto ridge = [&](int size, float amplitude) {
        Strip strip{}, stops;
        for (int p = size; p >= 2; p /= 2) {
            for (int i = 0; i < width / p; i++)
                stops[i] = rng.next() - .5f;
            for (int i = 0; i < width; i++)
                strip[i] +=
                    std::lerp(stops[i / p], stops[((i + p) & mask) / p], float(i % p) / p) * amplitude;
            amplitude *= .54f;
        }
        return strip;
    };
    auto sat = [](float v) { return std::clamp(v, 0.f, 1.f); };
    for (int layer = 0; layer < layers; ++layer) {
        auto peak = ridge(512, 108.f + 15.f * layer);
        auto fold = ridge(128, 74.f);
        auto crag = ridge(32, 18.f);
        Strip crests{};
        // A saddle behind the route keeps distant aircraft legible. The
        // skyline rises toward the sides, leaving breaks between massifs.
        auto summit = [&](int center, float top, float left, float right) {
            for (int x = 0; x < width; ++x) {
                int dx = ((x - center + width / 2) & mask) - width / 2;
                crests[x] = std::max(crests[x], top - std::abs(dx) * (dx < 0 ? left : right));
            }
        };
        if (layer == 0) {
            summit(-420, 366, .24f, .27f);
            summit(596, 337, .32f, .16f);
        } else if (layer == 1) {
            summit(-871, 379, .46f, .40f);
            summit(-772, 405, .49f, .53f);
            summit(-622, 356, .62f, .40f);
            summit(648, 345, .46f, .71f);
            summit(778, 398, .47f, .67f);
            summit(922, 354, .55f, .35f);
        } else {
            summit(-1105, 334, .31f, .40f);
            summit(1134, 327, .43f, .24f);
        }
        for (int p = 1160; p < width - 1024; p += 450 + int(370 * rng.next())) {
            float right = .23f + .45f * rng.next();
            float left = .2f + .42f * rng.next();
            summit(p, 317 - 39 * layer + 96 * rng.next(), left, right);
        }
        for (int x = 0; x < width; ++x) {
            float axis = float(std::min(x, width - x));
            float side = sat((axis - 170) / 640);
            float slope = 308 - 64 * layer + side * 35 + (.44f + .52f * side) * peak[x];
            peak[x] = std::max(slope, crests[x] + .24f * peak[x]) + .26f * fold[x] + .58f * crag[x];
        }
        for (int x = 0; x < width; ++x) {
            int top = std::min(height - 1, int(peak[x]));
            for (int y = top; y >= 0; --y) {
                float depth = float(top - y);
                // Trace the buttresses downhill from the crest, then cut
                // across them with smaller, oppositely sloping ravines.
                float bend = depth * (.51f + .0028f * fold[x]) + .38f * crag[(x + y) & mask];
                int u = (x + int(bend)) & mask;
                int v = (x - int(.74f * depth + crag[(u - y) & mask])) & mask;
                float face = .42f * (peak[(u + 30) & mask] - peak[(u - 30) & mask]) +
                             .91f * (peak[(u + 8) & mask] - peak[(u - 8) & mask]) +
                             .24f * (fold[v] - fold[u]) + .7f * crag[v];
                float snowline = 22 + .42f * (top - 286) + .48f * fold[u] + crag[v];
                bool sunlit = face < 0;
                bool snow = depth < snowline + (sunlit ? 21.f : -12.f);
                float tone = snow     ? (sunlit ? .994f : .737f)
                             : sunlit ? (face < -14 ? .824f : .733f)
                                      : (face > 14 ? .348f : .515f);
                // Broken ribs emerge through steep snowfields. A few thin
                // snow chutes also run far down into the shaded rock.
                float rib = .38f * (fold[(u - 12) & mask] - fold[(u + 15) & mask]) +
                            1.65f * (crag[v] - crag[(v + 5) & mask]);
                if (snow && depth > 7 && (sunlit ? rib > 12 : rib > 7))
                    tone -= sunlit ? .117f : .171f;
                else if (!snow && !sunlit && rib < -13)
                    tone += .17f;
                // Separate the ranges with sheets of luminous valley mist.
                float fog = sat(std::max((depth - 43) / 160, (242.f - y) / 177.f));
                float contrast = (.36f + .30f * layer) * (1.f - .92f * fog * fog * (3 - 2 * fog));
                tone = std::lerp(.917f, tone, contrast);
                auto idx = ((layer * height + y) * width + x) * 2;
                pixels[idx] = uint8_t(sat(tone) * 255);
                pixels[idx + 1] = 255;
            }
        }
    }
    GLuint result;
    glGenTextures(1, &result);
    glBindTexture(GL_TEXTURE_2D_ARRAY, result);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RG8, width, height, layers, 0, GL_RG, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return result;
}

// The cloud deck is a periodic 3D density field. Bake it once at load time.
// Tilt the rising crowns into the wind, warp the noise coordinates and erode
// the outer edge at smaller scales. The player moves through these banks in world space.
GLuint makeClouds() {
    constexpr int width = 256, layers = 40, plane = width * width;
    Random rng{5623};
    std::vector<float> grid(16 * 16 * 64);
    for (auto &n : grid)
        n = rng.next() - .5f;
    auto noise = [&](float x, float z, float y) {
        int i = int(x), j = int(z), k = int(y);
        auto fade = [](float v) { return v * v * (3 - 2 * v); };
        float a = fade(x - i), b = fade(z - j), c = fade(y - k);
        auto row = [&](int j, int k) {
            int p = ((k & 63) * 16 + (j & 15)) * 16;
            return grid[p + (i & 15)] * (1 - a) + grid[p + ((i + 1) & 15)] * a;
        };
        return (row(j, k) * (1 - b) + row(j + 1, k) * b) * (1 - c) +
               (row(j, k + 1) * (1 - b) + row(j + 1, k + 1) * b) * c;
    };
    auto sat = [](float v) { return std::clamp(v, 0.f, 1.f); };
    std::vector<uint8_t> voxels(plane * layers * 2);
    std::vector<float> above(plane, 1.f), below(plane);
    std::array<float, width> gust;
    for (int u = 0; u < width; u++)
        gust[u] = std::sin(u * (2 * 3.14159265f / width));
    for (int k = 0; k < layers; k++) {
        float h = float(k) / (layers - 1);
        for (int j = 0; j < width; j++)
            for (int i = 0; i < width; i++) {
                int xy = j * width + i;
                float x = i / float(width), z = j / float(width);
                float wx =
                    x + .012f * (.65f * gust[(j * 6 + 19) & 255] + gust[(i * 3 + j * 4) & 255]) + .048f * h;
                float wz = z + .012f * (.6f * gust[(i * 5 - j * 7) & 255] + gust[(i * 3 + j * 2) & 255]);
                // Form broad horizontal banks with thin broken wisps at their base.
                float y = 9.f + h * 1.6f;
                float mass = .21f * gust[(i + j * 3) & 255] + .11f * gust[(i * 3 - j) & 255] +
                             .14f * gust[(j * 5 + i * 2 + 142) & 255];
                for (int f : {1, 2, 4, 8, 16}) {
                    float n = noise(64.f + wx * 16, 64.f + wz * 16, y * f);
                    mass += n * (f == 1 ? .76f : f == 2 ? .40f : f == 4 ? .25f : f == 8 ? .14f : .08f);
                    wx = wx * 2.f + .009f * n;
                    wz = wz * 2.f + .014f * n;
                }
                float density = sat((mass + .189f - std::abs(h - .69f) * (h > .69f ? 4.7f : 1.65f)) * 3.f);
                // Sunlight travels diagonally through the volume. Three rays model
                // the soft edge of a shadow cast by higher cloud onto the shelf.
                auto ray = [&](int di, int dj) { return above[((j + dj) & 255) * width + ((i + di) & 255)]; };
                float light = ray(1, -1) * .52f + ray(0, -1) * .30f + ray(1, -2) * .18f;
                below[xy] = light * (1.f - density * .20f);
                int p = 2 * (k * plane + xy);
                voxels[p] = uint8_t(density * 255);
                voxels[p + 1] = uint8_t(255 * sat(.67f + .49f * light - .22f * h));
            }
        above.swap(below);
    }
    GLuint result;
    glGenTextures(1, &result);
    glBindTexture(GL_TEXTURE_3D, result);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RG8, width, width, layers, 0, GL_RG, GL_UNSIGNED_BYTE, voxels.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    return result;
}

const char *vert = R"GLSL(#version 330 core
uniform mat4 unproject;
out vec3 ray;
out vec2 uv;
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec2 ndc=p*2.-1.;
    uv=p;
    gl_Position=vec4(ndc,1.,1.);
    ray=(unproject*vec4(ndc,0.,1.)).xyz;
}
)GLSL";

// Integrate only the low-frequency light and opacity of the cloud deck
// at half linear resolution. Mountains, sun, wisps and print stay at
// display resolution. The second pair of channels preserves smooth fades.
const char *volume = R"GLSL(#version 330 core
uniform sampler3D cloudMap;
uniform vec3 eye;
uniform bool softSky,fullPrint;
in vec3 ray;
out vec4 color;
void main(){
    vec3 v=normalize(ray);
    float down=-v.y;
    float top=32.+eye.y;
    if(down>max(.035,top/620.)){
        float trans=1.,lum=0.;
        // The unprinted modes use smaller steps to avoid horizontal
        // bands at grazing angles. Correct opacity for the sample count.
        int steps=fullPrint?32:(softSky||down<.21)?64:48;
        float stepSize=1./float(steps);
        for(int i=0;i<steps;i++){
            float depth=(float(i)+.5)*stepSize;
            float t=(top+depth*52.)/down;
            if(t>620.||trans<.025)break;
            vec2 pos=eye.xz+v.xz*t;
            pos.x+=22.*sin(pos.y*.0082);
            vec2 cell=textureLod(cloudMap,vec3(pos/480.,depth),0.).rg;
            // The strongest possible wisp cannot push a thinner voxel
            // above the opacity threshold. Skip its second 3D lookup.
            if(cell.r<.0164)continue;
            float wisps=textureLod(cloudMap,vec3(pos.yx/87.,.61+.28*depth),0.).r;
            float a=clamp(cell.r*(.82+.58*wisps)-.023,0.,1.)*(1.-smoothstep(325.,620.,t))*.49;
            if(steps==64)a=1.-sqrt(1.-a);
            else if(!fullPrint)a=(2./3.)*a/(1.-.20*a);
            float light=cell.g;
            if(!fullPrint&&!softSky)light+=.106*(wisps-.42)*smoothstep(.15,.55,down);
            lum+=a*trans*light;
            trans*=1.-a;
        }
        vec2 value=clamp(vec2(lum,1.-trans),0.,1.)*255.;
        color=vec4(floor(value)/255.,fract(value));
    }else{
        color=vec4(0.);
    }
}
)GLSL";

const char *frag = R"GLSL(#version 330 core
in vec2 uv;
uniform sampler2D deckLight;
uniform sampler2D plates;
uniform sampler2DArray ridges;
uniform sampler3D cloudMap;
uniform vec3 eye;
uniform vec3 sun;
uniform float pixel,drift,flash,clearing;
uniform int climate;
uniform bool softSky,fullPrint;
in vec3 ray;

out vec4 color;

float press(float value,int row) {
    vec2 p=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    // Mix two adjacent, strictly neutral inks with the original 8x8 atlas.
    float v=clamp(value,0.,1.)*3.;
    float d=floor(fract(v)*8.+.5);
    ivec2 at=ivec2(vec2(d,float(row))*8.+mod(p,8.));
    float high=step(.5,texelFetch(plates,at,0).r);
    const float ramp[4]=float[4](.16,.46,.72,.97);
    return ramp[clamp(int(floor(v)+high),0,3)];
}

float dots(float coverage,float low,float high) {
    vec2 p=floor(gl_FragCoord.xy/pixel)+.5;
    vec2 cell=fract(vec2(p.x+p.y,p.x-p.y)/10.)-.5;
    if(coverage<=0.)return high;
    float area=coverage*.31831+max(0.,coverage-.78)*.78;
    return mix(high,low,step(dot(cell,cell),area));
}

vec3 sunrise(float gray,float y,float disc){
    vec3 sky=mix(vec3(1.,.61,.39),vec3(.63,.48,.72),smoothstep(.0,.5,y));
    sky=mix(sky,vec3(1.,.86,.75),smoothstep(.08,.51,-y));
    vec3 lit=sky*(.21+.84*gray)+vec3(.43,.28,.13)*exp(-4.*disc);
    return mix(lit,vec3(1.,.95,.79),1.-smoothstep(.152,.16,disc));
}

void main(){
    vec3 v=normalize(ray);
    float y=v.y,disc=distance(v,sun);
    float angle=atan(v.x,-v.z)/6.283185307;
    float gray;
    if(softSky){
        // No screen-space coverage patterns anywhere in this mode.
        gray=mix(.925,.76,smoothstep(.015,.72,y));
        float solar=mix(.49,.69,smoothstep(-.17,.02,y-sun.y));
        gray=mix(solar,gray,smoothstep(.156,.160,disc));
    }else{
        // A pale, unprinted sky leaves the press pattern concentrated on
        // the disc. Use the same horizontal ink plate as the aircraft.
        gray=fullPrint?dots(.56*smoothstep(.06,.68,y),.51,.95):
            mix(.948,.695,smoothstep(-.02,.76,y));
        if(!fullPrint)gray=mix(gray,1.,.62*exp(-13.*abs(disc-.16)));
        if(disc<.158){
            float shade=mix(.18,.66,smoothstep(-.16,.135,y-sun.y));
            gray=press(shade,1);
        }
        // Thin high cirrus cross the face of the sun independently of
        // the much faster deck of clouds under the player's feet.
        if(!fullPrint&&y>.012&&y<.56){
            vec2 cirrus=vec2(angle+.000006*eye.z,y*1.63+.061*v.x);
            float veil=textureLod(cloudMap,vec3(cirrus,.48),0.).r;
            veil*=textureLod(cloudMap,vec3(cirrus*2.+.325,.53),0.).r;
            float amount=veil*smoothstep(.012,.14,y)*(1.-smoothstep(.31,.56,y));
            gray=mix(gray,.985,amount*.41);
        }
    }

    // Mip level comes from the projected ray footprint, avoiding a seam
    // where the azimuth wraps from +pi to -pi.
    float footprint=max(length(dFdx(v)),length(dFdy(v)));
    float lod=log2(max(.001,footprint*1140.))+(softSky?.96:-.38);
    float h=(y+.40)*1.5;
    if(h<1.&&y>(fullPrint?-.331:-.40)){
        for(int i=0;i<3;i++){
            float stride=i==0?.23:i==1?.72:1.55;
            float pan=angle+drift*v.x*stride;
            vec2 rock=textureLod(ridges,vec3(pan,h,float(i)),lod).rg;
            if(rock.g<=.001)continue;
            float value=rock.r/rock.g;
            if(softSky)value=mix(.824,value,.57);
            else{
                // Short pen strokes sit on the shaded rock alone. Keep
                // the snow and the gaps between ranges clean and bright.
                float ink=press(value,value>.72?4:3);
                float hatch=fullPrint?1.:.37*(1.-smoothstep(.59,.87,value));
                value=mix(value,ink,hatch);
            }
            gray=mix(gray,value,rock.g);
        }
    }
    if(fullPrint){
        if(y<-.33)gray=press(.70-.21*smoothstep(.33,.90,-y),1);
    }else{
        float lower=softSky?.72-.14*smoothstep(.33,.90,-y):
                            .68-.21*smoothstep(.25,.94,-y);
        gray=mix(gray,lower,smoothstep(.22,.40,-y));
    }
    // Integrate light through a fixed layer below the aircraft. Progress
    // through a stable world volume creates parallax at every view angle.
    float down=-v.y;
    float top=32.+eye.y;
    if(down>.035){
        // A deeper sheet of stratus is visible through holes in the
        // nearer deck. Its slower motion makes the height legible in a dive.
        if(!softSky&&!fullPrint&&down>.20){
            vec2 ground=eye.xz+v.xz*((top+152.)/down);
            vec2 bank=textureLod(cloudMap,vec3(ground/860.,.505),0.).rg;
            float cover=textureLod(cloudMap,vec3(ground.yx/367.,.44),0.).r;
            gray=mix(gray,.52+.32*bank.g,(.55*bank.r+.19*cover)*smoothstep(.20,.60,down));
        }
        vec4 packedLight=textureLod(deckLight,uv,0.);
        vec2 light=packedLight.xy+packedLight.zw/255.;
        float trans=1.-light.y,lum=light.x;
        if(trans<.96){
            float value=mix(lum/(1.-trans),.89,1.-smoothstep(.09,.28,down));
            float coverage=smoothstep(.11,.40,1.-trans);
            if(fullPrint){
                float cloud=value>.598?dots(clamp((.977-value)*2.44,0.,1.),.60,.99):press(value,1);
                gray=mix(gray,cloud,dots(coverage,1.,0.));
            }else if(softSky){
                float cloud=mix(.54,.945,smoothstep(.37,.99,value));
                gray=mix(gray,cloud,coverage);
            }else{
                float cloud=mix(.425,.993,smoothstep(.36,1.,value));
                float edge=smoothstep(.035,.72,1.-trans);
                gray=mix(gray,cloud,edge);
            }
        }
    }

    vec3 rgb=vec3(gray);
    if(climate==1){
        float cloud=textureLod(cloudMap,vec3(v.xz*.52+eye.xz*.00036,.42+.3*v.y),0.).r;
        rgb=vec3(.39,.425,.47)*gray*(1.-.56*cloud);
        rgb+=vec3(.56,.59,.63)*flash*(.38+.62*cloud);
        if(clearing>0.){
            // The first break in the bank frames the sun. The same
            // world-facing cloud edge travels overhead and clears aft.
            float edge=.50+.215*v.z+.16*abs(y-.03)+.215*(cloud-.45)-.10*exp(-4.*disc);
            edge=clamp(edge,.125,.875);
            float light=smoothstep(edge-.12,edge+.12,clearing);
            rgb=mix(rgb,sunrise(gray,y,disc),light);
        }
    }else if(climate==6){
        // Relay Zero. Keep the paper-white rails legible against a storm
        // bank cut in broad charcoal bands. No strobe or white frame.
        vec2 driftUV=v.xz*.52 + eye.xz*.00036;
        float bank=textureLod(cloudMap,vec3(driftUV,.38+.32*v.y),0.).r;
        float seam=exp(-6.*abs(y+.045));
        float soot=(.068+.165*gray+.12*seam)*(1.-.56*bank);
        if(!softSky) soot=mix(soot,floor(soot*13.)/13.,.58);
        rgb=vec3(soot+.12*flash*(.26+.74*bank));
    }else if(climate==2){
        float horizon=exp(-6.*abs(y));
        rgb=mix(vec3(.067,.058,.094),vec3(.37,.25,.35),horizon)*(.2+.8*gray);
        if(y<0.) rgb+=gray*vec3(.1,.085,.12)*smoothstep(0.,.36,-y);
        vec2 st=vec2(angle*820.,y*166.);
        float star=fract(sin(dot(floor(st),vec2(37.1,13.8)))*5317.);
        rgb+=vec3(step(.986,star)*(1.-smoothstep(.0,.17,length(fract(st)-.5)))*smoothstep(.09,.23,y));
        rgb+=vec3(.73,.76,.83)*(1.-smoothstep(.063,.066,disc)+.22*exp(-9.*disc));
    }else if(climate==3){
        rgb=mix(vec3(.61,.74,.72),vec3(.92,.93,.91),exp(-3.*abs(y)))*gray;
    }else if(climate==4){
        // The haze behind the city is uncoloured paper. Leave the sun's
        // horizontal plate dark, like the title screen.
        float haze=.61*exp(-7.*abs(y+.075));
        rgb=vec3(mix(gray,.86,haze*smoothstep(.15,.16,disc)));
    }else if(climate==5){
        rgb=sunrise(gray,y,disc);
    }
    color=vec4(rgb,1.);
}
)GLSL";

GLuint compile(GLenum type, const char *text) {
    GLuint result = glCreateShader(type);
    setShaderSource(result, text);
    glCompileShader(result);
    GLint ok = 0;
    glGetShaderiv(result, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char err[2048]{};
        glGetShaderInfoLog(result, sizeof(err), nullptr, err);
        throw std::runtime_error(std::string("Sky compilation failed: ") + err);
    }
    return result;
}
} // namespace

static GLuint linkSky(const char *fragment) {
    GLuint shader;
    GLuint vs = compile(GL_VERTEX_SHADER, vert), fs = compile(GL_FRAGMENT_SHADER, fragment);
    shader = glCreateProgram();
    glAttachShader(shader, vs);
    glAttachShader(shader, fs);
    glLinkProgram(shader);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(shader, GL_LINK_STATUS, &ok);
    if (!ok) {
        char err[2048]{};
        glGetProgramInfoLog(shader, sizeof(err), nullptr, err);
        throw std::runtime_error(std::string("Sky link failed: ") + err);
    }
    return shader;
}

void Sky::init() {
    volumeProgram = linkSky(volume);
    glUseProgram(volumeProgram);
    glUniform1i(glGetUniformLocation(volumeProgram, "cloudMap"), 2);
    glGenFramebuffers(1, &lightBuffer);
    glGenTextures(1, &lightMap);
    shader = linkSky(frag);
    glUseProgram(shader);
    glUniform1i(glGetUniformLocation(shader, "deckLight"), 3);
    glUniform1i(glGetUniformLocation(shader, "plates"), 0);
    glUniform1i(glGetUniformLocation(shader, "ridges"), 1);
    glUniform1i(glGetUniformLocation(shader, "cloudMap"), 2);
    glActiveTexture(GL_TEXTURE0);
    mountains = makeMountains();
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    clouds = makeClouds();
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindTexture(GL_TEXTURE_3D, 0);
    glGenVertexArrays(1, &vao);
    glUseProgram(0);
}

void Sky::prepare(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, int w, int h) {
    const int width = (w + 1) / 2, height = (h + 1) / 2;
    GLint previous = 0;
#ifdef SLIPSTREAM_QUEST
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous);
#endif
    glBindFramebuffer(GL_FRAMEBUFFER, lightBuffer);
    if (lightWidth != width || lightHeight != height) {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, lightMap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lightMap, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Cloud lighting target unavailable");
        glBindTexture(GL_TEXTURE_2D, 0);
        lightWidth = width;
        lightHeight = height;
    }
    glViewport(0, 0, width, height);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(volumeProgram);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_3D, clouds);
    glActiveTexture(GL_TEXTURE0);
    const auto unproject = glm::inverse(viewProjection);
    auto loc = [&](const char *n) { return glGetUniformLocation(volumeProgram, n); };
    glUniformMatrix4fv(loc("unproject"), 1, GL_FALSE, glm::value_ptr(unproject));
    glUniform1i(loc("softSky"), smooth());
    glUniform1i(loc("fullPrint"), mode == Halftone);
    glUniform3f(loc("eye"), cameraPosition.x, 24.f * std::tanh(cameraPosition.y / 24.f), -travel);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, previous);
}

void Sky::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, bool menu,
               int w, int h, GLuint atlas) {
    const auto unproject = glm::inverse(viewProjection);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    // The full-screen quad sits on the far plane. Early depth testing
    // leaves opaque aircraft, shop interiors and their materials alone.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glUseProgram(shader);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, lightMap);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_3D, clouds);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_ARRAY, mountains);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas);
    auto loc = [&](const char *n) { return glGetUniformLocation(shader, n); };
    glUniformMatrix4fv(loc("unproject"), 1, GL_FALSE, glm::value_ptr(unproject));
    glm::vec3 dir = glm::normalize(menu ? glm::vec3(.49f, .156f, -1.f) : glm::vec3(.39f, .125f, -1.f));
    glUniform3fv(loc("sun"), 1, glm::value_ptr(dir));
    glUniform1i(loc("softSky"), smooth());
    glUniform1i(loc("fullPrint"), mode == Halftone);
    glUniform1f(loc("pixel"), float(std::max(1, std::min(w / 1320, h / 890) + 1)));
    glUniform1i(loc("climate"), climate);
    glUniform1f(loc("flash"), flash);
    glUniform1f(loc("clearing"), clearing);
    glUniform1f(loc("drift"), .012f * std::sin(travel * .0016f));
    glUniform3f(loc("eye"), cameraPosition.x, 24.f * std::tanh(cameraPosition.y / 24.f), -travel);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_3D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}
