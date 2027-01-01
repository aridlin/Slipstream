#pragma once
#include "dialogue.hpp"
#include "dialogue_pcm.hpp"
#include <cmath>

namespace dialogue {
struct Sample {const int16_t *samples; int length;};
inline Sample sample(int clip){
    if(clip==2)return {sovaPCM,int(sizeof(sovaPCM)/2)};
    return {aureliaPCM,int(sizeof(aureliaPCM)/2)};
}
inline float pitch(int cents){return std::exp2(cents/1200.f);}
// Only the audio thread touches playback state. At most one attack is
// consumed per callback, with a tiny de-click ramp on interruption.
struct Voice {
    std::atomic<int> request{0};
    Sample sound{nullptr,0};
    float pos=0, step=1, gain=0, edge=0, previous=0;
    float filter=0, cutoff=1, slope=0, fade=0;
    void send(Pulse p){
        if(p.clip)request.store(p.clip<0?-1:p.clip+4*(p.cents+512)+4096*int(p.gain*1024.f)+(p.shape<<23),
                                 std::memory_order_relaxed);
    }
    void mix(float* out,int frames,int rate,float volume){
        int cmd=request.exchange(0,std::memory_order_relaxed);
        if(cmd){
            edge=previous;
            if(cmd<0)sound={nullptr,0};
            else {
                sound=sample(cmd&3);
                step=(24000.f/rate)*pitch(((cmd/4)&1023)-512);
                gain=((cmd/4096)&2047)/1024.f;
                const int shape=(cmd>>23)&7;
                // Vary the length, articulation and pitch contours of the
                // two recorded vowels. Always work in source sample time.
                constexpr float extent[]={1,1,.88f,.58f,1,1,.74f,.79f};
                constexpr float tone[]={1,.82f,.42f,.17f,.27f,.72f,.24f,.27f};
                constexpr float bend[]={0,-.055f,.066f,-.09f,-.138f,.16f,-.07f,.115f};
                sound.length=int(sound.length*extent[shape]);
                cutoff=tone[shape];
                slope=bend[shape]/sound.length;
                fade=shape?1.f/240.f:0;
                pos=filter=0;
            }
        }
        for(int i=0;i<frames;i++){
            int j=int(pos);
            if(j>=sound.length && edge==0){previous=0;break;}
            float v=0;
            if(j<sound.length){
                int a=sound.samples[j],b=sound.samples[std::min(j+1,sound.length-1)];
                v=(a+(pos-j)*(b-a))*(gain/32768.f);
                if(fade) {
                    filter+=(v-filter)*cutoff;
                    v=filter*std::min(1.f,(sound.length-pos)*fade);
                }
                pos+=step*(1+slope*pos);
            }
            previous=v+edge;
            edge=std::abs(edge)<.0001f?0:edge*.94f;
            for(int ch=2*i;ch<=2*i+1;++ch)
                out[ch]+=previous*volume;
        }
    }
};
}
