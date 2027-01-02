#pragma once
#include "embed.hpp"
#include "flight.hpp"
#include "sky.hpp"
#include <cstdio>
#include <glm/gtc/type_ptr.hpp>
#include <string>

#define INCLUDE_ASSET(NAME, FILE) SLIP_EMBED(NAME, "assets/" FILE)
GLuint shader(const char *, const char *);
GLuint greyTex(int, int, const unsigned char *, bool filter = false);
struct Vertex {
    vec3 p, n, ink;
};
struct Mesh {
    GLuint vao{}, buf{};
    int n = 0;
    vec3 center{}, extent{-1.f};
    void upload(const void *, int, bool dynamic = false);
};
// The art stores indices into four inks. Only the UI uses the muted fifth colour.
struct Theme {
    const char *name;
    unsigned ink, shadow, accent, paper, disabled;
};
inline constexpr Theme themes[] = {
    {"ORANGE", 0x191815, 0x943823, 0xee653c, 0xf4edda, 0xd9d3c2},
    {"BLUE", 0x10182a, 0x234796, 0x419aff, 0xe9f5ff, 0xc6d8e6},
    {"MINT", 0x0d1e1b, 0x106554, 0x2cc99c, 0xe3faec, 0xc0d9ce},
    {"VIOLET", 0x1b1127, 0x67368e, 0xb77aff, 0xf7ecff, 0xdacde5},
    {"MONO", 0x131313, 0x535353, 0xa2a2a2, 0xf6f6f6, 0xd3d3d3},
};
inline vec3 channels(unsigned c) {
    return vec3(c >> 16, (c >> 8) & 255, c & 255);
}
enum class Avatar { Sova, Peregrine, Sonic };
struct TrainingOffer;
struct Renderer;
struct District {
    struct Band {
        Mesh street;
        int number = 0;
        unsigned style = 0;
        std::vector<vec3> fires;
    };
    std::array<Band, 11> bands;
    std::vector<Vertex> batch;
    Mesh moving;
    GLuint program{};
    void init();
    void draw(const Renderer &, const Game &, const mat4 &camera);
};
// All programs sharing the flight buffer use the same increasing depth.
// Reconstruct distance from interpolated reciprocal W per fragment so long
// decks intersect correctly. sqrt gives extra precision near the hands on
// 16-bit buffers. Keep 1.0 free for the sky beyond the 610 m clip plane.
#define SLIP_FLIGHT_DEPTH "float flightDepth(){return inversesqrt(640.0*gl_FragCoord.w);}\n"

struct Renderer {
#ifdef SLIPSTREAM_VR
    struct Stereo { vec3 center,eye; mat4 rotation,projection; GLuint target; };
    const Stereo *stereo=nullptr;
#endif

    bool trialGhost=false;
    const Game *partner = nullptr;
    float opening = -1, room = -1, ending = -1;
    float rewindPhase = -1, rewindSeconds = 0;
    Avatar avatar = Avatar::Sova;
    int suitDesign = 0, partnerDesign = 0;
    bool chase = false, following = false;
    // Render-only replay view, in the same rebased world coordinates as Game::p.
    bool reelCamera = false;
    vec3 reelEye{}, reelAim{};
    Theme custom = themes[0];
    bool customActive = false;
    void applyTheme();
    size_t themeIndex = 0;
    float form = 0;
    const Theme &theme() const { return customActive ? custom : themes[themeIndex]; }
    void setTheme(size_t index);
    GLuint prog{}, plate{};
    Sky sky;
    District district;
    Mesh planes[10], parts[17], effects, marks[2];
    int modelLoc{}, w = 0, h = 0;
    // HUD anchors retain a full world VP. Meshes subtract the eye before
    // applying the lens, while fine local detail is still representable.
    mat4 vp{}, relativeVP{};
    bool worldSpace = false;
    vec3 eye{};
    std::vector<Vertex> strip;
    void init();
    void draw(Mesh &m, const mat4 &model);
    void jet(int id, const mat4 &model, float t, float flap, float turn, float power, float seizure = 0);
    void rotorcraft(const mat4 &model, float t);
    void render(Game &g, int width, int height, float now, bool menu, float verticalFov,
                const TrainingOffer *offer = nullptr);
    void trail(Craft &d, float t);
    void screenshot(std::string path);
};
