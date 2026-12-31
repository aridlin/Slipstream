#pragma once
#include "flight.hpp"
struct HUD;
struct Renderer;

// The maintenance line locks while the service hatch is open.
struct Wiring {
    bool open = false;
    int lead = -1, wrong = -1, connected = 0;
    std::array<int, 4> order{};
    void begin(unsigned seed);
    void pointer(Game &, vec2 cursor, float width, bool down);
    void draw(HUD &, Renderer &);
    void close(Game &);
};
void drawPanel(Renderer &, const Game &);
