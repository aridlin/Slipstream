#pragma once
#include <glm/glm.hpp>
inline constexpr glm::vec3 chaseGun{-.49f, .755f, -.31f};
struct Renderer;
struct Game;
float barrelLength(int kind);
glm::vec3 chaseWeapon(const Game &, bool sonic, float side);
void prologueCamera(Renderer &, glm::mat4 &, float &);
void prologueDraw(Renderer &);
void drawSuit(Renderer &r, const Game &g);
void drawFalcon(Renderer &r, float t, float fov);
