#pragma once
#include "flight.hpp"
#include <cstring>
#include <string>
#include <string_view>

// One-shot time trials. No account data, shop inventory, bank, beacon or
// network identity travels with the input stream. Versions pin flight physics.
struct TrialCourse {
    enum Field { Flight, Seed, Route, Rules, Weapon, Rig, Count };
    static constexpr int limit[Count] = {stages,10000,3,4,6,4};
    std::array<int,Count> option{4,1,0,1,1,0};
    int operator[](Field f) const { return option[f]; }
    bool operator==(const TrialCourse &) const = default;
    bool valid() const {
        for (int i=0;i<Count;++i)
            if (option[i]<0 || option[i]>=limit[i]) return false;
        return !quiet() || (!option[Weapon] && !option[Rig]);
    }
    bool quiet() const { return option[Rules]==3; }
    void turn(int row,int by) {
        const int n=limit[row];
        option[row]=(option[row]+n+by%n)%n;
        if (quiet()) option[Weapon]=option[Rig]=0;
    }
    FlightRules::Preset preset() const {
        return quiet()?FlightRules::Peaceful:FlightRules::Preset(option[Rules]);
    }
    void launch(Game &g) const {
        g=Game{};
        Run r;
        r.begin(option[Seed],{});
        r.stage=1+option[Flight];
        r.setRewinds(0);
        r.hearts=r.capacity=4;
        r.gun=Riveter+option[Weapon];
        if (option[Rig]) r.rig=FirstRig+option[Rig]-1;
        g.rules=FlightRules::preset(preset());
        g.stage(r,option[Route]);
        g.echoReady=false;
    }
};

struct TrialInput {
    std::array<uint32_t,6> word{};
    TrialInput() = default;
    TrialInput(const Game &g,const Input &i) {
        uint32_t buttons=0;
        int n=0;
        for (bool b:{i.jump,i.hold,i.dash,i.dive,i.fire,i.pulse,i.board,i.grab,i.rocket,
                     i.altFire,i.leftPress,i.rightPress,i.ignite,g.slowed})
            buttons|=uint32_t(b)<<n++;
        // Preserve the exact float bits in cards, including on the GCC 9 Linux SDK.
        static_assert(sizeof(float)==sizeof(uint32_t));
        const float axes[]={i.x,i.f,g.yaw,g.pitch,g.yb};
        std::memcpy(word.data(),axes,sizeof(axes));
        word[5]=buttons|(uint32_t(g.run.handsOut)<<14);
    }
    float value(int i) const {
        float v;
        std::memcpy(&v,&word[i],sizeof(v));
        return v;
    }
    bool valid() const {
        return abs(value(0))<=1 && abs(value(1))<=1 && abs(value(2))<10000 &&
               abs(value(3))<=1.58f && value(4)>=0 && value(4)<=1.0001f && word[5]<=65535;
    }
    Input apply(Game &g) const {
        Input i;
        i.x=value(0); i.f=value(1);
        g.yaw=value(2); g.pitch=value(3); g.yb=value(4);
        uint32_t buttons=word[5];
        for (bool *b:{&i.jump,&i.hold,&i.dash,&i.dive,&i.fire,&i.pulse,&i.board,&i.grab,&i.rocket,
                      &i.altFire,&i.leftPress,&i.rightPress,&i.ignite,&g.slowed}) {
            *b=buttons&1;
            buttons>>=1;
        }
        g.run.handsOut=int(buttons);
        g.syncHands();
        return i;
    }
};

struct FlightCard {
    static constexpr size_t maxTicks=144*180, maxText=830000;
    static constexpr std::string_view version="SLIP09.1-";
    TrialCourse course;
    int peak=0;
    std::vector<TrialInput> inputs;
    // Detect truncated clipboard text before attempting any playback. The
    // checksum only catches copy errors. A challenge is never a ranked result.
    static uint32_t sum(std::string_view data) {
        uint32_t a=1,b=0;
        for (unsigned char c:data) {
            a=(a+c)%65521;
            b=(a+b)%65521;
        }
        return a|(b<<16);
    }
    static constexpr std::string_view alphabet=
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string code() const {
        std::string bytes;
        auto put=[&](uint32_t n,int size) {
            while (size--) {bytes+=char(n&255);n>>=8;}
        };
        for (int j=0;j<TrialCourse::Count;j++) put(course.option[j],j==TrialCourse::Seed?2:1);
        put(inputs.size(),2);
        put(peak,4);
        // Delta mask for changed axes/buttons, high-bit packet for idle holds.
        TrialInput last;
        int held=0;
        auto flush=[&]() {if (held) {put(127+held,1);held=0;}};
        for (const auto &f:inputs) {
            unsigned mask=0;
            for (int j=0;j<6;j++) if(f.word[j]!=last.word[j]) mask|=1u<<j;
            if (!mask) { if (++held==128) flush(); continue; }
            flush();
            put(mask,1);
            for (int j=0;j<6;j++) if(mask&(1u<<j)) put(f.word[j],j==5?2:4);
            last=f;
        }
        flush();
        put(sum(bytes),4);
        std::string out(version);
        uint32_t buf=0;
        int bits=0;
        for (unsigned char c:bytes) {
            buf=buf<<8|c;bits+=8;
            while(bits>=6) {bits-=6;out+=alphabet[(buf>>bits)&63];}
        }
        if (bits) out+=alphabet[(buf<<(6-bits))&63];
        return out;
    }
    // Parse into a temporary card. Rejected imports never wipe a local best.
    static bool decode(std::string_view text,FlightCard &out) {
        if (text.size()>maxText) return false;
        auto space=[](unsigned char c){return c==' ' || c=='\n' || c=='\r' || c=='\t';};
        while(!text.empty() && space(text.front())) text.remove_prefix(1);
        if (!text.starts_with(version)) return false;
        text.remove_prefix(version.size());
        std::array<int,256> table;
        table.fill(-1);
        for (int j=0;j<64;j++) table[unsigned(alphabet[j])]=j;
        uint32_t buf=0;
        int bits=0;
        std::string bytes;
        for (unsigned char c:text) {
            if(space(c)) continue; // Wrapped chat messages preserve the original bytes.
            if(table[c]<0) return false;
            buf=buf<<6|unsigned(table[c]);bits+=6;
            if(bits>=8) {bits-=8;bytes+=char((buf>>bits)&255);}
        }
        if(bytes.size()<17 || bits>=6 || (buf&((1u<<bits)-1))) return false;
        size_t pos=0, end=bytes.size()-4;
        auto get=[&](int size) {
            uint32_t n=0;
            for(int j=0;j<size;j++) n|=uint32_t(uint8_t(bytes[pos++]))<<(8*j);
            return n;
        };
        pos=end;
        if (get(4)!=sum(std::string_view(bytes.data(),end))) return false;
        pos=0;
        FlightCard temp;
        for(int j=0;j<TrialCourse::Count;j++) temp.course.option[j]=int(get(j==TrialCourse::Seed?2:1));
        const size_t count=get(2);
        const auto points=get(4);
        if(!temp.course.valid() || count>maxTicks || points>10000000 || (!count && points)) return false;
        temp.peak=int(points);
        temp.inputs.reserve(count);
        TrialInput f;
        while(pos<end) {
            const unsigned mask=get(1);
            if(mask>=128) {
                if(temp.inputs.size()+mask-127>count) return false;
                temp.inputs.insert(temp.inputs.end(),mask-127,f);
                continue;
            }
            if(!mask || mask>=64 || temp.inputs.size()>=count) return false;
            for(int j=0;j<6;j++) if(mask&(1u<<j)) {
                const int size=j==5?2:4;
                if(pos+size>end) return false;
                f.word[j]=get(size);
            }
            if(!f.valid()) return false;
            temp.inputs.push_back(f);
        }
        if(temp.inputs.size()!=count) return false;
        out=std::move(temp);
        return true;
    }
};

struct TrialPanel {
    TrialCourse course;
    bool numberPad=false;
    int entered=0;
    int row=0, digits=0, ticks=0, peak=0, rivalTicks=0, rivalPeak=0, split=0, station=0;
    bool files=false, open=false, active=false, result=false, checking=false, imported=false, best=false;
    std::string message;
    bool locked(int i) const {return course.quiet() && i>=TrialCourse::Weapon;}
    bool onTop() const { return open || result; }
};
