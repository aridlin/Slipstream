#include "materials.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace {
constexpr int size = 512;
enum Layer { Paint, Metal, Cloth, Layers };
GLuint normals, roughness;

unsigned char encode(float x) {
    return static_cast<unsigned char>(std::clamp(x, 0.f, 1.f) * 255.f + .5f);
}
int index(int x, int y) {
    return ((y + size) % size) * size + (x + size) % size;
}

// Repeatable grain. It shouldn't depend on the run seed, world position or time.
float grain(uint32_t n) {
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return n / 4294967296.f - .5f;
}

// Heights in texels, ambient occlusion and perceptual roughness.
struct Texel {
    float height, ao, rough;
};
Texel surface(int layer, int x, int y) {
    float noise = grain(index(x, y));
    if (layer == Metal) {
        float brushed = grain(y + 3748) * .72f + noise * .28f;
        return {.18f * brushed, .99f, .34f + .28f * brushed};
    }
    if (layer == Cloth) {
        constexpr float thread = 6.283185307f / 16;
        // Each strand rises over the crossing strand then passes beneath the next.
        float a = cosf(x * thread), b = cosf(y * thread);
        float warp = .5f + .5f * cosf(.5f * x * thread) * cosf(.5f * y * thread);
        float nap = warp * a + (1 - warp) * b;
        return {1.15f * nap + noise * .25f, .95f + .045f * nap, .88f - .065f * nap + noise * .09f};
    }

    // One four-metre repeat comprises two paint panels. Keep both seams
    // off the centreline. Rivet heads have a raised dome and a recessed lip.
    float u = std::abs(x % (size / 2) - size / 4), v = std::abs(y - size / 2);
    float gap = 1.f - glm::smoothstep(.42f, 2.1f, std::min(u, v));
    auto rivet = [](float d, int along) {
        float a = d - 6.f, b = along % 32 - 16.f;
        return std::sqrt(a * a + b * b);
    };
    float r = std::min(rivet(u, y), rivet(v, x));
    float cap = 1.f - glm::smoothstep(.3f, 2.2f, r);
    float lip = 1.f - glm::smoothstep(.05f, .9f, std::abs(r - 2.f));
    return {.84f * cap - .3f * lip - 1.42f * gap + noise * .064f, 1.f - .88f * gap - .69f * lip - .1f * cap,
            .57f + noise * .10f + .19f * gap - .28f * cap};
}
void upload(GLuint &id, GLenum format, GLenum layout, const unsigned char *data) {
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D_ARRAY, id);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, format, size, size, Layers, 0, layout, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
}
} // namespace

void initMaterials(GLuint program) {
    constexpr int area = size * size;
    std::vector<unsigned char> normalMap(4 * Layers * area), roughMap(Layers * area);
    std::vector<Texel> tile(area);
    for (int layer = 0; layer < Layers; layer++) {
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
                tile[index(x, y)] = surface(layer, x, y);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) {
                int i = index(x, y), dst = layer * area + i;
                // Wrapped centred differences give continuous derivatives across tile edges.
                glm::vec3 N = glm::normalize(
                    glm::vec3(tile[index(x - 1, y)].height - tile[index(x + 1, y)].height,
                              tile[index(x, y - 1)].height - tile[index(x, y + 1)].height, 2.f));
                for (int c = 0; c < 3; c++)
                    normalMap[dst * 4 + c] = encode(.5f + .5f * N[c]);
                normalMap[dst * 4 + 3] = encode(tile[i].ao);
                roughMap[dst] = encode(tile[i].rough);
            }
    }
    glActiveTexture(GL_TEXTURE4);
    upload(normals, GL_RGBA8, GL_RGBA, normalMap.data());
    glActiveTexture(GL_TEXTURE5);
    upload(roughness, GL_R8, GL_RED, roughMap.data());
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "normalMaps"), 4);
    glUniform1i(glGetUniformLocation(program, "roughMaps"), 5);
    glActiveTexture(GL_TEXTURE0);
}
void bindMaterials() {
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D_ARRAY, normals);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D_ARRAY, roughness);
    glActiveTexture(GL_TEXTURE0);
}

const char *materialGLSL = R"(
in vec3 localP, localN;
uniform mat4 model;
uniform sampler2DArray normalMaps,roughMaps;

// XY slope, occlusion and roughness. Supply explicit gradients because
// close planar surfaces sample just one projection of the triplanar map.
vec4 materialSample(vec2 p,float layer,vec2 dx,vec2 dy) {
    vec3 uvw=vec3(p,layer);
    vec4 n=textureGrad(normalMaps,uvw,dx,dy);
    float r=textureGrad(roughMaps,uvw,dx,dy).r;
    return vec4((2.*n.xy-1.)/max(.48,n.z*2.-1.),n.a,r);
}
float surfaceDetail(inout vec3 N,vec3 V,vec3 style,float dist){
    vec3 dx=dFdx(localP),dy=dFdy(localP);
    if(style.z<.1 || style.y<0. || dist>36.)return 0.;
    // Mesh ink distinguishes airframe paint, exposed hardware and fabric.
    bool fabric=style.y>3.5 && style.y<4.5 && style.z>.28 && style.x<1.6;
    bool paint=style.y>2.5 && style.y<4.5 && style.x>1.75 && (style.y>3.5 || style.z>.3);
    float layer=fabric?2.:(paint?0.:1.);
    float tile=fabric?6.25:(paint?.25:2.);
    vec3 p=localP*tile;
    dx*=tile;dy*=tile;
    vec3 L=normalize(localN);
    vec3 w=L*L;
    w=w*w*w;
    w/=dot(w,vec3(1));
    vec4 X=w.x>.001?materialSample(p.yz,layer,dx.yz,dy.yz)*w.x:vec4(0);
    vec4 Y=w.y>.001?materialSample(p.xz,layer,dx.xz,dy.xz)*w.y:vec4(0);
    vec4 Z=w.z>.001?materialSample(p.xy,layer,dx.xy,dy.xy)*w.z:vec4(0);
    vec3 slope=vec3(0,X.xy)+vec3(Y.x,0,Y.y)+vec3(Z.xy,0);
    mat3 basis=mat3(normalize(model[0].xyz),normalize(model[1].xyz),normalize(model[2].xyz));
    float fade=1.-smoothstep(8.,36.,dist);
    vec3 deviation=basis*slope;
    N=normalize(N+fade*(deviation-N*dot(N,deviation))*(fabric?.31:.76));
    float rough=X.w+Y.w+Z.w;
    vec3 light=normalize(vec3(-.57,.82,.29));
    vec3 H=light+V;
    H*=inversesqrt(max(dot(H,H),1e-6));
    float spec=pow(max(0.,dot(H,N)),mix(112.,7.,rough));
    float gloss=(1.-rough)*(1.-rough);
    float occlusion=1.-(X.z+Y.z+Z.z);
    return fade*(spec*gloss*1.12*max(0.,dot(N,light))-occlusion*1.24);
}
)";
