#define main archivedGame
#include "main.cpp"
#undef main
#include <cassert>
#include <numeric>

int main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    App a;
    a.portraitCheck = true;
    a.init(77, 1, true);
#ifdef _WIN32
    assert(std::string(SDL_GetCurrentVideoDriver()) == "windows");
#else
    assert(std::string(SDL_GetCurrentVideoDriver()) == "offscreen");
#endif
    SteamFlight s;
    a.vrFlight = &s;
    s.width = 896;
    s.height = 928;
    s.head = T({.5f, 1.71f, -.2f}) * Y(.7f);
    s.recenter();
    for (int i = 0; i < 2; ++i) {
        float side = i ? 1 : -1;
        s.offset[i] = T({.032f * side, 0, 0});
        s.lens[i] = glm::frustum(-.055f + side * .004f, .055f + side * .004f, -.058f, .058f, .055f, 610.f);
    }
    auto capture = [&](std::string name) {
        auto &r = a.world;
        auto w = r.w, h = r.h;
        std::vector<unsigned char> eye[2];
        for (int i = 0; i < 2; ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, s.eyes[i].buffer);
            r.w = s.width;
            r.h = s.height;
            r.screenshot("work/vr-" + name + (i ? "-R.png" : "-L.png"));
            eye[i].resize(r.w * r.h * 4);
            glReadPixels(0, 0, r.w, r.h, GL_RGBA, GL_UNSIGNED_BYTE, eye[i].data());
            int bright = 0, dark = 0;
            for (size_t n = 0; n < eye[i].size(); n += 4) {
                bright += eye[i][n] > 135;
                dark += eye[i][n] < 70;
            }
            assert(bright > 1500 && dark > 1500);
        }
        size_t delta = 0;
        for (size_t n = 0; n < eye[0].size(); n += 4)
            delta += abs(eye[0][n] - eye[1][n]) > 8;
        assert(delta > 3000);
        std::cout << name << " different stereo pixels " << delta << std::endl;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        r.w = w;
        r.h = h;
        assert(glGetError() == GL_NO_ERROR && !r.stereo);
    };
    a.frame();
    capture("title");
    a.startOffer(false);
    a.keydown(SDLK_ESCAPE);
    a.frame();
    capture("offer");
    a.keydown(SDLK_y);
    a.keydown(SDLK_ESCAPE);
    for (int j = 0; j < 196; j++)
        a.advance(1.f / 60);
    assert(a.padFlight() && a.hud.school.flying);
    s.head = s.head * T({.11f, -.04f, .05f}) * Y(.19f) * X(-.27f) * Z(.12f);
    a.advance(.011f);
    assert(fabsf(a.game.yaw - .19f) < .001f && fabsf(a.game.pitch + .27f) < .001f);
    assert(glm::distance(vec3(s.tracking()[3]), vec3(.11f, -.04f, .05f)) < .001f);
    s.snap(0);
    s.snap(1);
    s.snap(1);
    assert(fabsf(s.turn + glm::radians(30.f)) < .0001f);
    a.frame();
    capture("lean");
    s.head = mat4(1);
    s.recenter();
    s.head = X(-.14f);
    a.advance(.011f);
    a.frame();
    capture("lesson");
    a.keydown(SDLK_ESCAPE);
    a.keydown(SDLK_ESCAPE);
    a.schoolAction(SchoolBack);
    a.act(Play);
    a.world.opening = -1;
    assert(a.padFlight());
    a.startPad();
    SteamFlight::Hand l, r;
    l.connected = r.connected = true;
    auto pump = [&]() {
        s.controls(l, r, a.padFlight());
        a.events();
        a.events();
    };
    pump();
    pump();
    assert(a.flightPad.handle);
    l.stick.y = 1;
    pump();
    for (int j = 0; j < 12; ++j)
        a.advance(.01f);
    assert(a.game.started);
    r.state.ulButtonPressed = vr::ButtonMaskFromId(vr::k_EButton_A);
    pump();
    a.advance(.02f);
    assert(a.game.floor < 0);
    auto before = a.game.time;
    a.frame();
    capture("flight");
    assert(before == a.game.time);
    s.trackingLost(a);
    assert(a.mode == Mode::Paused);
    a.frame();
    capture("pause");
    auto fixed = s.screen;
    s.head = Y(.25f);
    a.frame();
    assert(s.screen == fixed);
    s.recenter();
    a.frame();
    assert(s.screen != fixed);
    std::cout
        << "SteamVR simulated tracking, snap, recenter, stereo HUD, controller jump and pause passed.\n";
}
