#pragma once
#include "opengl.hpp"
#include <glm/glm.hpp>

class Sky {
    GLuint shader{}, mountains{}, clouds{}, vao{};

  public:
    enum Mode { Horizon, Smooth, Halftone, ModeCount };
    Mode mode = Horizon;
    bool smooth() const { return mode == Smooth; }
    void cycle() { mode = Mode((mode + 1) % ModeCount); }
    void init();
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, bool menu,
              int w, int h, GLuint atlas);
};
