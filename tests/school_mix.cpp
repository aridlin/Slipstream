#define LESSONS_INPUT_ONLY
#include "lessons.cpp"
#undef LESSONS_INPUT_ONLY
#include "../src/school.hpp"
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>
#include <fstream>
struct AudioTest {
    using Take=std::vector<float>;
    static Take fly(int id, bool music, bool award) {
        Sound s;
        s.mixer = new Sound::Mixer;
        s.mute(false);
        s.volumes(1, music ? 1 : 0, 1);
        Game g;
        School school;
        school.flying = true;
        school.index = id == Lesson::Count ? Lesson::Ride : id;
        Lesson &l = school.drill;
        l.begin(g,school.index);
        Take take;
        int finish = -1;
        for (int tick=0;tick<2000;++tick) {
            int flags = 0;
            if (tick >= 288 && finish < 0) {
                auto i=lessonInput(l,g);
                if (id==Lesson::Count) i.board=false;
                assert(l.ready(i));
                g.step(i);
                l.observe(g,i);
                flags = g.flags;
                s.battle(g);
                if (flags & Foot) s.step();
                if (flags & Touch) s.land(g.slam);
                if (flags & Bump) s.land(.9f);
                if (flags & Burst) s.dash();
                if (flags & Catch) s.grab();
                if (school.graded()) {
                    school.record();
                    finish=tick;
                    if (award) s.schoolResult(school.earned(),school.improved);
                    printf("Drill %d %s  %d ticks, grade %d, record %d, music %d, award %d\n",id,l.title(l.id),l.ticks,school.earned(),school.improved,music,award);
                    assert(id==Lesson::Count ? !school.earned() : school.earned()>0);
                }
            }
            const bool stopped = finish >= 0;
            s.enemies(g);
            float rotor = 0, jet = 0, power = 0;
            for (const auto &deck : g.fleet) {
                float near = sat(1 - glm::length(g.p - deck.pose.p) / 45);
                if (deck.heli()) rotor = max(near, rotor);
                else if (near > jet) {
                    jet = near;
                    power = deck.pose.throttle;
                }
            }
            s.turbine(jet, power);
            s.update(timestep, g.speed, g.floor < 0, rotor, !stopped);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size()-1), flags, stopped ? 2 : 1, false, g.seed);
            const int frames = (tick+1)*rate/144 - tick*rate/144;
            const auto at = take.size();
            take.resize(at + 2*frames);
            s.mixer->render(take.data()+at, frames);
            if (finish >= 0 && tick == finish + 143) {
                return {take.end() - 6*rate, take.end()};
            }
        }
        assert(false); return {};
    }
};
int main(int argc, char **argv){
    if(argc!=2) return 2;
    for(bool music:{false,true}) for(int id=0;id<=Lesson::Count;++id) {
        auto a=AudioTest::fly(id,music,false),b=AudioTest::fly(id,music,true);
        assert(a!=b && std::equal(a.begin(),a.begin()+4*rate,b.begin()));
        for(bool award:{false,true}) {
            auto &t=award ? b : a;
            for(float v:t) assert(abs(v)<=.8f);
            auto stem=std::string(argv[1])+"/lesson-"+std::to_string(id)+(music ? "-score":"-effects")+(award ? "-after.f32":"-before.f32");
            std::ofstream out(stem,std::ios::binary);
            out.write(reinterpret_cast<const char*>(t.data()),t.size()*sizeof(float));
            assert(out);
        }
    }
}
