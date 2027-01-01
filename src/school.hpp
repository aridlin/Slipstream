#pragma once
#include "lessons.hpp"
#include "settings.hpp"
#include <array>
#include <sstream>

// Attempt state never enters the campaign checkpoint, race clock or bank.
struct School {
    struct Record { int medal=0, ticks=0; };
    std::array<Record,Lesson::Count> records{};
    Lesson drill;
    int index=0;
    bool guided=false, open=false, flying=false, mission=false, hints=true, improved=false, saveError=false;
    bool uses(int role) const {
        if(!flying || role==Settings::Camera || role==Settings::Pause || role<0) return true;
        switch(role) {
        case Settings::Jump: return index!=Lesson::Reel && index!=Lesson::Lift;
        case Settings::Rocket: return index==Lesson::Lift;
        case Settings::Grab: return index==Lesson::Recover;
        case Settings::Fire: return index==Lesson::Reel;
        case Settings::Dash: return index==Lesson::Winch;
        case Settings::Board: return index==Lesson::Ride;
        default: return false;
        }
    }
    bool graded() const { return flying && drill.result!=Lesson::Flying; }
    int earned() const {
        return !graded() ? 0 : drill.result==Lesson::Gold ? 3 :
               drill.result==Lesson::Silver ? 2 : drill.result==Lesson::Passed ? 1 : 0;
    }
    int cleared() const {
        int n=0;
        for(auto r: records) n += r.medal>0;
        return n;
    }
    bool record() {
        auto &r=records[index];
        const int medal=earned();
        // Keep the cleanest run and the fastest successful time independently.
        improved=medal && (r.medal<medal || !r.ticks || drill.ticks<r.ticks);
        if (!improved) return false;
        r.medal=std::max(r.medal,medal);
        if(!r.ticks || drill.ticks<r.ticks) r.ticks=drill.ticks;
        return true;
    }
    std::string encode() const {
        std::ostringstream s;
        s<<"SCHOOL1 "<<int(hints)<<'\n';
        for(auto r: records) s<<r.medal<<' '<<r.ticks<<'\n';
        return s.str();
    }
    bool read(std::istream &in) {
        auto data=records;
        std::string version;
        int help;
        if (!(in>>version>>help) || version!="SCHOOL1" || (help!=0 && help!=1)) return false;
        for(auto &r: data)
            if(!(in>>r.medal>>r.ticks) || r.medal<0 || r.medal>3 || r.ticks<0 ||
               r.ticks>3600/timestep || bool(r.medal)!=bool(r.ticks)) return false;
        if (in>>version || !in.eof()) return false;
        hints=help;
        records=data;
        saveError=false;
        index=0;
        while(index+1<Lesson::Count && records[index].medal) ++index;
        return true;
    }
};
