#pragma once
#include <array>
#include <string>

struct CampaignSlots {
    struct Info {
        bool active=false, damaged=false, used=false, aboard=false;
        int stage=1, difficulty=0, parts=0, convoys=0, best=0, balance=0;
    };
    std::array<Info,3> rows{};
    int current=0, index=0;
    bool open=false, disabled=false, launch=false, confirm=false;
    std::string error;
};
