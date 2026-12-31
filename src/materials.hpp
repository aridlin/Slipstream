#pragma once
#include "opengl.hpp"

// Insert after the fragment shader's version directive. The vertex shader
// supplies the untransformed position and normal as localP and localN.
extern const char *materialGLSL;
void initMaterials(GLuint program);
void bindMaterials();
