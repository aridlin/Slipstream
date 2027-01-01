#define main archivedPilot
#include "campaign.cpp"
#undef main
#include "trial.hpp"
#include "replay.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

int main(int argc,char **argv) {
    std::cout.setf(std::ios::unitbuf);
    int completed=0,misses=0,checked=0,longest=0,slip=0,kills=0;
    for (int j=0;j<stages;j++) {
        TrialCourse c;
        c.option={j,1,(j/3)%3,j%3,j%6,j%4};
        if(j==29) c.option={29,1,0,1,2,2};
        Game plan;
        c.launch(plan);
        Leg leg;
        bool finished=planStage(plan,leg);
        // Keep the exact course and loadout. Vary only the run-up within
        // the first deck if the greedy planner reaches a bad phase.
        for(int steps:{8,16,24,32,40,52,64,80}) {
            if(finished) break;
            c.launch(plan);
            leg={};
            for(int i=0;i<steps;i++) {
                Input walk;
                walk.f=i==0?1.f:0.f;
                Frame f{plan.time,plan.yaw,plan.pitch,walk};
                f.play(plan);
                leg.tape.push_back(f);
            }
            finished=planStage(plan,leg);
            if(finished) std::cout<<"Altered run-up F"<<j+1<<" by "<<steps<<" ticks\n";
        }
        Game pilot,other;
        c.launch(pilot);
        FlightCard a,b;
        a.course=c;
        for(auto &f:leg.tape) {
            pilot.yaw=f.yaw;
            pilot.pitch=f.pitch;
            if(f.slip||pilot.slowed)
                pilot.timeStep(f.slip?timestep/.35f:timestep,f.slip);
            slip+=f.slip;
            a.inputs.emplace_back(pilot,f.input);
            assert(a.inputs.back().valid());
            pilot.step(f.input);
            a.peak=max(a.peak,pilot.style.score());
        }
        if(!finished || !pilot.won || pilot.dead) {
            std::cout<<"No pilot solution on "<<j+1<<" after "<<a.inputs.size()<<" ticks\n";
            ++misses;
            continue;
        }
        auto code=a.code();
        assert(FlightCard::decode(code,b) && b.course==c && a.inputs.size()==b.inputs.size());
        b.course.launch(other);
        ReplayTape tape;
        tape.window(b.inputs.size());
        int peak=0;
        for(const auto &f:b.inputs) {
            tape.step(other,f.apply(other));
            peak=max(peak,other.style.score());
        }
        assert(other.won && !other.dead && other.p==pilot.p && other.time==pilot.time && peak==b.peak);
        assert(other.run.scrap==pilot.run.scrap && other.run.kills==pilot.run.kills && other.yb==pilot.yb);
        assert(tape.size()==b.inputs.size());
        ReplayTape::Cursor view;
        assert(tape.seek(tape.size()-1,view) && view.game().p==pilot.p && view.game().won);
        assert(tape.seek(0,view) && !view.game().won);
        if(argc>1) {
            std::ofstream out(std::string(argv[1])+"/Flight-"+std::to_string(j+1)+".slip");
            out<<code;
        }
        ++completed;
        checked+=int(tape.size());
        kills+=other.run.kills;
        longest=max(longest,int(tape.size()));
        std::cout<<"PASS F"<<j+1<<"  "<<tape.size()<<" ticks  "<<code.size()<<" bytes  "<<peak<<" points\n";
    }
    std::cout<<"Verified "<<completed<<" race finishes, "<<misses<<" unresolved pilots, "<<checked<<" ticks, longest "
        <<longest<<", kills "<<kills<<", slow ticks "<<slip<<"\n";
    assert(completed==stages && slip && kills);
}
