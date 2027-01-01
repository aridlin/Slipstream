#include "ui.hpp"
#include <cstring>
// Rookfall draws type in units of its vector grid. Map the original console
// panel onto Slipstream's 810-line HUD without resampling the type atlas.
void Terminal::draw(HUD &ui, const Theme &theme, bool touch) {
    constexpr float scale = 3;
    const float uw = ui.width / scale, uh = 810 / scale;
    const unsigned paper = theme.paper, black = theme.ink, red = theme.accent;
    const char *debugHelpPages[][3] = {{"PILOT GUNNER AURELIA THEFT ENDING EXIT",
                                        "FLOOR 1-30   HEAL   REFILL   NEXT",
                                        "GUNSHIP  MISSILE  BOSS  FLOORMART"}};
    const char *debugInput = edit.c_str(), *debugStatus = status.c_str();
    const unsigned debugInputLength = edit.size();
    const int debugHelp = help, debugKeyBase = 0, pointerPress = pressed, hovered = pressed;
    auto &buttons = keys;
    auto rect = [&](float x, float y, float w, float h, unsigned color) {
        ui.rect(scale * x, scale * y, scale * w, scale * h, color);
    };
    auto labelWidth = [](const char *s, float k) { return std::strlen(s) * 5.05f * k; };
    auto label = [&](float x, float y, const char *s, float k, unsigned color) {
        ui.text(x * scale, (y + 7.25f * k) * scale, s, k * 8.3f * scale, color);
    };
    auto fitLabel = [&](float x, float y, float w, const char *s, float k, unsigned color) {
        label(x, y, s, min(k, w / max(.01f, labelWidth(s, 1))), color);
    };
    auto button = [&](int id, float x, float y, float w, const char *s, bool primary = false) {
        buttons.push_back({x, y, w, 25, id});
        rect(x, y, w, 25, black);
        rect(x + 1, y + 1, w - 2, 23, id == pressed || primary ? red : paper);
        label(x + (w - labelWidth(s, 1)) * .5f, y + 8, s, 1, black);
    };
#include "rookpanel.inc"
}
