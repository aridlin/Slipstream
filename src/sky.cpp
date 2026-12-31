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

// A panorama of three snow belts. Ridge and fracture maps share a horizontal
// period. Each broad facet breaks into smaller valleys as it runs downhill.
GLuint makeMountains() {
    constexpr int width = 8192, height = 576;
    using Strip = std::array<float, width>;
    // Coverage lets the low-contrast mode filter the skyline without a
    // black fringe from empty sky texels. Standard mode reads rg as before.
    std::vector<uint8_t> pixels(width * height * 3);
    Random rng{81451};
    auto ridge = [&](int size, float amplitude) {
        Strip strip{}, stops;
        for (int p = size; p >= 2; p /= 2) {
            for (int i = 0; i < width / p; i++)
                stops[i] = rng.next() - .5f;
            for (int i = 0; i < width; i++)
                strip[i] +=
                    std::lerp(stops[i / p], stops[((i + p) % width) / p], float(i % p) / p) * amplitude;
            amplitude *= .54f;
        }
        return strip;
    };
    for (int layer = 0; layer < 3; layer++) {
        auto peak = ridge(256, 165.f);
        auto fold = ridge(128, 70.f);
        auto crag = ridge(32, 23.f);
        for (int x = 0; x < width; x++) {
            // Reserve open space behind the playable route. The two nearest
            // summits frame the center in the initial forward-facing view.
            float axis = float(std::min(x, width - x));
            float a = std::clamp((axis - 220.f) / 620.f, 0.f, 1.f);
            peak[x] = 354 - 69 * layer + (.49f + .65f * a) * peak[x] + a * 54;
            if (layer == 1)
                peak[x] += std::max(0.f, 140.f - std::abs(axis - (x < width / 2 ? 850.f : 676.f)) * .86f);
        }
        for (int x = 0; x < width; x++) {
            int top = std::min(height - 1, int(peak[x]));
            for (int y = top; y >= 0; y--) {
                int depth = top - y;
                int u =
                    (x + width + int(depth * .54f + crag[(y + x) % width] * .48f + fold[x] * depth * .002f)) %
                    width;
                int t = (x + width - int(depth * .78f + crag[(u + depth) % width])) % width;
                float gradient = peak[(u + 11) % width] - peak[(u + width - 11) % width];
                float face = gradient + .54f * (fold[t] - fold[u]);
                float snowline = 34 + crag[t] + .39f * fold[u] + .35f * (top - 347);
                bool light = face < 0;
                bool snow = depth < snowline + (light ? 16.f : -15.f);
                float tone;
                if (snow)
                    tone = light ? .98f : .84f;
                else if (light)
                    tone = gradient < -9 ? .9f : .81f;
                else
                    tone = gradient > 12 ? .60f : .73f;
                tone -= layer * .08f;
                // Low glacial haze dissolves the roots of each massif.
                float fog = std::clamp((depth - 60.f) / 148.f, 0.f, 1.f);
                tone = std::lerp(tone, .81f, fog * .9f);
                auto idx = (y * width + x) * 3;
                pixels[idx] = uint8_t(std::clamp(tone, .2f, 1.f) * 255.f);
                pixels[idx + 1] = light ? 4 : 3;
                pixels[idx + 2] = 255;
            }
        }
    }
    GLuint result;
    glGenTextures(1, &result);
    glBindTexture(GL_TEXTURE_2D, result);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec2 ndc=p*2.-1.;
    gl_Position=vec4(ndc,0.,1.);
    ray=(unproject*vec4(ndc,0.,1.)).xyz;
}
)GLSL";

const char *frag = R"GLSL(#version 330 core
uniform sampler2D plates,ridges;
uniform sampler3D cloudMap;
uniform vec3 eye;
uniform vec3 sun;
uniform float pixel,drift;
uniform bool softSky;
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

void main(){
    float gray;
    vec3 v=normalize(ray);
    float y=v.y;
    float disc=distance(v,sun);
    if(softSky){
        // No screen-space coverage patterns anywhere in this mode.
        gray=mix(.925,.76,smoothstep(.015,.72,y));
        float solar=mix(.49,.69,smoothstep(-.17,.02,y-sun.y));
        gray=mix(solar,gray,smoothstep(.156,.160,disc));
    }else{
        gray=dots(.56*smoothstep(.06,.68,y),.51,.95);
        if(disc<.158)
            gray=press(.61-.45*(1.-smoothstep(-.17,.02,y-sun.y)),1);
    }
    // Slight forward drift shifts the distant skyline outwards. A second,
    // faster depth layer comes from the turbulent cloud volume.
    float angle=atan(v.x,-v.z)/6.283185307+drift*v.x;
    float h=(y+.34)*2.26;
    if(h<1.){
        if(softSky){
            vec3 g=textureLod(ridges,vec2(angle,h),1.65).rgb;
            float rock=.36+.51*g.r/max(g.b,.001);
            gray=mix(gray,rock,g.b);
        }else{
            vec2 g=texture(ridges,vec2(angle,h)).rg;
            if(g.r>.01)gray=press(g.r,int(g.g*255.+.5));
        }
    }
    if(softSky)
        gray=mix(gray,.72-.14*smoothstep(.33,.90,-y),smoothstep(.24,.35,-y));
    else if(y<-.33)gray=press(.70-.21*smoothstep(.33,.90,-y),1);
    // Integrate light through a fixed layer below the aircraft. Progress
    // through a stable world volume creates parallax at every view angle.
    float down=-v.y;
    float top=32.+eye.y;
    if(down>.035){
        float trans=1.,lum=0.;
        // In the smooth mode, take half-steps to suppress grazing-angle
        // bands that the screen-tone pattern would otherwise mask.
        int steps=softSky?64:32;
        float stepSize=1./float(steps);
        for(int i=0;i<steps;i++){
            float h=(float(i)+.5)*stepSize;
            float t=(top+h*52.)/down;
            if(t>620.||trans<.025)break;
            vec2 pos=eye.xz+v.xz*t;
            pos.x+=22.*sin(pos.y*.0082);
            vec2 cell=textureLod(cloudMap,vec3(pos/480.,h),0.).rg;
            float wisps=textureLod(cloudMap,vec3(pos.yx/87.,.61+.28*h),0.).r;
            float a=clamp(cell.r*(.82+.58*wisps)-.023,0.,1.)*(1.-smoothstep(325.,620.,t))*.49;
            if(softSky)a=1.-sqrt(1.-a);
            lum+=a*trans*cell.g;
            trans*=1.-a;
        }
        if(trans<.96){
            float value=mix(lum/(1.-trans),.89,1.-smoothstep(.09,.28,down));
            float coverage=smoothstep(.11,.40,1.-trans);
            if(softSky){
                float cloud=mix(.54,.945,smoothstep(.37,.99,value));
                gray=mix(gray,cloud,coverage);
            }else{
                float cloud=value>.598?dots(clamp((.977-value)*2.44,0.,1.),.60,.99):press(value,1);
                gray=mix(gray,cloud,dots(coverage,1.,0.));
            }
        }
    }

    color=vec4(vec3(gray),1.);
}
)GLSL";

GLuint compile(GLenum type, const char *text) {
    GLuint result = glCreateShader(type);
    glShaderSource(result, 1, &text, nullptr);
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

void Sky::init() {
    GLuint vs = compile(GL_VERTEX_SHADER, vert), fs = compile(GL_FRAGMENT_SHADER, frag);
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
    glUseProgram(shader);
    glUniform1i(glGetUniformLocation(shader, "plates"), 0);
    glUniform1i(glGetUniformLocation(shader, "ridges"), 1);
    glUniform1i(glGetUniformLocation(shader, "cloudMap"), 2);
    glActiveTexture(GL_TEXTURE0);
    mountains = makeMountains();
    clouds = makeClouds();
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindTexture(GL_TEXTURE_3D, 0);
    glGenVertexArrays(1, &vao);
    glUseProgram(0);
}

void Sky::draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, bool menu,
               int w, int h, GLuint atlas) {
    const glm::mat4 rotation = glm::translate(viewProjection, cameraPosition);
    const auto unproject = glm::inverse(rotation);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(shader);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_3D, clouds);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mountains);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas);
    auto loc = [&](const char *n) { return glGetUniformLocation(shader, n); };
    glUniformMatrix4fv(loc("unproject"), 1, GL_FALSE, glm::value_ptr(unproject));
    glm::vec3 dir = glm::normalize(menu ? glm::vec3(.49f, .156f, -1.f) : glm::vec3(.39f, .125f, -1.f));
    glUniform3fv(loc("sun"), 1, glm::value_ptr(dir));
    glUniform1i(loc("softSky"), smooth);
    glUniform1f(loc("pixel"), float(std::max(1, std::min(w / 1320, h / 890) + 1)));
    glUniform1f(loc("drift"), .012f * std::sin(travel * .0016f));
    glUniform3f(loc("eye"), cameraPosition.x, 24.f * std::tanh(cameraPosition.y / 24.f), -travel);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_3D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}
