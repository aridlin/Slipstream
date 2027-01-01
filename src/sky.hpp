#pragma once
#include "opengl.hpp"
#include <glm/glm.hpp>

class Sky {
    GLuint shader{}, mountains{}, clouds{}, vao{};

    GLuint volumeProgram{}, lightBuffer{}, lightMap{};
    int lightWidth = 0, lightHeight = 0;

  public:
    int climate = 0;
    float flash = 0, clearing = 0;
    enum Mode { Horizon, Smooth, Halftone, ModeCount };
    Mode mode = Horizon;
    bool smooth() const { return mode == Smooth; }
    void cycle() { mode = Mode((mode + 1) % ModeCount); }
    void init();
    void prepare(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, int w, int h);
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, bool menu,
              int w, int h, GLuint atlas);
};
