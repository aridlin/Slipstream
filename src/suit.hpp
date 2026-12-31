#pragma once
#include <glm/glm.hpp>
inline constexpr glm::vec3 chaseGun{.49f, .755f, -.31f};
struct Renderer;
struct Game;
void drawSuit(Renderer &r, const Game &g);
void drawFalcon(Renderer &r, float t, float fov);
