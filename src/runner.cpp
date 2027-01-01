#include "runner.hpp"
#if SLIPSTREAM_HAS_RUNNER
#include <cstring>
#include <glm/gtc/quaternion.hpp>
#include <png.h>
#include <stdexcept>

// This resource is conditional. Keep the web data in this same translation
// unit so the compiler decides inclusion exactly once on every platform.
#ifdef __EMSCRIPTEN__
extern "C" alignas(16) const unsigned char runnerRig[] = {
#embed "../assets/runner.bin"
};
extern "C" const unsigned char *const runnerRig_end = runnerRig + sizeof runnerRig;
#else
INCLUDE_ASSET(runnerRig, "runner.bin");
#endif

namespace {
// See tooling/runner.py for the bind space and material order.
struct Point {
    vec3 position, normal;
    vec2 uv;
    uint8_t joints[4];
    glm::vec4 weights;
    uint32_t material;
};
static_assert(sizeof(Point) == 56);
struct Source {
    const unsigned char *p = runnerRig;
    const unsigned char *take(size_t n) {
        if (n > size_t(runnerRig_end - p))
            throw std::runtime_error("Truncated runner mesh");
        auto data = p;
        p += n;
        return data;
    }
    uint32_t number() {
        uint32_t v;
        std::memcpy(&v, take(4), 4);
        return v;
    }
    void texture(GLuint id) {
        size_t length = number();
        png_image img{};
        img.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_memory(&img, take(length), length))
            throw std::runtime_error("Missing runner texture");
        img.format = PNG_FORMAT_RGBA;
        std::vector<unsigned char> data(PNG_IMAGE_SIZE(img));
        if (!png_image_finish_read(&img, nullptr, data.data(), 0, nullptr))
            throw std::runtime_error("Invalid runner texture");
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     data.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        png_image_free(&img);
    }
};
constexpr size_t jointCount = 47;
using Skeleton = std::array<mat4, jointCount>;

struct Model {
    std::array<vec3, jointCount> bind{};
    GLuint vao{}, prog{}, textures[5]{};
    struct Range {
        GLsizei first = 0, count = 0;
    };
    Range sections[2][5]{};
    Model() {
        Source src;
        if (std::memcmp(src.take(4), "RUN1", 4) || src.number() != jointCount)
            throw std::runtime_error("Unknown runner skeleton");
        auto nv = src.number(), ni = src.number();
        if (!nv || nv > 20000 || !ni || ni > 60000 || ni % 3)
            throw std::runtime_error("Invalid runner counts");
        std::memcpy(bind.data(), src.take(sizeof(bind)), sizeof(bind));
        std::vector<Point> vertices(nv);
        std::memcpy(vertices.data(), src.take(nv * sizeof(Point)), nv * sizeof(Point));
        std::vector<uint32_t> indices(ni);
        std::memcpy(indices.data(), src.take(ni * 4), ni * 4);
        // Keep the entire GLB for the title pose. In first person omit only
        // the rigid head so it can never cover the camera during a dive.
        std::vector<uint32_t> order;
        for (int view = 0; view < 2; view++) {
            for (unsigned m = 0; m < 5; m++) {
                Range &range = sections[view][m];
                range.first = int(order.size());
                for (unsigned i = 0; i < ni; i += 3) {
                    const auto &v = vertices.at(indices[i]);
                    if (v.material == m && (!view || v.joints[0] != 22))
                        order.insert(order.end(), indices.begin() + i, indices.begin() + i + 3);
                }
                range.count = int(order.size()) - range.first;
            }
        }
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        GLuint buffers[2];
        glGenBuffers(2, buffers);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
        glBufferData(GL_ARRAY_BUFFER, nv * sizeof(Point), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, order.size() * 4, order.data(), GL_STATIC_DRAW);
        for (unsigned k = 0; k < 5; k++)
            glEnableVertexAttribArray(k);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Point), nullptr);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)offsetof(Point, normal));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)offsetof(Point, uv));
        glVertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, sizeof(Point), (void *)offsetof(Point, joints));
        glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)offsetof(Point, weights));
        glActiveTexture(GL_TEXTURE1);
        glGenTextures(5, textures);
        for (GLuint texture : textures)
            src.texture(texture);
        glActiveTexture(GL_TEXTURE0);
        prog = shader(R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in uvec4 joints;
layout(location=4) in vec4 weights;
uniform mat4 bones[47], model, vp;
uniform vec3 eye;
uniform vec2 edge;
out vec3 N, P;
out vec2 st;
out float cuff;
void main(){
    mat4 b = weights.x*bones[joints.x]+weights.y*bones[joints.y]+
             weights.z*bones[joints.z]+weights.w*bones[joints.w];
    vec3 local = (b*vec4(position,1)).xyz;
    vec4 p = vec4(mat3(model)*local+(model[3].xyz-eye),1);
    st=uv; P=p.xyz;
    cuff=(joints.x==30u || joints.x==40u || joints.x==10u || joints.x==18u)?1.:0.;
    N=transpose(inverse(mat3(model*b)))*normal;
    gl_Position=vp*p;
    float a=float(gl_InstanceID)*.78539816;
    gl_Position.xy+=vec2(cos(a),sin(a))*edge*gl_Position.w;
}
)",
                      R"(#version 330 core
in vec3 N,P;
in vec2 st;
in float cuff;
out vec4 color;
uniform sampler2D plate, skin;
uniform vec3 ink,paper,accent;
uniform float pixel;
uniform vec2 edge;
uniform bool mono;
)" SLIP_FLIGHT_DEPTH R"(
void main(){
    gl_FragDepth=flightDepth();
    if(edge.x>0.) { color=vec4(ink,1); return; }
    vec3 paint=texture(skin,st).rgb;
    if(max(paint.r,max(paint.g,paint.b))<.17) { color=vec4(ink,1); return; }
    vec3 n=normalize(N), v=normalize(-P);
    if(dot(n,v)<0.)n=-n;
    float l=dot(n,normalize(vec3(-.57,.82,.39)));
    float rim=1.-smoothstep(.0,.24,dot(n,v));
    bool blue=paint.b>paint.r+.30;
    bool red=paint.r>paint.g+.23;
    bool white=max(paint.r,max(paint.g,paint.b))-min(paint.r,min(paint.g,paint.b))<.12;
    vec3 base=white?paper:clamp(paint*1.30,0.,1.);
    if(blue)base=mix(vec3(.085,.35,.96),accent,.095);
    if(red)base=paint.g<.14?vec3(.99,.16,.12):vec3(1.,.61,.14);
    if(mono)base=mix(ink,paper,blue?.42:red?.51:white?1.:.77);
    vec3 shade=mix(ink,base,white?.58:.42);
    vec3 top=mix(base,paper,white?0.:.36);
    float t=1.52+1.12*l+.26*dot(v,n)-.88*rim;
    if(white)t+=.21;
    t-=cuff*.64;
    t=clamp(t,0.,2.999);
    vec2 px=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
    float d=floor(fract(t)*8.+.5);
    float f=texelFetch(plate,ivec2(vec2(d,blue?3.:1.)*8.+mod(px,8.)),0).r;
    int k=int(floor(t)+step(.5,f));
    color=vec4(k==0?ink:k==1?shade:k==2?base:top,1);
}
)");
    }
    Skeleton retarget(const RunnerPose &pose) const {
        Skeleton bones;
        bones.fill(mat4(1));
        auto pin = [&](int id, vec3 point, mat3 rotation) {
            return T(point) * mat4(rotation) * T(-bind[id]);
        };
        // Map the bind segment onto both solved endpoints. Only stretch
        // along its axis, keeping the cross section round on long reaches.
        auto segment = [&](int i, vec3 start, vec3 end, float width) {
            vec3 src = bind[i + 1] - bind[i], dst = end - start;
            vec3 axis = glm::normalize(src);
            mat3 scale =
                mat3(width) + (glm::length(dst) / glm::length(src) - width) * glm::outerProduct(axis, axis);
            mat3 rotation = glm::mat3_cast(glm::quat(axis, glm::normalize(dst)));
            bones[i] = pin(i, start, rotation * scale);
        };
        // Hips, trunk and chest share one centre. Turn the head around
        // its neck rather than around the mesh's bounding box centre.
        const auto torso = pin(19, pose.centre, pose.body);
        for (int id : {4, 5, 13, 19})
            bones[id] = torso;
        bones[22] = pin(22, vec3(torso * glm::vec4(bind[22], 1)), pose.head);
        for (bool right : {false, true}) {
            const auto &s = right ? pose.right : pose.left;
            int arm = right ? 34 : 24, leg = right ? 14 : 6;
            segment(leg, s.hip, s.knee, pose.firstPerson ? 1.95f : glm::length(pose.body[0]));
            segment(leg + 1, s.knee, s.ankle, pose.firstPerson ? 1.95f : glm::length(pose.body[0]));
            mat4 shoe = pin(leg + 2, s.ankle, s.shoe);
            for (int i = 2; i <= 4; ++i)
                bones[leg + i] = shoe;
            segment(arm, s.shoulder, s.elbow, pose.firstPerson ? 1.75f : glm::length(pose.body[0]));
            segment(arm + 1, s.elbow, s.wrist, pose.firstPerson ? 1.75f : glm::length(pose.body[0]));
            auto palm = [](vec3 f, vec3 up) {
                vec3 across = glm::normalize(glm::cross(f, up));
                return mat3(across, glm::cross(across, f), -f);
            };
            mat3 rest = palm(glm::normalize(bind[arm + 3] - bind[arm + 2]), {0, 1, 0});
            mat3 hand = palm(s.fingers, s.knuckles);
            mat3 aim = hand * glm::transpose(rest);
            bones[arm + 2] = pin(arm + 2, s.wrist, aim * s.gloveScale);
            vec3 hinge = vec3(bones[arm + 2] * glm::vec4(bind[arm + 3], 1));
            mat3 curled = hand * mat3(X(-s.curl)) * glm::transpose(rest);
            bones[arm + 3] = pin(arm + 3, hinge, curled * s.gloveScale);
            // The cuff rotates less than the glove and stays over the wrist.
            vec3 cuff = glm::normalize(s.fingers + glm::normalize(s.wrist - s.elbow) * .6f);
            mat3 turn = glm::mat3_cast(glm::quat(glm::normalize(bind[arm + 2] - bind[arm + 1]), cuff));
            bones[arm + 6] = pin(arm + 2, s.wrist, turn * s.gloveScale);
        }
        return bones;
    }
    void render(Renderer &r, const RunnerPose &pose, const mat4 &model) const {
        auto bones = retarget(pose);
        auto loc = [&](const char *name) { return glGetUniformLocation(prog, name); };
        glUseProgram(prog);
        glBindVertexArray(vao);
        glUniformMatrix4fv(loc("bones[0]"), bones.size(), GL_FALSE, glm::value_ptr(bones[0]));
        glUniformMatrix4fv(loc("vp"), 1, GL_FALSE, glm::value_ptr(r.relativeVP));
        glUniformMatrix4fv(loc("model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(loc("eye"), 1, glm::value_ptr(r.eye));
        glUniform1f(loc("pixel"), r.h >= 970 ? 2 : 1);
        auto rgb = [&](const char *name, unsigned c) {
            glUniform3fv(loc(name), 1, glm::value_ptr(channels(c) / 255.f));
        };
        const auto &p = r.theme();
        rgb("ink", p.ink);
        rgb("paper", p.paper);
        rgb("accent", p.accent);
        const vec3 accent = channels(p.accent);
        glUniform1i(loc("mono"), accent.r == accent.g && accent.r == accent.b);
        glUniform1i(loc("plate"), 0);
        glUniform1i(loc("skin"), 1);
        const auto &ranges = sections[pose.firstPerson];
        // Draw the silhouette in screen space. Split UV seams and flat
        // shaded faces then meet with a continuous two-pixel ink edge.
        auto offset = [](int start) { return reinterpret_cast<void *>(sizeof(uint32_t) * start); };
        float edge = max(1.f, (pose.firstPerson ? 1.6f : 2.55f) * r.h / 810.f);
        glUniform2f(loc("edge"), 2 * edge / r.w, 2 * edge / r.h);
        glDepthMask(GL_FALSE);
        glDrawElementsInstanced(GL_TRIANGLES, ranges[4].first + ranges[4].count - ranges[0].first,
                                GL_UNSIGNED_INT, offset(ranges[0].first), 8);
        glDepthMask(GL_TRUE);
        glUniform2f(loc("edge"), 0, 0);
        glActiveTexture(GL_TEXTURE1);
        for (unsigned m = 0; m < 5; m++) {
            if (!ranges[m].count)
                continue;
            glBindTexture(GL_TEXTURE_2D, textures[m]);
            glDrawElements(GL_TRIANGLES, ranges[m].count, GL_UNSIGNED_INT, offset(ranges[m].first));
        }
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(r.prog);
    }
};
} // namespace

void drawRunner(Renderer &r, const RunnerPose &pose, const mat4 &model) {
    static const Model rig;
    rig.render(r, pose, model);
}

void drawRunnerTitle(Renderer &r, float t, float fov) {
    RunnerPose pose;
    pose.firstPerson = false;
    // A suspended stride. Opposed arms and legs, with the head turning
    // slightly after the shoulders. Keep both shoes clear of the trunk.
    const float bob = sinf(2.85f * t), swing = sinf(2.85f * t - .61f);
    pose.body = mat3(X(-.29f + .04f * swing) * Y(.23f + .045f * bob));
    pose.head = mat3(Y(.835f + .049f * sinf(t * 1.5f)) * X(-.065f + .036f * swing) * Z(.055f));
    for (float s : {-1.f, 1.f}) {
        auto &side = s < 0 ? pose.left : pose.right;
        side.hip = pose.body * vec3(s * .0526f, -.1094f, 0);
        side.shoulder = pose.body * vec3(s * .094f, .0646f, 0);
        bool front = s < 0;
        side.knee =
            side.hip + glm::normalize(front ? vec3(-.045f, -.41f, -1) : vec3(.15f, -.7f, .86f)) * .085f;
        side.ankle = side.knee + glm::normalize(front ? vec3(.07f, -.84f - .10f * bob, -1)
                                                      : vec3(.05f, .19f + .08f * swing, 1)) *
                                     .135f;
        side.shoe = mat3(Y(front ? -.32f : .07f) * X(front ? .27f + .075f * swing : -1.68f + .115f * bob) *
                         Z(front ? .08f : -.21f));
        side.elbow = side.shoulder +
                     glm::normalize(front ? vec3(-.88f, -.88f, .86f) : vec3(.37f, -.64f, -.86f)) * .10f;
        side.wrist = side.elbow + glm::normalize(front ? vec3(-.36f, .17f + .16f * bob, 1)
                                                       : vec3(.1f, .43f + .17f * bob, -1)) *
                                      .139f;
        side.fingers = glm::normalize(front ? vec3(-.13f, .11f + .17f * swing, 1) : vec3(-.04f, .97f, -.58f));
        side.knuckles = {s, .32f, .11f};
        side.curl = front ? .87f : 1.23f;
    }
    float u = 1 - ease(r.form), ratio = float(r.w) / r.h;
    float extent = .747f, depth = extent / tanf(glm::radians(fov) * .5f);
    vec3 centre{extent * ratio * (.434f + 1.6f * u), -.067f + .017f * bob, -depth};
    mat4 m = T(centre) * Y(1.81f + .055f * sinf(t * .97f) - u * 2.7f) * Z(-.1f + .033f * swing - u * .6f);
    drawRunner(r, pose, m);
}
#endif // SLIPSTREAM_HAS_RUNNER
