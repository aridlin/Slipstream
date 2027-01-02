#include "packed.hpp"
#include "fracture_render.inc"
#include "climbrails.hpp"
#include "render.hpp"
#include "materials.hpp"
#include "vehicles.hpp"
#include "carrier.hpp"
#include "suit.hpp"
#include "sova_pose.hpp"
#include "runner.hpp"
#include "taxi.hpp"
#include "wiring.hpp"
#include "bazaar.hpp"
#include "rescue.hpp"
#include "threats.hpp"
#include <cstring>
#include <png.h>
#include "room.hpp"
#include "briefing.hpp"
#include <random>
#include <glm/gtc/quaternion.hpp>
#include <stdexcept>
MESH_DATA(aircraft, "airframes.xz");
MESH_DATA(rigged, "rig.xz");
INCLUDE_ASSET(plateData, "press.png");
GLuint shader(const char *v, const char *f) {
    GLuint p = glCreateProgram();
    char log[4096];
    int ok;
    for (int k = 0; k < 2; k++) {
        GLuint s = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        setShaderSource(s, k ? f : v);
        glCompileShader(s);
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            glGetShaderInfoLog(s, sizeof log, nullptr, log);
            throw std::runtime_error(log);
        }
        glAttachShader(p, s);
        glDeleteShader(s);
    }
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        throw std::runtime_error(log);
    }
    return p;
}
GLuint greyTex(int w, int h, const unsigned char *pixels, bool filter) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    for (auto i : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER})
        glTexParameteri(GL_TEXTURE_2D, i, filter ? GL_LINEAR : GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    return tex;
}
void Mesh::upload(const void *ptr, int count, bool dynamic) {
    if (!vao) {
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buf);
        glBindBuffer(GL_ARRAY_BUFFER, buf);
        for (unsigned i = 0; i < 3; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)(sizeof(vec3) * i));
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    n = count;
    // Keep a conservative box for static geometry. Streams change every
    // frame, so the particles and character never pay for a bounds scan.
    extent = vec3(-1.f);
    if (!dynamic && count > 0) {
        vec3 lo(1e20f), hi(-1e20f);
        const auto *bytes = static_cast<const unsigned char *>(ptr);
        for (int i = 0; i < count; ++i) {
            vec3 p;
            std::memcpy(&p, bytes + i * sizeof(Vertex), sizeof(p));
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
        }
        center = (hi + lo) * .5f;
        extent = (hi - lo) * .5f + vec3(.005f);
    }
    glBufferData(GL_ARRAY_BUFFER, n * sizeof(Vertex), ptr, dynamic ? GL_STREAM_DRAW : GL_STATIC_DRAW);
}
namespace {
void quad(std::vector<Vertex> &v, vec3 a, vec3 b, vec3 c, vec3 d, float tone, float pattern = 3) {
    for (vec3 p : {a, b, c, a, c, d})
        v.push_back({p, {0, 1, 0}, {tone, pattern, 0}});
}
} // namespace
#include "refuel_render.inc"
#include "thermal_render.inc"
#include "echo_visual.inc"
void Renderer::init() {
    sky.init();
    district.init();
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, plateData, plateData_end - plateData))
        throw std::runtime_error("Missing atlas");
    img.format = PNG_FORMAT_GRAY;
    std::vector<unsigned char> bytes(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, bytes.data(), 0, nullptr))
        throw std::runtime_error("Invalid atlas");
    plate = greyTex(img.width, img.height, bytes.data());
    png_image_free(&img);
    auto import = [](Mesh *m, int n, const unsigned char *b, const unsigned char *end) {
        for (int j = 0; j < n; j++) {
            uint32_t count = 0;
            std::memcpy(&count, b, 4);
            b += 4;
            if (count > 100000 || size_t(end - b) < count * sizeof(Vertex))
                throw std::runtime_error("Invalid mesh");
            m[j].upload(b, count);
            b += count * sizeof(Vertex);
        }
        if (b != end)
            throw std::runtime_error("Bad mesh count");
    };
    import(planes, 10, aircraft, aircraft_end);
    import(parts, 17, rigged, rigged_end);
    prog = shader(R"(#version 330 core
 layout(location=0)in vec3 position;
 layout(location=1)in vec3 normal;
 layout(location=2)in vec3 tint;
 uniform mat4 model,vp;
 uniform vec3 camera;
 out vec3 w,n,style,localP,localN;
 void main(){
 w=mat3(model)*position+(model[3].xyz-camera);
 localP=position; localN=normal; n=mat3(model)*normal;style=tint;gl_Position=vp*vec4(w,1);}
 )",
                  (std::string("#version 330 core\n") + materialGLSL + SLIP_FLIGHT_DEPTH R"(
 uniform vec3 camera,feet;
 uniform sampler2D plate;
 uniform float pixel;
 uniform bool softSky, iconPass;
 in vec3 w,n,style;out vec4 color;
 uniform vec3 inks[4];
 uniform float daylight;
 uniform vec2 stormBand;
 uniform bool ghostPass;
 uniform float echoInk;
 uniform float sheared;
 void main(){
   gl_FragDepth=iconPass ? gl_FragCoord.z : flightDepth();
   if(sheared!=0. && localP.z<6. && sheared*localP.x>3.1+.19*sin(11.*localP.z)+.1*cos(17.*localP.y)) discard;
   if(ghostPass){
       if(mod(floor(gl_FragCoord.x/2.)+floor(gl_FragCoord.y/2.),2.)<1.) discard;
       color=vec4(.47,.95,.94,1.);return;
   }
   vec3 N=normalize(n),V=normalize(-w);
   if(echoInk>0.){
       // Stationary screen-printed gaps, no flicker or extra palette colour.
       vec2 p=floor(gl_FragCoord.xy/pixel);
       float stipple=(mod(p.x*7.+p.y*11.,17.)+.5)/17.;
       if(stipple>=echoInk*smoothstep(.86,1.81,length(w))) discard;
       if(style.y < -4.5){
           int tint=abs(style.z)>.57 ? 0 : clamp(int(style.x+.5),0,3);
           color=vec4(inks[tint]/255.,1.);return;
       }
       float rim=abs(dot(N,V));
       float cut=mod(p.x+2.*p.y,13.);
       if(cut<2. && rim>.37) discard;
       float light=dot(N,vec3(-.57,.82,.29))*sign(dot(N,V));
       int wash=light<-.1 ? 1 : (light>.69 && style.x>1. ? 3 : 2);
       int tint=rim<.38 ? 0 : (cut<4. ? 3 : wash);
       color=vec4(inks[tint]/255.,1.);return;
   }
   if(dot(N,V)<0.)N=-N;
   float glint=surfaceDetail(N,V,style,length(w));
   float t=style.x+style.z*(dot(N,normalize(vec3(-.57,.82,.29)))*1.38-.48);
   t+=glint;
   float height=(feet.y-camera.y)-w.y;
   if(height>=-.12&&height<8.&&N.y>.44){
     float shadow=1.-smoothstep(.20,.41+.06*height,length((feet.xz-camera.xz)-w.xz));
     t-=shadow*max(.35,2.4-.32*height);
   }
   t-=(1.-smoothstep(.035,.14,abs(dot(V,N))))*min(style.z*3.,1.16);
   vec2 px=floor(vec2(gl_FragCoord.x,-gl_FragCoord.y)/pixel);
   if(style.y< -3.5){
     // Dither the searchlight volume without hiding the next deck.
     if(mod(px.x+px.y*3.,9.)>1.) discard;
     color=vec4(.76,.72,.81,1.); return;
   }
   if(style.y< -2.5){
     color=vec4(vec3(.16,.18,.19)+vec3(.59,.62,.59)*t*.333,1.);return;
   }
   if(style.y< -1.5){
     color=vec4(t<1. ? vec3(.24,1.,.74) : t<2.5 ? vec3(1.,.21,.1) : vec3(1.),1.);return;
   }
   if(style.y<0.){
     float g=softSky?.89:((mod(px.x+px.y,4.)<1.)?.58:.99);
     color=vec4(vec3(g),1.);return;
   }
   t=clamp(mix(t,2.25,smoothstep(98.,296.,length(w))),0.,3.);
   float d=floor(fract(t)*8.+.5);
   float f=texelFetch(plate,ivec2(vec2(d,style.y)*8.+mod(px,8.)),0).r;
   // The next deck can already be in daylight while rain still
   // lashes the wing underfoot. Keep the four inks unchanged.
   float light=daylight;
   if(!iconPass && stormBand.y>0.)
       light=mix(daylight,1.,smoothstep(0.,1.,stormBand.x-w.z*stormBand.y));
   color=vec4(inks[clamp(int(floor(t)+step(.5,f)),0,3)]/255.*light,1.);
 }
 )")
                      .c_str());
    initMaterials(prog);
    modelLoc = glGetUniformLocation(prog, "model");
    setTheme(0);
    for (int k = 0; k < 2; k++) {
        std::vector<Vertex> v;
        for (int s : {-1, 1})
            for (float start : {7.98f, 9.12f})
                for (int i = 0; i < 9; i++) {
                    auto p = [&](int j, float l) {
                        float u = j / 9.f, x = s * u * .72f, z = -start + .51f * u - l;
                        return vec3(x, roof(false, x, z) + .034f, z);
                    };
                    quad(v, p(i, 0), p(i, .46f), p(i + 1, .46f), p(i + 1, 0), k ? 3 : 0);
                }
        marks[k].upload(v.data(), v.size());
    }
}
void Renderer::setTheme(size_t index) {
    themeIndex = index % std::size(themes);
    customActive = false;
    applyTheme();
}
void Renderer::applyTheme() {
    const auto &p = theme();
    glUseProgram(prog);
    const unsigned inks[] = {p.ink, p.shadow, p.accent, p.paper};
    GLfloat rgb[12];
    for (size_t i = 0; i < std::size(inks); ++i) {
        const auto color = channels(inks[i]);
        std::copy_n(glm::value_ptr(color), 3, rgb + i * 3);
    }
    glUniform3fv(glGetUniformLocation(prog, "inks[0]"), 4, rgb);
}
void Renderer::draw(Mesh &m, const mat4 &model) {
    if (!m.n)
        return;
    if (worldSpace && m.extent.x >= 0) {
        // Transform six clip planes into mesh space. Reject only if every
        // corner is outside the same plane, including for nonuniform scales.
        mat4 relative = model;
        relative[3] -= glm::vec4(eye, 0);
        mat4 planes = glm::transpose(relativeVP * relative);
        for (int axis = 0; axis < 3; ++axis)
            for (float sign : {-1.f, 1.f}) {
                const auto p = planes[3] + sign * planes[axis];
                if (glm::dot(vec3(p), m.center) + p.w + glm::dot(glm::abs(vec3(p)), m.extent) < -.005f)
                    return;
            }
    }
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES, 0, m.n);
}
void Renderer::jet(int id, const mat4 &model, float t, float flap, float turn, float power, float seizure) {
    draw(planes[id], model);
    auto hinge = [&](int i, vec3 anchor, vec3 axis, float angle) {
        draw(parts[i], model * glm::rotate(T(anchor), angle, glm::normalize(axis)) * T(-anchor));
    };
    for (int s : {-1, 1}) {
        hinge(id * 2 + (s > 0), {0, -1.325f, 1.15f}, {1, .038f * s, .12f * s}, flap + turn * s);
        // Integrate the failing turbine down to a stop. The opposite fan
        // retains cruise speed and the angle is deterministic under rewind.
        float loss = max(0.f, s * seizure);
        float spin = (t - .5f * loss * loss * Craft::failureTime) * 39.f + power * 7 + s * .4f;
        hinge(12 + (s > 0), {5.28f * s, -2.89f, -5.1f}, {0, 0, 1}, spin);
    }
    hinge(14 + id % 3, {0, -1.26f, 11.8324f}, {0, 5.23f, 1.3018f}, -turn * 1.35f);
}
void Renderer::rotorcraft(const mat4 &m, float t) {
    draw(planes[6], m);
    draw(planes[7], m * T({0, 2.03f, 0}) * X(-.028f) * Y(24.5f * t));
    draw(planes[8], m * T({.32f, 1.22f, 8.23f}) * X(71 * t) * Z(-1.57079633f));
}
void Renderer::trail(Craft &d, float t) {
    // Both wingtips sample the same 16 past poses. Preserve strip order.
    std::array<Pose, 16> past;
    for (int i = 0; i < 16; ++i)
        past[i] = d.at(t - (i + 1) * .042f);
    for (int s : {-1, 1}) {
        if (d.sheared == s)
            continue;
        vec3 prev = d.pose.world({s * 13.97f, -.79f, d.style == 3 ? 9.18f : 3.2f});
        for (int i = 1; i <= 16; i++) {
            float age = i * .042f;
            vec3 next = past[i - 1].world({s * 13.97f, -.79f, d.style == 3 ? 9.18f : 3.2f});
            next.y -= age * .4f;
            vec3 u = glm::normalize(glm::cross(next - prev, eye - prev)) * float(.042f + .14f * age);
            if (i < 11 || i % 2)
                quad(strip, prev - u, prev + u, next + u, next - u, 3, -1);
            prev = next;
        }
    }
}
// The camera follows the weapon sight line, so depth does not affect aim.
// Check the boom against local hull sections before leaving first person.
static bool chaseClear(const Game &g, vec3 origin, vec3 back) {
    for (const auto &d : g.fleet) {
        if (d.wreck >= 0 || abs(origin.z - d.pose.p.z) > 24)
            continue;
        vec3 a = d.pose.local(origin), step = glm::transpose(d.pose.rot) * back / 25.f;
        for (int i = 1; i <= 25; ++i) {
            vec3 p = a + step * float(i);
            Column c = profile(d.hull(), p.x, p.z);
            for (int k = 0; k < c.n; ++k)
                if (p.y > c.parts[k].lo - .15f && p.y < c.parts[k].hi + .15f)
                    return false;
        }
    }
    return true;
}
void Renderer::render(Game &g, int width, int height, float now, bool menu, float verticalFov, const TrainingOffer *offer) {
    w = width;
    h = height;
    float ratio = float(w) / h, t = menu ? now : g.time;
    vec3 feet(0, 200, 0);
    mat4 camera(1);
    float fov = 48;
    following = false;
    const bool reel = reelCamera && !menu && !g.shop && opening < 0 && room < 0 && ending < 0;
    if (opening >= 0)
        prologueCamera(*this, camera, fov);
    else if (menu) {
        eye = {};
        if (ratio < 1.38f)
            fov = 62;
    } else if (g.shop) {
        const auto &hold = g.fleet.back().pose;
        eye = hold.world({0, 1.58f, 1.7f});
        camera = mat4(hold.rot) * X(-.052f);
        fov = 63;
        if (g.run.stage == stages) {
            float dolly = ease(ending / 8.5f);
            float focus = ease((ending - 8.5f) / 2.4f);
            vec3 local = vec3(.08f - .22f * dolly, 1.3f + .08f * dolly, 2.4f - .75f * dolly);
            vec3 gaze =
                glm::mix(vec3(-.69f, 1.20f + .26f * dolly, -.21f), vec3(-1.57f, 2.49f, -2.36f), focus);
            if (ending < 0) {
                local = {0, 1.24f, 1.95f};
                gaze = {.19f, 1.08f, -.2f};
            }
            eye = hold.world(local);
            camera = mat4(hold.rot) * mat4(glm::transpose(mat3(glm::lookAt(local, gaze, vec3(0, 1, 0)))));
            fov = (ending < 0 ? 55.f : 51.f - 15.f * dolly) + max(0.f, 1.55f - ratio) * 18.f;
        }
    } else if (reel) {
        feet = g.p;
        following = true;
        eye = reelEye;
        fov = verticalFov;
        // Build only the rotation here. The world shader subtracts the eye
        // before projection, including on long routes with a moving origin.
        const vec3 delta = reelAim - eye;
        const vec3 sight = glm::dot(delta, delta) > 1e-10f ? glm::normalize(delta) : vec3(0, 0, -1);
        // Keep screen right along +X for a vertical shot in either direction.
        const vec3 up = sight.x * sight.x + sight.z * sight.z < 1e-10f
                            ? vec3(0, 0, sight.y > 0 ? 1.f : -1.f)
                            : vec3(0, 1, 0);
        camera = glm::transpose(glm::lookAt(vec3(0), sight, up));
    } else {
        feet = g.p;
        float motion = sky.smooth() ? .36f : 1.f;
        float phase = g.gait * (6.283185f / 4.7f);
        float walk = (1 - g.slidePose) * (1 - g.airborne) * ease(g.speed / 14.f);
        float bob = .033f * sinf(2 * phase - .6f) * walk * motion;
        float duck = (g.floor >= 0 && g.dashLeft > 0) ? .44f * sinf(3.14159f * g.dashLeft / .35f) : 0;
        duck *= 1.f - g.slidePose;
        float bank = g.floor >= 0 ? g.fleet[g.floor].pose.roll * .125f : 0;
        float reach = g.mantle >= 0 ? .026f * sinf(g.grip / g.gripDuration * 3.141593f) : 0;
        float transfer = g.mantle >= 0 && g.rung
                             ? sinf(3.141593f * g.shiftTime / Game::handTime) * (g.stepHand == 1 ? -1 : 1)
                             : 0;
        vec3 sway(.017f * walk * sinf(phase) + .043f * transfer + .03f * g.lean,
                  -.118f * g.weight - (g.rung ? .068f * ease(g.gripAge / .19f) : 0.f),
                  -.037f * g.rush - .03f * g.tuck);
        eye = g.p + vec3(0, g.eyeHeight() + .04f + bob - duck + reach, 0) + mat3(Y(g.yaw)) * sway * motion;
        // The camera stays outside the fin even while the deck banks into
        // the player's shoulder. Keep head clearance in the local frame.
        int near = (g.mantle >= 0 ? g.mantle : g.floor);
        if (near >= 0 && g.fleet[near].finned()) {
            auto &pose = g.fleet[near].pose;
            vec3 e = pose.local(eye), foot = pose.local(g.p);
            if (e.z > 6.45f && e.z < 14.f && e.y < 4.2f) {
                float offset = std::copysign(max(0.f, .44f - e.x * std::copysign(1.f, foot.x)), foot.x);
                eye += pose.rot[0] * offset * ease(e.z - 6.45f) * ease(14.f - e.z);
            }
        }
        const bool rotary = g.rotorHeat > .01f && g.ride < 0 && g.mantle < 0;
        // Fast kick, then settle without steering the player's actual aim.
        // Respect reduced motion and the off hand when dual wielding.
        const float kickAge = .32f - g.shotgunFX;
        const float rise = rotary ? 0.f : kickAge < .19f
            ? .071f * ease(kickAge / .024f) * ease((.19f - kickAge) / .16f)
            : g.weapon == 1 ? .019f * g.recoil() : .028f * ease(g.shotFX / .16f);
        camera =
            Y(g.yaw) *
            X(g.pitch + motion * (g.weight * .024f - reach + rise)) *
            Z(motion * (-.082f * g.slidePose + .62f * g.roll + .028f * g.lean + bank + .024f * transfer +
                        .007f * walk * sinf(phase)));
        if (chase && !g.inCabin() && !g.aboard() && !runnerSelected(avatar)) {
            // Look over Sova's right shoulder. Keep the centre clear of his
            // helmet, move the boom in near hulls, then fall back to the
            // original eye if there is no space behind him.
            const vec3 origin = g.p + vec3(0, g.eyeHeight(), 0);
            const vec3 sight = g.sight();
            const vec3 lift = mat3(Y(g.yaw) * X(g.pitch)) * vec3(.51f, .29f, 0);
            const float distance = 3.14f + .29f * ease(g.wingPose) + .21f * g.rush;
            for (float arm : {1.f, .82f, .65f, .51f}) {
                const vec3 back = (lift - distance * sight) * arm;
                if (!chaseClear(g, origin, back))
                    continue;
                following = true;
                eye = origin + back;
                vec3 aim = origin + 12.f * sight;
                camera = mat4(glm::transpose(mat3(glm::lookAt(eye, aim, vec3(0, 1, 0))))) *
                         Z(motion * (.42f * g.roll + .023f * g.lean));
                break;
            }
        } else if (chase && !g.inCabin() && !g.aboard() && runnerSelected(avatar) && form > 0 && g.pitch > -1.11f) {
            const vec3 origin = g.p + vec3(0, 1.59f, 0);
            const vec3 back = -g.sight() * (3.85f + .24f * ease(g.dashFX / .35f));
            if (chaseClear(g, origin, back)) {
                following = true;
                eye = origin + back;
                camera = Y(g.yaw) * X(g.pitch) * Z(.38f * g.roll);
            }
        }
        // Lean in only while prying. Keep the player's aim untouched so
        // releasing the control restores exactly the view they left.
        if (float pull = g.panelFocus(); pull > 0) {
            const auto &dart = g.foes[g.ride];
            mat3 body(Y(dart.yaw) * X(dart.pitch) * Z(dart.bank));
            const vec3 side = g.clinging ? vec3(-.25f, -.99f, 1.15f) : vec3(.23f, 1.11f, -.23f);
            const vec3 over = g.clinging ? vec3(-1.81f, -1.65f, 1.74f) : vec3(1.81f, 2.12f, .52f);
            vec3 close = dart.pos + body * (following ? over : side);
            vec3 target = g.missilePanel() + body[1] * (g.clinging ? -.143f : .143f);
            if (following)
                target = glm::mix(target, g.p + vec3(0, .66f, 0), .31f);
            const mat3 focus = glm::transpose(mat3(glm::lookAt(close, target, body[1])));
            eye = glm::mix(eye, close, pull);
            camera = glm::mat4_cast(glm::slerp(glm::quat_cast(camera), glm::quat_cast(focus), pull));
        }
        fov = verticalFov + motion * (sat(g.speed / 18) * 6 + g.rush * 8 + g.slidePose * 5 +
                             (g.gliding  ? 2.f + 3.f * ease(g.wingPose)
                              : g.diving ? 4.f
                                         : 0.f));
        if (rotary) {
            // Pulse about the bore in both views. Keep the centre of aim
            // stable, with the strongest response on each third round.
            const float kick = sova::rotaryKick(g) * ((g.rotaryClock - 1) / 8 % 3 ? .55f : 1.f);
            fov += motion * (1.55f * g.rotorHeat + .68f * kick);
            camera *= Z(motion * (.009f * kick + .003f * g.rotorHeat * sinf(g.spin)));
        }
    }
    if (!reel && !menu && !g.shop && !sky.smooth()) {
        // Roll about the sightline. Never move the reticle off its target.
        if (g.hitCue.remaining > 0 && rewindPhase < 0) {
            float side = glm::dot(g.hitCue.direction, vec3(camera[0]));
            camera = camera * Z(.036f * side * g.hitCue.flinch());
        }
        // Use the strongest nearby pressure wave. Simultaneous kills give a
        // single kick with a damped return to aim.
        float kick = 0, age = 0;
        for (auto &b : g.sparks) {
            if (b.scale < 1.6f || b.age >= .36f)
                continue;
            float pressure = sat(1.09f - glm::distance(eye, b.p) / 58.f) * ease(b.age / .024f) *
                             (1.f - ease(b.age / .36f));
            if (pressure > kick) {
                kick = pressure;
                age = b.age;
            }
        }
        fov += 4.6f * kick;
        camera = camera * X(.033f * kick * sinf(46 * age)) * Z(.018f * kick * sinf(72 * age));
    }
    if (!reel && rewindPhase >= 0 && !sky.smooth())
        fov += 10 * sinf(3.14159265f * rewindPhase);
    // Open the vertical view gradually on a narrow sensor. Keep the centre
    // ray, angular input and all world projections on the same camera.
    if (g.shop && !menu && g.run.stage != stages && ratio < 4.f / 3) {
        // Match the hold's 661-unit focal length to the fitted shop UI.
        fov = glm::degrees(2 * atanf(tanf(.5f * glm::radians(fov)) * (4.f / 3) / ratio));
    } else if (!reel && ratio < 1.2f && !menu) {
        const float span = powf(1.2f / max(.4f, ratio), .68f);
        fov = min(121.f, glm::degrees(2 * atanf(tanf(.5f * glm::radians(fov)) * span)));
    }
    relativeVP = glm::perspective(glm::radians(fov), ratio, .055f, 610.f) * glm::transpose(camera);
    if (g.shop && !menu && ratio < .82f && g.run.stage != stages && opening < 0) {
        // Put the attendant above the till on phones. Shift the frustum
        // without changing the lens or looking down through the floor.
        mat4 shift(1);
        shift[3][0] = .47f;
        shift[3][1] = .685f;
        relativeVP = shift * relativeVP;
    }
#ifdef SLIPSTREAM_VR
    if(stereo) {
        eye=stereo->eye;
        camera=stereo->rotation;
        relativeVP=stereo->projection*glm::transpose(camera);
        following=false;
    }
#endif
    vp = relativeVP * T(-eye);
    const bool roomScene = offer || room >= 0 || ending >= 11.4f;
    sky.climate = menu || roomScene || opening >= 0 || g.shop ? 0 : int(g.weather);
    sky.flash = sky.climate ? g.lightning() * (sky.smooth() ? .24f : 1.f) : 0;
    const auto band = sky.climate == int(Weather::Storm) ? g.stormBand() : vec2(0);
    sky.clearing = ease(band.x);
    if (g.weather == Weather::Blackout && sky.smooth())
        sky.flash = 0;
    const float travel = menu ? t * 11 : g.originZ() - eye.z;
    if (!roomScene)
        sky.prepare(relativeVP, eye, travel, w, h);
#ifdef SLIPSTREAM_VR
    if(stereo) glBindFramebuffer(GL_FRAMEBUFFER,stereo->target);
#endif

    glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClearColor(.94f, .94f, .94f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (roomScene) {
        glDepthFunc(GL_LEQUAL);
        if (offer && offer->inRoom()) drawSimulation(*this, *offer);
        else if (offer) drawRoom(*this, offer->age, offer);
        else drawRoom(*this, room >= 0 ? room : 6.45f * ease((15.9f - ending) / 4.3f));
        glDisable(GL_DEPTH_TEST);
        return;
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDepthFunc(GL_LEQUAL);
    glUseProgram(prog);
    glUniformMatrix4fv(glGetUniformLocation(prog, "vp"), 1, GL_FALSE, glm::value_ptr(relativeVP));
    glUniform3fv(glGetUniformLocation(prog, "camera"), 1, glm::value_ptr(eye));
    glUniform3fv(glGetUniformLocation(prog, "feet"), 1, glm::value_ptr(feet));
    glUniform1f(glGetUniformLocation(prog, "pixel"), h >= 970 ? 2 : 1);
    glUniform1i(glGetUniformLocation(prog, "softSky"), sky.smooth());
    glUniform2f(glGetUniformLocation(prog, "stormBand"), band.x + (g.p.z - eye.z) * band.y, band.y);
    glUniform1f(glGetUniformLocation(prog,"daylight"),
                sky.climate == int(Weather::Blackout) ? .77f + .085f * sky.flash :
                sky.climate == 2 ? .72f : sky.climate == 1 ? .79f + sky.flash * .38f : 1.f);
    bindMaterials();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, plate);
    strip.clear();
    if (opening >= 0) {
        prologueDraw(*this);
        sky.draw(relativeVP, eye, travel, menu, w, h, plate);
        glBindVertexArray(0);
        glDisable(GL_DEPTH_TEST);
        return;
    }
    worldSpace = true;
    if (menu) {
        float scale = clamp(ratio / 1.76f, .82f, 1.67f);
        const bool tall = ratio < 1.f;
        mat4 m = T({tall ? .25f : 6.94f * scale, (tall ? 2.8f : .08f) + sinf(t * .79f) * .3f,
                    (tall ? -36.f : -29.f) - .7f * cosf(.39f * t)}) *
                 Y(2.51f + .055f * sinf(t * .3f)) * X(-.225f + .025f * cosf(t * .8f)) *
                 Z(.425f + .075f * sinf(t * .49f));
        float clear = runnerSelected(avatar) ? ease(form) : 0.f;
        m = T({29.f * ease(form) + 22.f * clear, -9.f * ease(form), -15.f * ease(form)}) * m;
        jet(g.difficulty == 1   ? 0
            : g.difficulty == 0 ? 1
                                : 2,
            glm::scale(m, vec3(min(.955f, scale * .98f))), t, .15f + .14f * sinf(.61f * t),
            .1f * cosf(t * .49f), .72f);
        rotorcraft(T({27.8f + 32.f * clear + .9f * sinf(.42f * t), 10.2f + .6f * sinf(.85f * t), -56}) *
                       Y(1.97f) * X(-.13f) * Z(.08f * cosf(t)),
                   t);
        for (int i : {0, 1}) {
            float x = 124.f - fmodf(t * 5.f + 121.f - 9.f * i, 251.f);
            jet(2, glm::scale(T({x, 22.f - i * 5, -94.f - i * 11}) * Y(1.37f) * Z(-.14f), vec3(.39f)), t, 0,
                0, .55f);
        }
    } else {
        for (int i = 0; i < int(g.fleet.size()); i++) {
            auto &d = g.fleet[i];
            auto &r = d.pose;
            if (abs(r.p.z - eye.z) > 240)
                continue;
            auto m = r.model();
            if (d.stress > 0 && d.wreck < 0)
                stressTrail(*this, d, t);
            if (d.wreck >= 0) {
                float u = d.wreck;
                if (u > 2.65f)
                    continue;
                float side = d.tear < 0 ? -1.f : 1.f;
                m = T({1.7f * side * u * u, -u * (3.4f + 11 * u), u * 9}) * m *
                    Z(-side * u * 1.43f) * X(-u * .76f);
                if (d.heli()) {
                    // The sling has released. Its cargo is already flying
                    // independently, so the helicopter falls without a load.
                    rotorcraft(m * T({0, 10, 0}), t);
                } else if (d.finned()) {
                    // Clip the missing wing at the torn spar, including its
                    // flap and propeller. Only the detached foil carries feet.
                    GLint cut = glGetUniformLocation(prog, "sheared");
                    glUniform1f(cut, side);
                    jet(3 + d.style, m, t, .6f, .2f, 0);
                    glUniform1f(cut, 0);
                } else {
                    Craft copy = d;
                    copy.pose.p = vec3(m[3]);
                    copy.pose.rot = mat3(m);
                    if (d.style == 6)
                        drawTaxi(*this, copy, t);
                    else
                        drawVehicle(*this, copy, t);
                }
                continue;
            }
            if (d.style == 5) {
                drawCarrier(*this, d, t);
                if (g.run.stage % 2) {
                    // The bazaar uses a separate carrier-relative projection.
                    worldSpace = false;
                    drawBazaar(*this, d, g.shop ? g.shopTime : t, g);
                    worldSpace = true;
                } else
                    drawRescue(*this, d, g.shop ? now : t, g);
                if (g.run.beacon())
                    drawBeacon(*this, d, g.shop ? now : t);
            } else if (d.style == 6) {
                drawTaxi(*this, d, t);
            } else if (d.style == 3 || d.style == 4) {
                drawVehicle(*this, d, t);
                if (d.style == 3)
                    trail(d, t);
            } else if (d.heli()) {
                draw(planes[9], m);
                if (d.climb)
                    drawClimbRails(*this, d);
                rotorcraft(d.chopper(t), t);
            } else {
                if (d.sheared)
                    glUniform1f(glGetUniformLocation(prog, "sheared"), float(d.sheared));
                jet(3 + d.style, m, t, r.flap, r.turn, r.throttle, d.mounting * d.stress);
                draw(marks[d.style == 1], m);
                if (d.sheared)
                    glUniform1f(glGetUniformLocation(prog, "sheared"), 0);
                drawJetTrim(*this, d, g.p);
                if (g.canRelease(i) || (d.stress > 0 && d.mounting))
                    renderMounts(*this, d);
                trail(d, t);
            }
        }
        renderSections(*this, g);
        drawAirBattle(*this, g);
        renderTanker(*this, g);
        drawUpdraft(*this, g);
        // Keep the pressure wave in world space while the aircraft move through it.
        auto ribbon = [&](vec3 a, vec3 b, float w, float tone) {
            vec3 n = glm::cross(b - a, eye - a);
            float len = glm::length(n);
            if (len < .0001f)
                return;
            n *= w / len;
            quad(strip, a + n, a - n, b - .36f * n, b + .36f * n, tone);
        };
        if (g.onCore() && g.rideTime < .53f) {
            vec3 tip = g.grabPoint;
            vec3 glove = g.p + mat3(Y(g.yaw)) * vec3(.32f, 1.24f, -.47f);
            ribbon(glove,tip,.05f,0);
            ribbon(glove,tip,.026f,2);
        }
        if (g.bossDown && g.finaleFX>0 && g.wreckBoss.kind==Cathedral) {
            Enemy falling=g.wreckBoss;
            float age=2.15f-g.finaleFX;
            falling.pos+=wind*age+vec3(3.2f*age,-age*(3+11*age),5*age);
            falling.pitch-=age*.77f;
            falling.bank+=age*1.36f;
            falling.locked=false;
            drawThreat(*this,falling,t,false,g);
        }
        for (int k = 0; k < int(g.foes.size()); k++) {
            const auto &e = g.foes[k];
            if (!e.hp)
                continue;
            drawThreat(*this, e, t, k == g.ride, g);
            if(e.kind==Relay && e.locked){
                ribbon(e.pos,e.shot,.084f,2);
                ribbon(e.pos,e.shot,.036f,3);
            }
            if((e.kind==Cathedral || e.kind==Mortar) && e.locked){
                float u=sat(1.f-e.volley/(e.kind==Cathedral && g.bossPhase==3?.76f:1.04f));
                ribbon(e.shellAt(max(0.f,u-.16f)),e.shellAt(u),.14f,2);
                ribbon(e.shellAt(max(0.f,u-.04f)),e.shellAt(u),.23f,3);
                auto ring=[&](int i){float a=i*.19634954f;return e.aim+vec3(3.65f*cosf(a),-.72f,3.65f*sinf(a));};
                for(int j=0;j<32;++j) ribbon(ring(j),ring(j+1),.115f,j/32.f<u?2.f:3.f);
            }
            if (e.kind == Dart && !e.mounted()) {
                auto axis = mat3(Y(e.yaw) * X(e.pitch) * Z(e.bank));
                for (int j = 0; j < 20; j++) {
                    float a = 2.1f + j * .52f;
                    vec3 b = e.pos + axis * vec3(.11f * sinf(t * 26 + j), .11f * cosf(t * 17 + j), a);
                    ribbon(b, b + axis * vec3(0, 0, .72f), .134f + j * .011f,
                           j < 3   ? 2
                           : j < 7 ? 3
                                   : float(j % 2) * .4f);
                }
            }
        }
        drawPanel(*this, g);
        drawLift(*this, g, t);
        drawSalvage(*this, g);
        drawBlast(*this, g);
        const int rightGun = g.weapon ? g.run.rightGun() : 0;
        const int leftGun = (!rightGun || g.run.leftGun()) ? g.weapon : 0;
        auto muzzle = [&](int kind, float side) {
            const float length = g.spinning ? .616f : barrelLength(kind);
            const float kick = g.spinning ? sova::rotaryKick(g) : 0.f;
            if (following)
                return g.p + mat3(Y(g.yaw)) * chaseWeapon(g, runnerSelected(avatar), side)
                       + g.sight() * (length - .081f * kick) + vec3(camera[1]) * (.054f * kick);
            // Keep the tracer with the weapon as it draws back on a catch.
            const float tuck = g.mantle >= 0 ? 1.f : 0.f;
            const bool twin = kind == Shotgun && !g.spinning;
            const vec3 offset = gripOffset(*this, twin, side);
#ifdef SLIPSTREAM_VR
            // Muzzle position is common to both eyes, including during a lean.
            if(stereo) return stereo->center + mat3(Y(g.yaw)*X(g.pitch)*Z(.5f*g.roll)) *
                (offset + vec3(0,-.04f*tuck+.045f*kick,-length+.104f*tuck+.054f*kick));
#endif
            return eye + mat3(camera) * (offset + vec3(0, -.04f * tuck + .045f * kick,
                                                        -length + .104f * tuck + .054f * kick));
        };
        auto trace = [&](int kind, float side, float shot, vec3 hit) {
            if (!kind || shot <= .075f || (kind == Harpoon && g.harpoonFX) ||
                (kind == ArcCaster && g.arcFX))
                return;
            float v = 1 - (shot - .075f) / .085f;
            vec3 tail = glm::mix(muzzle(kind, side), hit, v * .91f);
            ribbon(tail, hit, kind == RailLance ? .07f : .016f, 2);
            ribbon(tail, hit, kind == RailLance ? .039f : .008f, 3);
            if (kind == Shotgun) {
                const vec3 origin = muzzle(kind, side);
                const float spread = min(3.2f, .17f * glm::distance(origin, hit));
                // Short diverging pellet traces, anchored to each tube.
                for (int j = 0; j < 12; ++j) {
                    const float a = j * 2.4f, radius = spread * sqrtf((j + 1) / 12.f);
                    const vec3 end = hit + mat3(camera) * vec3(cosf(a) * radius, sinf(a) * radius * .76f, 0);
                    const vec3 start = origin + vec3(camera[0]) * (j & 1 ? .021f : -.021f);
                    const float head = min(1.f, .26f + 1.29f * v + .033f * (j % 4));
                    ribbon(glm::mix(start, end, v * .96f), glm::mix(start, end, head),
                           .019f * (1.f - .72f * v), j % 3 ? 2 : 3);
                }
            }
        };
        if (g.spinning && g.shotFX > .035f) {
            auto tip = muzzle(0, -1.f);
            ribbon(tip, g.tracer, .017f, 2);
            ribbon(tip, g.tracer, .007f, 3);
        } else {
            if (leftGun)
                trace(leftGun, -1, g.shotFX, g.tracer);
            if (rightGun)
                trace(rightGun, 1, leftGun ? g.altShotFX : g.shotFX, leftGun ? g.altTracer : g.tracer);
        }
        // Every contact in the chain briefly becomes the next emitter.
        // Endpoints are the simulation's snapshots, including destroyed targets.
        if (g.arcFX > 0) {
            vec3 from = muzzle(ArcCaster, rightGun == ArcCaster ? 1.f : -1.f);
            const float age = .16f - g.arcFX;
            for (int k = 0; k < g.arcCount && age >= k * .018f; ++k) {
                const vec3 to = g.arcs[k];
                float falloff = ease(g.arcFX / .082f);
                vec3 prev = from;
                for (int i = 1; i <= 16; ++i) {
                    const float u = i / 16.f;
                    const float wobble = sinf(u * 3.141593f) * min(.42f, .036f * glm::distance(from, to));
                    const float phase = i * 19.948f + 2.83f * k + floorf(t * 41.f);
                    vec3 next = glm::mix(from, to, u) +
                                mat3(camera) * vec3(sinf(phase), cosf(phase * 2.7f), 0) * wobble;
                    ribbon(prev, next, .054f * falloff, 2);
                    ribbon(prev, next, .021f * falloff, 3);
                    if (i % 5 == 0)
                        ribbon(next, next + mat3(camera) * vec3(.54f * cosf(phase), .41f, 0), .017f * falloff, 3);
                    prev = next;
                }
                from = to;
            }
        }
        if (g.harpoonFX > 0 && g.ride < 0 && g.mantle < 0) {
            const vec3 start = muzzle(Harpoon, g.harpoonRight ? 1.f : -1.f);
            const float tension = ease(g.harpoonFX / Game::harpoonTail);
            const float age = Game::harpoonTime - g.harpoonFX;
            vec3 end = glm::mix(start, g.harpoonTip(), tension);
            vec3 prev = start;
            for (int i = 1; i <= 22; ++i) {
                float u = i / 22.f;
                vec3 next = glm::mix(start, end, u);
                next.y -= u * (1 - u) * (.15f + 2.f * (1 - tension)) * tension;
                ribbon(prev, next, .035f * tension, 0);
                ribbon(prev, next, .019f * tension, (i + int(age * 38)) % 4 ? 2 : 3);
                prev = next;
            }
        }
        if (g.flakFX > 0) {
            // A ragged, rapidly expanding shell of fragments silhouettes the
            // interception volume without filling in the player's sight line.
            float age = 1.f - g.flakFX / Game::flakLifetime;
            for (int i = 0; i < 88; ++i) {
                float phi = 2.399963f * i;
                float y = (i + .5f) / 44.f - 1.f, radius = sqrtf(1.f - y * y);
                vec3 dir(radius * cosf(phi), y, radius * sinf(phi));
                float reach = Game::flakRadius * sqrtf(age) * (.86f + .14f * sinf(phi * 3.74f));
                vec3 tip = g.flakPoint + dir * reach - vec3(0, .66f * age * age, 0);
                ribbon(tip - dir * (.086f + .28f * (1 - age)), tip, .077f * (1 - age),
                       i % 4 == 0 ? 2 : i % 3 == 0 ? 3 : 0);
            }
        }
        for (const auto &b : g.sparks)
            if (b.age < 1.f && b.scale < 1.6f) {
                float u = b.age;
                for (int j = 0; j < 54; j++) {
                    float a = j * 2.399963f, r = 1.6f + fmodf(j * 8.17f, 8.f);
                    vec3 ray = vec3(cosf(a), sinf(j * 1.21f) + .21f, sinf(a)) * r * b.scale;
                    vec3 end = b.p + ray * sqrtf(u + .02f) - vec3(0, 8 * u * u, 0);
                    float sz = b.scale * (1 - u) * (.05f + .075f * (j % 3));
                    ribbon(end, end - ray * (.04f + .13f * (1 - u)), sz, j % 4 == 0 ? 3 : j % 4 == 1 ? 2 : 0);
                }
            }
        if (g.echo.pulsed && rewindPhase < 0 && g.echoAllowed()) {
            // Three torn hoops around the discarded pose. A little ink
            // stays at the origin while the outer front runs out of charge.
            const float u = sat(1 - g.echo.remaining / Game::Echo::pulseLife);
            const float width = (.068f + .001f * g.pulseRange()) * (1 - u * u);
            for (int j = 0; j < 3; ++j) {
                const mat3 basis(Y(j * 2.0944f) * X(.44f + .33f * j + .47f * u));
                const float radius = 1.4f + (g.pulseRange() - 1.4f) * ease(u * 1.35f);
                auto point = [&](int k, float r) {
                    const float a = k * .1308997f + u * 1.45f;
                    return g.echo.p + basis * vec3(r * cosf(a), r * sinf(a), 0);
                };
                for (int k = 0; k < 48; ++k) {
                    if (k % 8 < 6)
                        ribbon(point(k, radius), point(k + 1, radius), width, k % 8 < 2 ? 3 : 2);
                    if (k % 8 < 4)
                        ribbon(point(k, 1.5f + u), point(k + 1, 1.5f + u), width * .8f, 3);
                }
            }
        }
        if (g.pulseFX > 0) {
            // Tangent arcs cover the whole sphere. Leave gaps across the
            // reticle and taper each discharge as the front dissipates.
            const float u = sat(1 - g.pulseFX / .4f);
            const float radius = 1.2f + (g.pulseRange() - 1.2f) * (1 - (1-u)*(1-u));
            const vec3 center = g.p + vec3(0, 1.15f, 0);
            const float width = (.012f + .0021f * radius) * (1 - u*u);
            for (int j = 0; j < 152; ++j) {
                const float y = (j + .5f) / 76.f - 1.f, a = j * 2.399963f;
                const float xz = sqrtf(1 - y*y);
                const vec3 n(xz*cosf(a), y, xz*sinf(a)), east(-sinf(a), 0, cosf(a));
                const vec3 north = glm::cross(n, east);
                const vec3 axis = east*cosf(4*a) + north*sinf(4*a);
                const vec3 across = glm::cross(n, axis);
                vec3 prev = center + radius*n;
                for (int k = 1; k <= 5; ++k) {
                    const float bend = .022f * sinf(91*u + 3.1f*j + k*4.6f);
                    vec3 next = center + radius * glm::normalize(n + axis*(k*.037f) + across*bend);
                    ribbon(prev, next, width, (j+k)%4 ? 2 : 3);
                    prev = next;
                }
                if (j % 3 == 0)
                    ribbon(center + n*(radius*.84f), center + n*radius, width*.7f, 3);
            }
        }
#include "weather.inc"
        // Passing traffic makes the forward velocity readable at low relative speed.
        for (int i = 0; i < 4; i++) {
            float s = i % 2 ? 1.f : -1.f;
            float z = 128.f - std::fmod(t * (23 + i * 2) + i * 111.f + 100.f, 454.f);
            auto m = T({trafficLane(g, partner, s) + s * 6 * sinf(t * .33f + i), 6.f * (i - 1) + 3.f * sinf(t * .68f + i),
                        g.p.z + z}) *
                     Y(-s * .024f * cosf(t * .33f + i)) * X(.035f * cosf(t * .68f + i)) *
                     Z(s * .21f * sinf(t * .33f + i));
            jet(i % 3, m, t, .06f, .085f * cosf(.33f * t + i), .9f);
        }
        for (int i = 1; !g.shop && i < 150; i++) {
            float a = i * 2.399963f, r = 4 + fmodf(i * 19.31f, 35.f);
            vec3 v = eye + vec3(cosf(a) * r, sinf(a) * r, 15 - fmodf(i * 73.71f + eye.z * -1.f, 120.f));
            vec3 dx(.023f, .027f, 0), dz(0, 0, 1.3f + g.dashFX * 21 + (g.gliding ? 1.f : 0));
            quad(strip, v, v + dx, v + dx + dz, v + dz, 3, -1);
        }
    }
    if (!strip.empty()) {
        effects.upload(strip.data(), strip.size(), true);
        draw(effects, mat4(1));
    }
    if (sky.climate == int(Weather::Front))
        district.draw(*this, g, camera);
    worldSpace = false;
    sky.draw(relativeVP, eye, travel, menu, w, h, plate);
    if ((menu && form > 0) || (!menu && !g.shop)) {
        glUseProgram(prog);
        glBindTexture(GL_TEXTURE_2D, plate);
    }
    if (menu && form > 0) {
        glClear(GL_DEPTH_BUFFER_BIT);
#if SLIPSTREAM_HAS_RUNNER
        if (runnerSelected(avatar))
            drawRunnerTitle(*this, t, fov);
        else
#endif
            drawFalcon(*this, t, fov);
    }
    if (!menu && !g.shop) {
        if (g.echo.active && g.echoAllowed() && rewindPhase < 0 && !partner)
            drawEcho(*this, g);
        if (partner && glm::distance(eye, partner->p + vec3(0, 1, 0)) > 1.2f &&
            glm::distance(g.p, partner->p) > .84f) {
            const bool third = following;
            auto pilot = avatar;
            float transform = form;
            following = true;
            avatar = Avatar::Sova;
            form = 0;
            glUniform1i(glGetUniformLocation(prog,"ghostPass"),g.convoy.active || trialGhost);
            const int ownDesign = suitDesign;
            suitDesign = partnerDesign;
            drawSuit(*this, *partner);
            suitDesign = ownDesign;
            glUniform1i(glGetUniformLocation(prog,"ghostPass"),0);
            form = transform;
            avatar = pilot;
            following = third;
        }
        if (!following)
            glClear(GL_DEPTH_BUFFER_BIT);
        drawSuit(*this, g);
    }
    glBindVertexArray(0);
    glDisable(GL_DEPTH_TEST);
}
void Renderer::screenshot(std::string path) {
    std::vector<unsigned char> rgb(w * h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgb.data());
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    img.width = w;
    img.height = h;
    img.format = PNG_FORMAT_RGBA;
    if (!png_image_write_to_file(&img, path.c_str(), false, rgb.data(), -4 * w, nullptr))
        throw std::runtime_error("Cannot write capture");
}
