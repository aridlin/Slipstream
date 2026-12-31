#pragma once
#include "flight.hpp"
#include <string>
#include <array>
struct HUD;
struct Theme;
struct Terminal {
    bool open = false, help = false, practice = false;
    std::string edit, status = "TYPE HELP FOR COMMANDS";
    int pressed = -1;
    struct Key {
        float x, y, w, h;
        int id;
    };
    std::vector<Key> keys;
    int at(vec2 pos) const {
        for (auto k : keys)
            if (pos.x >= k.x && pos.y >= k.y && pos.x < k.x + k.w && pos.y < k.y + k.h)
                return k.id;
        return -1;
    }
    void draw(HUD &ui, const Theme &theme, bool touch);
};
