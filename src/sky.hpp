#pragma once
#include <epoxy/gl.h>
#include <glm/glm.hpp>

class Sky {
    GLuint shader{}, mountains{}, clouds{}, vao{}, instances{};

  public:
    bool smooth = false;
    void init();
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition, float travel, bool menu,
              int w, int h, GLuint atlas);
};
