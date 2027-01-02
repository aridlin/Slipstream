#pragma once
#include <openvr.h>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

// SteamVR supplies right-handed metre poses with forward along -Z, as does flight.
struct SteamFlight {
    using M = glm::mat4;
    using V = glm::vec3;
    struct Target {
        GLuint buffer = 0, texture = 0, depth = 0;
        int w = 0, h = 0;
        void bind(int width, int height) {
            if (!buffer) {
                glGenFramebuffers(1, &buffer);
                glGenTextures(1, &texture);
                glGenRenderbuffers(1, &depth);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, buffer);
            glViewport(0, 0, width, height);
            if (w == width && h == height)
                return;
            w = width;
            h = height;
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("SteamVR framebuffer incomplete");
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        ~Target() {
            if (buffer) {
                glDeleteFramebuffers(1, &buffer);
                glDeleteRenderbuffers(1, &depth);
                glDeleteTextures(1, &texture);
            }
        }
    } eyes[2], panel;
    vr::IVRSystem *system = nullptr;
    vr::IVRCompositor *compositor = nullptr;
    uint32_t width = 0, height = 0;
    GLuint program = 0, vao = 0;
    int pad = -1;
    SDL_Joystick *js = nullptr;
    bool centered = false, snapReady = false, inPanel = false, resetHeld = false;
    M head{1}, origin{1}, screen{1}, lens[2]{M(1), M(1)}, offset[2]{M(1), M(1)};
    float turn = 0;
    static M convert(const vr::HmdMatrix34_t &p) {
        M out(1);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++)
                out[j][i] = p.m[i][j];
        return out;
    }
    static float yaw(M pose) { return atan2f(pose[2].x, pose[2].z); }
    static M level(M pose) { return glm::translate(M(1), V(pose[3])) * Y(yaw(pose)); }
    void recenter() {
        origin = glm::inverse(level(head));
        turn = 0;
        centered = true;
        inPanel = false;
    }
    M tracking() const { return Y(turn) * origin * head; }
    void aim(Game &g) const {
        M look = tracking();
        g.yaw = yaw(look);
        g.pitch = asinf(glm::clamp(-look[2].y, -1.f, 1.f));
    }
    void snap(float x) {
        if (fabsf(x) < .35f)
            snapReady = true;
        if (snapReady && fabsf(x) > .74f) {
            snapReady = false;
            turn -= copysignf(glm::radians(30.f), x);
        }
    }
    void attach() {
        if (js)
            return;
        pad = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, SDL_CONTROLLER_BUTTON_MAX, 0);
        if (pad < 0 || !(js = SDL_JoystickOpen(pad)))
            throw std::runtime_error(SDL_GetError());
        SDL_JoystickSetVirtualAxis(js, 4, -32768);
        SDL_JoystickSetVirtualAxis(js, 5, -32768);
    }
    void init() {
        vr::EVRInitError error = vr::VRInitError_None;
        system = vr::VR_Init(&error, vr::VRApplication_Scene);
        if (!system)
            throw std::runtime_error(std::string("SteamVR: ") +
                                     vr::VR_GetVRInitErrorAsEnglishDescription(error));
        compositor = vr::VRCompositor();
        if (!compositor)
            throw std::runtime_error("SteamVR compositor unavailable");
        compositor->SetTrackingSpace(vr::TrackingUniverseStanding);
        system->GetRecommendedRenderTargetSize(&width, &height);
        if (!width || !height || width > 8192 || height > 8192)
            throw std::runtime_error("Invalid SteamVR render size");
        std::cout << "SteamVR " << width << " x " << height << " per eye\n";
        optics();
    }
    void optics() {
        for (int i = 0; i < 2; ++i) {
            auto eye = vr::EVREye(i);
            offset[i] = convert(system->GetEyeToHeadTransform(eye));
            auto p = system->GetProjectionMatrix(eye, .055f, 610.f);
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    lens[i][c][r] = p.m[r][c];
        }
    }
    struct Hand {
        vr::VRControllerState_t state{};
        glm::vec2 stick{};
        bool connected = false;
        bool pressed(vr::EVRButtonId b) const { return state.ulButtonPressed & vr::ButtonMaskFromId(b); }
        bool trigger() const { return state.rAxis[1].x > .45f || pressed(vr::k_EButton_SteamVR_Trigger); }
    };
    Hand read(vr::ETrackedControllerRole role) {
        Hand h;
        auto id = system->GetTrackedDeviceIndexForControllerRole(role);
        if (id == vr::k_unTrackedDeviceIndexInvalid ||
            !system->GetControllerState(id, &h.state, sizeof h.state))
            return {};
        h.connected = true;
        for (int i = 0; i < 5; i++) {
            int type = system->GetInt32TrackedDeviceProperty(
                id, vr::ETrackedDeviceProperty(vr::Prop_Axis0Type_Int32 + i));
            if (type != vr::k_eControllerAxis_Joystick && type != vr::k_eControllerAxis_TrackPad)
                continue;
            auto a = h.state.rAxis[i];
            h.stick = {a.x, a.y};
            if (type == vr::k_eControllerAxis_Joystick)
                break;
        }
        return h;
    }
    void controls(Hand l, Hand r, bool flying) {
        using namespace vr;
        if (!js && (l.connected || r.connected))
            attach();
        if (!js)
            return;
        auto button = [&](int b, bool on) { SDL_JoystickSetVirtualButton(js, b, on); };
        auto axis = [&](int a, float x) {
            SDL_JoystickSetVirtualAxis(js, a, Sint16(glm::clamp(x, -1.f, 1.f) * 32767));
        };
        axis(0, l.stick.x);
        axis(1, -l.stick.y);
        axis(2, flying ? 0.f : r.stick.x);
        axis(3, flying ? 0.f : -r.stick.y);
        axis(4, flying && l.trigger() ? 1 : -1);
        axis(5, flying && r.trigger() ? 1 : -1);
        button(SDL_CONTROLLER_BUTTON_A,
               r.pressed(k_EButton_A) || r.pressed(k_EButton_SteamVR_Touchpad) || (!flying && r.trigger()));
        button(SDL_CONTROLLER_BUTTON_B, r.pressed(k_EButton_ApplicationMenu) || (!flying && l.trigger()));
        button(SDL_CONTROLLER_BUTTON_X, l.pressed(k_EButton_A) || l.pressed(k_EButton_SteamVR_Touchpad));
        button(SDL_CONTROLLER_BUTTON_Y, flying && r.stick.y > .78f);
        button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, l.pressed(k_EButton_Grip));
        button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, r.pressed(k_EButton_Grip));
        button(SDL_CONTROLLER_BUTTON_START, l.pressed(k_EButton_ApplicationMenu));
        button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, r.stick.y < -.78f);
        button(SDL_CONTROLLER_BUTTON_DPAD_UP, !flying && r.stick.y > .78f);
        button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, !flying && r.stick.x < -.78f);
        button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, !flying && r.stick.x > .78f);

        SDL_GameControllerUpdate();
    }
    template <class App> void trackingLost(App &a) {
        inPanel = false;
        if (a.padFlight() && !a.hud.room.active())
            a.setMode(Mode::Paused);
    }
    template <class App> bool poll(App &a) {
        vr::VREvent_t e{};
        while (system->PollNextEvent(&e, sizeof e)) {
            if (e.eventType == vr::VREvent_Quit) {
                system->AcknowledgeQuit_Exiting();
                a.running = false;
                return false;
            }
            if (e.eventType == vr::VREvent_IpdChanged)
                optics();
            if (e.eventType == vr::VREvent_SeatedZeroPoseReset ||
                e.eventType == vr::VREvent_ChaperoneUniverseHasChanged)
                centered = false;
        }
        vr::TrackedDevicePose_t pose{};
        auto result = compositor->WaitGetPoses(&pose, 1, nullptr, 0);
        if (result != vr::VRCompositorError_None && result != vr::VRCompositorError_DoNotHaveFocus)
            throw std::runtime_error("SteamVR tracking error " + std::to_string(result));
        if (result != vr::VRCompositorError_None || !pose.bPoseIsValid || !pose.bDeviceIsConnected ||
            !system->IsInputAvailable()) {
            controls({}, {}, false);
            trackingLost(a);
            compositor->ClearLastSubmittedFrame();
            SDL_Delay(12);
            return false;
        }
        head = convert(pose.mDeviceToAbsoluteTracking);
        auto l = read(vr::TrackedControllerRole_LeftHand), r = read(vr::TrackedControllerRole_RightHand);
        bool reset = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_F10] ||
                     (!a.padFlight() && l.pressed(vr::k_EButton_Grip) && r.pressed(vr::k_EButton_Grip));
        if (!centered || (reset && !resetHeld))
            recenter();
        resetHeld = reset;
        if (reset)
            l = r = {};
        if (!a.flightPad.handle || js)
            controls(l, r, a.padFlight());
        if (a.padFlight()) {
            float x = js ? r.stick.x : a.flightPad.stick(1, a.hud.settings.controller).x;
            snap(x);
            aim(a.game);
        } else
            snapReady = false;
        return true;
    }
    void drawPanel(int i, bool flight) {
        if (!program) {
            glGenVertexArrays(1, &vao);
            program = shader(R"(#version 330 core
                uniform mat4 clip;
                out vec2 uv;
                void main(){
                    uv=vec2(gl_VertexID&1,gl_VertexID>>1);
                    gl_Position=clip*vec4(uv*2.-1.,0.,1.);
                })",
                             R"(#version 330 core
                in vec2 uv;
                uniform sampler2D pane;
                uniform bool overlay;
                out vec4 color;
                void main(){
                    color=texture(pane,uv);
                    if(!overlay) color.a=1.;
                })");
        }
        // The menu stays put in the room. Flight instruments and the sight
        // travel with the headset, sharing one physical plane between eyes.
        auto panelPose = flight ? M(1) : glm::inverse(head) * screen;
        float halfWidth = flight ? 1.52f : 1.72f;
        auto model = glm::scale(glm::translate(panelPose, V(0, 0, -2.25f)),
                                V(halfWidth, halfWidth * panel.h / panel.w, 1));
        auto clip = lens[i] * glm::inverse(offset[i]) * model;
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "clip"), 1, GL_FALSE, glm::value_ptr(clip));
        glUniform1i(glGetUniformLocation(program, "overlay"), flight);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, panel.texture);
        glBindVertexArray(vao);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    template <class App> void flightPanel(App &a, int w, int h) {
        panel.bind(w, h);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        auto &r = a.world;
        r.w = w;
        r.h = h;
        auto view = tracking();
        r.eye = a.game.p + V(0, a.game.eyeHeight() + .04f, 0) + V(view[3]);
        r.relativeVP = glm::perspective(2.f * atanf(1.52f * h / (2.25f * w)), float(w) / h, .055f, 610.f) *
                       M(glm::transpose(glm::mat3(view)));
        r.vp = r.relativeVP * T(-r.eye);
    }
    template <class App> void present(App &a, int w, int h, bool flight) {
        auto &r = a.world;
        if (!flight) {
            if (!inPanel)
                screen = level(head);
            panel.bind(w, h);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }
        inPanel = !flight;
        const M center = tracking();
        const V anchor = a.game.p + V(0, a.game.eyeHeight() + .04f, 0) + V(center[3]);
        bool chase = r.chase;
        for (int i = 0; i < 2; ++i) {
            eyes[i].bind(width, height);
            if (flight) {
                M pose = center * offset[i];
                Renderer::Stereo eye{anchor, anchor + V(pose[3]) - V(center[3]), M(glm::mat3(pose)), lens[i],
                                     eyes[i].buffer};
                r.stereo = &eye;
                r.chase = false;
                r.render(a.game, width, height, a.tm, false, a.hud.settings.verticalFov);
                r.stereo = nullptr;
                r.chase = chase;
            } else {
                glClearColor(.027f, .023f, .019f, 1);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            }
            drawPanel(i, flight);
        }
        r.w = w;
        r.h = h;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (flight) {
            int cropped = std::min(int(height), int(width) * h / w),
                wide = std::min(int(width), int(height) * w / h);
            int x = (int(width) - wide) / 2, y = (int(height) - cropped) / 2;
            glBindFramebuffer(GL_READ_FRAMEBUFFER, eyes[0].buffer);
            glBlitFramebuffer(x, y, x + wide, y + cropped, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        }
        glViewport(0, 0, w, h);
        if (compositor) {
            for (int i = 0; i < 2; i++) {
                vr::Texture_t image{reinterpret_cast<void *>(uintptr_t(eyes[i].texture)),
                                    vr::TextureType_OpenGL, vr::ColorSpace_Gamma};
                auto rc = compositor->Submit(vr::EVREye(i), &image);
                if (rc != vr::VRCompositorError_None && rc != vr::VRCompositorError_DoNotHaveFocus)
                    throw std::runtime_error("SteamVR submission error " + std::to_string(rc));
            }
            glFlush();
            compositor->PostPresentHandoff();
        }
    }
    ~SteamFlight() {
        if (js)
            SDL_JoystickClose(js);
        if (pad >= 0)
            SDL_JoystickDetachVirtual(pad);
        if (system)
            vr::VR_Shutdown();
        if (program)
            glDeleteProgram(program);
        if (vao)
            glDeleteVertexArrays(1, &vao);
    }
};
