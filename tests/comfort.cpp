// Listen to a matched four-second gunship encounter. Both passes use the
// Flight 15 simulation, a pilot RPG and the game's own two radio voices.
// Usage: work/comfort [path/to/interleaved-48000-stereo-f32]
#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    struct Stats {
        float peak=0, focus=1;
        double energy=0, mono=0;
        size_t count=0;
        void add(float *p,int n) {
            for(int j=0;j<n;++j) {
                float a=p[2*j], b=p[2*j+1];
                assert(std::isfinite(a) && std::isfinite(b));
                peak=max(peak,max(abs(a),abs(b)));
                energy+=a*a+b*b;
                mono+=.5*(a+b)*(a+b);
                count+=2;
            }
        }
        double rms() const { return sqrt(energy/count); }
    };

    static Stats fly(MixOptions mix, float master, FILE *out) {
        Sound s;
        s.mixer=new Sound::Mixer;
        auto &m=*s.mixer;
        m.enabled=true;
        s.volumes(master,0,1,0,mix);
        Run run;
        run.begin(1,{});
        run.stage=15;
        Game g;
        g.stage(run,0);
        Stats stats;
        int shot=-1, impact=-1;
        for(int tick=0;tick<576;++tick) {
            Input input{};
            input.f=tick<12;
            const auto &e=g.foes[0];
            if (e.hp) {
                auto d=e.pos-g.p-vec3(0,g.eyeHeight(),0);
                g.yaw+=clamp(std::remainder(atan2f(-d.x,-d.z)-g.yaw,6.283185f),-.045f,.045f);
                g.pitch+=clamp(atan2f(d.y,glm::length(vec2(d.x,d.z)))-g.pitch,-.045f,.045f);
            }
            input.rocket=tick==238;
            g.step(input);
            if(shot<0 && g.rocket.active) shot=tick;
            if(shot>=0 && !g.rocket.active && impact<0) impact=tick;
            s.enemies(g);
            s.battle(g);
            s.update(timestep,g.speed,g.floor<0,.52f,true);
            s.turbine(.8f,.9f);
            // Cue a radio exchange over action to exercise intelligibility.
            bool second=tick>=364;
            int age=tick-(second?364:36);
            const char *line=second?"CLEAR THE WING.":"GUNSHIP AHEAD.";
            if(age>=0 && age<180)
                s.speak({line,std::min(size_t(age/10),strlen(line)),age*timestep,second});
            else s.speak({});
            float lr[668]{};
            int frames=(tick+1)*48000/144-tick*48000/144;
            m.render(lr,frames);
            stats.focus=min(stats.focus,m.focusLevel);
            stats.add(lr,frames);
            if(out) assert(fwrite(lr,sizeof(float),2*frames,out)==size_t(2*frames));
        }
        assert(shot==298 && impact==333 && stats.count==384000);
        printf("Night %d focus %d master %.2f   peak %.4f  RMS %.5f  mono/stereo %.3f  bed %.3f\n",
               mix.night, mix.focus, master, stats.peak, stats.rms(),sqrt(stats.mono/stats.energy),stats.focus);
        assert(stats.mono>stats.energy*.27);
        return stats;
    }

    static void run(FILE *out) {
        Sound s;
        s.mixer=new Sound::Mixer;
        auto &m=*s.mixer;
        m.enabled=true;
        float lr[4096]{};
        s.volumes(1,0,0,0,{1,0,false,true});
        m.effectLevel=0;
        m.voice.send({1,0,.48f});
        m.render(lr,2048);
        Stats isolated;
        isolated.add(lr,2048);
        assert(isolated.peak>.001f);
        s.volumes(1,0,0,0,{0,0,false,true});
        m.voice.send({2,0,.48f});
        m.render(lr,2048);
        for(float v:lr) assert(!v);
        for(int i=0;i<80;i++) m.render(lr,2048);
        assert(m.focusLevel==1);
        auto full=fly({},1,out);
        MixOptions quiet{1,.60f,true,true};
        auto night=fly(quiet,1,out);
        auto lower=fly(quiet,.5f,nullptr);
        auto dry=fly({0,1,false,true},1,nullptr);
        assert(full.peak>.31f && full.peak<=.8f && full.focus==1);
        assert(night.peak<=.306f && night.focus<.50f && night.rms()<full.rms());
        assert(lower.peak<=.154f && lower.rms()<night.rms()*.55);
        assert(dry.focus==1 && dry.rms()<full.rms());
    }
};
int main(int argc,char **argv) {
    FILE *p=argc>1?fopen(argv[1],"wb"):nullptr;
    assert(argc==1 || p);
    AudioTest::run(p);
    if(p) assert(!fclose(p));
}
