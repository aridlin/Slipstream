#pragma once
#include "flight.hpp"
struct Renderer;
mat4 interceptor(const Enemy &, float behind = 0);
float interceptorScale(const Enemy &);
void drawLift(Renderer &, const Game &, float t);
void drawThreat(Renderer &, const Enemy &, float t, bool ridden, const Game &g);
void drawAirBattle(Renderer &, const Game &);
void drawSalvage(Renderer &, const Game &);
void drawBlast(Renderer &, const Game &);
