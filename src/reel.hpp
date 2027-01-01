#pragma once
#include "replay.hpp"
#include "reel_panel.hpp"
#include <map>

// Controls and camera motion are local to the viewer. Keep copies of every
// world delivered to the renderer, which may change presentation state.
struct ReplaySession {
    ReplayTape tape;
    ReplayTape::Cursor cursor;
    Game scene;
    std::deque<ReelPanel::Mark> moments;
    int clock = 0;
    float position = 0;
    bool dragging = false, scrubbing = false;
    struct Lens {
        float yaw = 0, pitch = -.2f, length = 6, fov = 70;
        vec3 eye{0};
        vec3 facing() const {
            return mat3(Y(yaw)) * vec3(0,sinf(pitch),-cosf(pitch));
        }
    } lens;
    std::map<int,Lens> path;
    void clear(ReelPanel &ui) {
        tape.clear();
        moments.clear();
        clock = 0;
        ui = {};
        path.clear();
    }
    void record(Game &g,const Input &input,ReelPanel &ui) {
        tape.step(g,input);
        ++clock;
        ui.available = tape.size() > 1;
        if (tape.empty()) { moments.clear(); return; }
        while (!moments.empty() && moments.front().tick <= clock-int(tape.size())) moments.pop_front();
        const int flags = g.flags & (Catch|Perfect|Saved|Kill|Spring|Board|NearMiss|Blast|Leap);
        if (tape.cutBefore(tape.size()-1))
            moments.push_back({clock,0});
        else if (flags && (moments.empty() || clock-moments.back().tick >= 48))
            moments.push_back({clock,flags});
    }
    void open(ReelPanel &ui,bool chase,int fov) {
        ui = {};
        ui.available = ui.open = ui.playing = true;
        ui.last = int(tape.size())-1;
        ui.camera = int(chase);
        for (auto m:moments) ui.marks.push_back({m.tick-clock+ui.last,m.event});
        path.clear();
        dragging = scrubbing = false;
        seek(ui,0);
        lens = {};
        lens.yaw = scene.yaw;
        lens.fov = float(fov);
    }
    void seek(ReelPanel &ui,int tick) {
        tick = std::clamp(tick,0,ui.last);
        if (!tape.seek(tick,cursor)) return;
        ui.tick = tick;
        position = float(tick);
        scene = cursor.game();
        if (ui.camera == 2 && !ui.playing && !ui.exporting) lens=sample(ui);
    }
    void play(ReelPanel &ui,float delta) {
        if (!ui.playing) return;
        float next = std::min(float(ui.last),position+delta*ReplayTape::hz*ui.speeds[ui.rate]);
        if (int(next)!=ui.tick) seek(ui,int(next));
        position = next;
        if (ui.tick == ui.last) {
            if (ui.camera == 2) lens=sample(ui);
            ui.playing = false;
        }
    }
    // Keyframes follow the pilot's position. Going through an origin shift
    // stays continuous. A rewind starts a new shot, never a long camera pan.
    void key(ReelPanel &ui) {
        if (path.erase(ui.tick)==0) path.emplace(ui.tick,lens);
        ui.keys.clear();
        for (const auto &k:path) ui.keys.push_back(k.first);
    }
    Lens sample(const ReelPanel &ui) const {
        if (path.empty()) return lens;
        auto b = path.upper_bound(ui.tick);
        if (b == path.begin()) return b->second;
        auto a=std::prev(b);
        if (b == path.end() || a->first == ui.tick) return a->second;
        for (auto m:ui.marks)
            if (m.event == 0 && m.tick > a->first && m.tick <= b->first)
                return ui.tick < m.tick ? a->second : b->second;
        const float u=ease((position-a->first)/(b->first-a->first));
        Lens view=a->second;
        view.yaw += u*std::remainder(b->second.yaw-view.yaw,6.283185307f);
        view.pitch=std::lerp(view.pitch,b->second.pitch,u);
        view.length=std::lerp(view.length,b->second.length,u);
        view.fov=std::lerp(view.fov,b->second.fov,u);
        return view;
    }
    vec3 focus() const { return scene.p + vec3(0,scene.eyeHeight()*.7f,0); }
    // The free camera lives in the convoy's frame, not the ground frame.
    vec3 offset() const { return vec3(0,0,scene.convoy.offset - cruise*scene.time); }
    void view(ReelPanel &ui,int camera) {
        if (ui.camera==camera) return;
        if (camera==3) lens.eye = focus() - lens.length*lens.facing() - offset();
        ui.camera=camera;
    }
    void move(ReelPanel &ui,float delta) {
        if (ui.camera < 2) return;
        const auto *keys=SDL_GetKeyboardState(nullptr);
        const float d=delta*(keys[SDL_SCANCODE_LSHIFT]?28.f:8.f);
        vec3 shift = vec3(keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A],
                         keys[SDL_SCANCODE_E]-keys[SDL_SCANCODE_Q],
                         keys[SDL_SCANCODE_S]-keys[SDL_SCANCODE_W]);
        if (ui.camera==3) lens.eye += d*mat3(Y(lens.yaw))*shift;
        else {
            lens.yaw += d*.24f*shift.x;
            lens.pitch = clamp(lens.pitch-.19f*shift.y*d,-1.47f,1.47f);
            lens.length = clamp(lens.length+d*shift.z,1.6f,55.f);
        }
    }
    void render(ReelPanel &ui,Renderer &r,int w,int h) {
        const auto savedChase = r.chase;
        const auto *peer = r.partner;
        const float phase = r.rewindPhase;
        r.partner = nullptr;
        r.chase = ui.camera==1;
        r.rewindPhase=-1;
        r.reelCamera=ui.camera>=2;
        Lens v=ui.camera==2 && (ui.playing || ui.exporting) ? sample(ui) : lens;
        if (r.reelCamera) {
            r.reelEye = ui.camera==2 ? focus()-v.length*v.facing() : v.eye+offset();
            r.reelAim = ui.camera==2 ? focus() : r.reelEye+v.facing();
        }
        r.render(scene,w,h,scene.weatherClock(),false,v.fov);
        r.chase=savedChase;
        r.partner=peer;
        r.reelCamera=false;
        r.rewindPhase=phase;
    }
};
