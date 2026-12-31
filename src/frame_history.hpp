#pragma once
#include <array>
#include <cstdio>
#include <cmath>
#include <SDL.h>
#include "opengl.hpp"

// Query only when the graph is visible. An occupied slot gets skipped
// rather than waiting on the driver or forcing a GPU/CPU rendezvous.
struct FrameHistory {
    struct Sample {
        float frame = 0, gpu = 0;
    };
    static constexpr int count = 120;
    std::array<Sample, count> history{};
    int head = 0, used = 0;
    float mean = 0, peak = 0, render = 0;
    Uint64 last = 0;
#ifndef SLIP_GLES
    GLuint ids[5]{};
    bool pending[5]{}, measuring = false;
    int slot = 0;
    PFNGLGENQUERIESPROC gen = nullptr;
    PFNGLBEGINQUERYPROC start = nullptr;
    PFNGLENDQUERYPROC finish = nullptr;
    PFNGLGETQUERYOBJECTUIVPROC result = nullptr;
    bool tried = false;
    void gpuSample() {
        if (!tried) {
            tried = true;
            gen = reinterpret_cast<decltype(gen)>(SDL_GL_GetProcAddress("glGenQueries"));
            start = reinterpret_cast<decltype(start)>(SDL_GL_GetProcAddress("glBeginQuery"));
            finish = reinterpret_cast<decltype(finish)>(SDL_GL_GetProcAddress("glEndQuery"));
            result = reinterpret_cast<decltype(result)>(SDL_GL_GetProcAddress("glGetQueryObjectuiv"));
            if (gen && start && finish && result)
                gen(5, ids);
        }
        if (!ids[0])
            return;
        slot = (slot + 1) % 5;
        if (pending[slot]) {
            GLuint ready = 0;
            result(ids[slot], GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready)
                return;
            result(ids[slot], GL_QUERY_RESULT, &ready);
            render = ready / 1e6f;
            pending[slot] = false;
        }
        start(GL_TIME_ELAPSED, ids[slot]);
        measuring = true;
    }
#endif
    void begin(bool enabled) {
        if (!enabled) {
            last = 0;
            used = 0;
            return;
        }
        auto now = SDL_GetPerformanceCounter();
        float ms = last ? float(now - last) * 1000.f / SDL_GetPerformanceFrequency() : 0;
        last = now;
        if (ms > 500)
            used = 0;
#ifndef SLIP_GLES
        gpuSample();
#endif
        if (ms <= 0 || ms > 500)
            return;
        history[head] = {ms, render};
        head = (head + 1) % count;
        used = std::min(count, used + 1);
        if (used < 12 || head % 10 == 0) {
            mean = peak = 0;
            int samples = std::min(used, 60);
            for (int j = 1; j <= samples; ++j) {
                float dt = history[(head + count - j) % count].frame;
                mean += dt;
                peak = std::max(peak, dt);
            }
            mean /= samples;
        }
    }
    void end() {
#ifndef SLIP_GLES
        if (measuring) {
            finish(GL_TIME_ELAPSED);
            pending[slot] = true;
            measuring = false;
        }
#endif
    }
    template <class UI> void plot(UI &ui, const Theme &t) const {
        if (!used || mean <= 0)
            return;
        // Touch puts the RPG and EMP directly below the meter.
        float x = ui.width - (ui.pad.enabled ? 590 : 282), y = ui.pad.enabled ? 211 : 244;
        ui.rect(x - 12, y - 27, 264, 114, t.ink, .94f);
        char value[64];
        snprintf(value, sizeof(value), "%3.0f FPS   %4.1f MS", 1000.f / mean, mean);
        ui.text(x, y - 6, value, 18, t.paper);
        for (float budget : {16.667f, 33.333f})
            ui.rect(x, y + 57 - budget * 1.6f, 240, 1, t.paper, .32f);
        for (int i = 0; i < used; ++i) {
            auto a = history[(head + count - used + i) % count];
            float u = x + 2 * (count - used + i), h = std::min(56.f, a.frame * 1.6f);
            ui.rect(u, y + 57 - h, 2, h, t.paper);
            if (a.gpu > 0) {
                h = std::min(56.f, a.gpu * 1.6f);
                ui.rect(u, y + 57 - h, 2, h, legibleAccent(t));
            }
        }
        snprintf(value, sizeof(value), "PEAK %.1f", peak);
        ui.text(x, y + 77, value, 15, t.paper);
        if (render > 0) {
            snprintf(value, sizeof(value), "GPU %.1f MS", render);
            ui.text(x + 121, y + 77, value, 15, legibleAccent(t));
        }
    }
};
