#pragma once
#include <algorithm>
#include <cstddef>
#include <cstring>

// Tutorial, part 1. Concept and dialogue by ErRAR_2008.
// Keep the choice outside the timed lines. Leaving the game unattended
// must never opt someone into a drill or send them into the mission.
struct TrainingOffer {
    enum Beat { Greeting, Training, WarmUp, Session, Exactly, Games, Hurry, Destiny,
                Respect, Rewind, Mission, PartWays, Silence, Offer, Answer,
                Refuse, Loop, Creature, Farewell, Luck,
                Accept, Fine, Wonderful, Follow, Guide, Starting, Count };
    struct Page { bool sova; const char *words; float seconds; };
    static constexpr Page pages[] = {
        {false,"It's been a WHILE since you were out on a mission, human.",3.8f},
        {false,"Maybe you'd consider training a little before the real challenge?",4.0f},
        {false,"You know... a quick warm-up, as your kind usually calls it.",3.7f},
        {true,"You mean a training session or something?",2.7f},
        {false,"Exactly. :)",1.5f},
        {false,"Treat this simulation like a tutorial in a game. Like the ones you usually play, Agent.",5.1f},
        {true,"Right... Listen, I just want to get this over with as soon as possible.",4.1f},
        {true,"I don't want to be associated with DESTINY any longer than necessary...",4.2f},
        {false,"And I respect that. Just like I respect your time, Agent.",3.6f},
        {false,"I'm the one who rewinds it for you, after all.",3.2f},
        {false,"That's why I'm suggesting a training session. Let's make sure you're ready for your final mission.",5.8f},
        {false,"After that, you and DESTINY Corp can finally part ways... once and for all.",4.8f},
        {true,". . .",1.6f},
        {false,"If I were you, I'd take the offer, human.",2.9f},
        {false,"If I were you, I'd take the offer, human.",0.f},
        {true,"But you're NOT me...",2.0f},
        {true,"And you'll NEVER understand what it's like to be trapped in an endless loop.",4.5f},
        {true,"Uhh... whatever creature you're supposed to be.",3.1f},
        {false,"Very well. Until next time, Agent.",2.7f},
        {false,"Good luck.",1.55f},
        {true,"I suppose a quick warm-up isn't such a fucking bad idea. Fine.",3.9f},
        {true,"I need to know what I'm up against this time anyway.",3.5f},
        {false,"Wonderful. Good choice, Agent.",2.35f},
        {false,"Follow me.",3.55f},
        {false,"Listen to my voice. I'll guide you through this testing ground.",4.f},
        {false,"Starting in...",1.6f},
        {false,"",3.f}
    };
    static_assert(sizeof(pages)/sizeof(Page)==Count+1);
    int line=-1;
    bool mission=false, yes=true, filled=false;
    float elapsed=0, age=0, walk=0, countdown=-1;

    bool active() const { return line>=0; }
    bool choice() const { return line==Answer; }
    bool inRoom() const { return line>=Follow; }
    const Page &page() const { return pages[line]; }
    void show(int beat) {
        line=beat;
        elapsed=0;
        filled=choice();
        if(line==Count) countdown=0;
    }
    std::size_t visible() const {
        const auto &p=page();
        if(filled) return std::strlen(p.words);
        float left=elapsed*24.f;
        std::size_t i=0;
        while(p.words[i] && left>0) {
            const char c=p.words[i++];
            left-=c=='.'||c=='!'||c=='?' ? 3.2f : c==',' ? 1.9f : c==' ' ? .5f : 1.f;
        }
        return i;
    }
    bool speaking() const {
        return !choice() && !filled && !page().sova && visible()<std::strlen(page().words);
    }
};
