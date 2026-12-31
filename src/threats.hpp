#pragma once
struct Renderer;
struct Enemy;
struct Game;
void drawThreat(Renderer &, const Enemy &, float t, bool ridden);
void drawSalvage(Renderer &, const Game &);
