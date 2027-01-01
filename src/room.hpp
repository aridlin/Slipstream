#pragma once
#include "render.hpp"

void drawRoom(Renderer &renderer, float seconds, const TrainingOffer *offer = nullptr);
void drawSimulation(Renderer &renderer, const TrainingOffer &scene);
void drawAurelia(Renderer &renderer, const mat4 &base, float seconds);
