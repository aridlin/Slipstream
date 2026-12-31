#pragma once
#include "flight.hpp"
#include "sky.hpp"
#include <cstdio>
#include <glm/gtc/type_ptr.hpp>
#include <string>

#define INCLUDE_ASSET(NAME, FILE)                                                                            \
    asm(".pushsection .rodata\n.balign 16\n" #NAME ":\n.incbin \"assets/" FILE "\"\n" #NAME                  \
        "_end:\n.popsection\n");                                                                             \
    extern "C" const unsigned char NAME[], NAME##_end[]
GLuint shader(const char *, const char *);
GLuint greyTex(int, int, const unsigned char *, bool filter = false);
struct Vertex {
    vec3 p, n, ink;
};
struct Mesh {
    GLuint vao{}, buf{};
    int n = 0;
    void upload(const void *, int, bool dynamic = false);
};
struct Renderer {
    GLuint prog{}, plate{};
    Sky sky;
    Mesh planes[10], parts[17], effects, marks[2];
    int modelLoc{}, w = 0, h = 0;
    mat4 vp{};
    vec3 eye{};
    std::vector<Vertex> strip;
    void init();
    void draw(Mesh &m, const mat4 &model);
    void jet(int id, const mat4 &model, float t, float flap, float turn, float power);
    void rotorcraft(const mat4 &model, float t);
    void render(Game &g, int width, int height, float now, bool menu);
    void trail(Craft &d, float t);
    void screenshot(std::string path);
};
