#pragma once
#include "render.hpp"

std::vector<Vertex> shopWeapon(int kind);
void drawItemIcon(Renderer &, int upgrade, float cx, float cy, float size);
void drawMerchandise(Renderer &, int upgrade, mat4 stand, float size);
