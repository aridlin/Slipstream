#pragma once
#include <vector>
#include <string>

// Draw-only state. Opening the viewer never changes the paused flight.
struct ReelPanel {
    bool available = false, open = false, clean = false, playing = false;
    int tick = 0, last = 0, camera = 0, rate = 0;
    bool canSave = false, exporting = false;
    std::string message;
    static constexpr float speeds[] = {1, .5f, .25f, .125f};
    struct Mark { int tick, event; };
    std::vector<Mark> marks;
    std::vector<int> keys;
    static const char *label(int event) {
        if (event & Board) return "BOARD";
        if (event & Saved) return "RESCUE";
        if (event & Spring) return "SPRING";
        if (event & Kill) return "KILL";
        if (event & NearMiss) return "NEAR MISS";
        if (event & Perfect) return "PERFECT";
        if (event & Catch) return "CATCH";
        if (event & Blast) return "BLAST";
        if (event & Leap) return "JUMP";
        return "REWIND";
    }
    int recent() const {
        int found = -1;
        for (auto m : marks) {
            if (m.tick > tick) break;
            if (tick-m.tick < 110) found = m.event;
        }
        return found;
    }
};
