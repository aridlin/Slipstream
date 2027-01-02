#pragma once
#include <EGL/egl.h>
#ifdef __ANDROID__
#include <android/log.h>
#include <jni.h>
#define XR_USE_PLATFORM_ANDROID
#endif
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <array>
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

// Same world, HUD and player model as the PC preview. The runtime owns the eye textures.
struct QuestFlight {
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
                throw std::runtime_error("Panel framebuffer incomplete");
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

    uint32_t width = 0, height = 0;
    GLuint program = 0, vao = 0;
    int pad = -1;
    SDL_Joystick *js = nullptr;
    bool centered = false, snapReady = false, inPanel = false, resetHeld = false;
    M head{1}, origin{1}, screen{1}, lens[2]{M(1), M(1)}, offset[2]{M(1), M(1)};
    float turn = 0;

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

    XrInstance instance{};
    XrSession session{};
    XrSpace local{}, viewer{};
    XrSystemId sys{};
    XrSessionState state = XR_SESSION_STATE_UNKNOWN;
    bool running = false, begun = false;
    XrTime predicted{};
    XrView views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
    XrActionSet actions{};
    enum Control {
        Move,
        Turn,
        LeftTrigger,
        RightTrigger,
        LeftGrip,
        RightGrip,
        A,
        B,
        X,
        YButton,
        Menu,
        StickL,
        StickR,
        Count
    };
    XrAction inputs[Count]{};
    static void check(XrResult result, const char *operation) {
        if (XR_FAILED(result))
            throw std::runtime_error(std::string(operation) + " (" + std::to_string(result) + ")");
    }
    static M pose(XrPosef p) {
        auto q = p.orientation;
        return T({p.position.x, p.position.y, p.position.z}) * glm::mat4_cast(glm::quat(q.w, q.x, q.y, q.z));
    }
    void locateEyes(XrPosef center) {
        head = pose(center);
        for (int i = 0; i < 2; ++i) {
            offset[i] = glm::inverse(head) * pose(views[i].pose);
            auto f = views[i].fov;
            const float z = .055f;
            lens[i] = glm::frustum(tanf(f.angleLeft) * z, tanf(f.angleRight) * z, tanf(f.angleDown) * z,
                                   tanf(f.angleUp) * z, z, 610.f);
        }
    }
    struct Chain {
        XrSwapchain handle{};
        std::vector<XrSwapchainImageOpenGLESKHR> images;
        GLuint buffer = 0, depth = 0;
        void init(XrSession session, int format, int w, int h) {
            XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};
            c.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
            c.format = format;
            c.width = w;
            c.height = h;
            c.sampleCount = c.faceCount = c.arraySize = c.mipCount = 1;
            check(xrCreateSwapchain(session, &c, &handle), "eye swapchain");
            uint32_t count = 0;
            check(xrEnumerateSwapchainImages(handle, 0, &count, nullptr), "eye image count");
            images.resize(count, {XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
            check(xrEnumerateSwapchainImages(handle, count, &count,
                                             reinterpret_cast<XrSwapchainImageBaseHeader *>(images.data())),
                  "eye images");
            glGenFramebuffers(1, &buffer);
            glGenRenderbuffers(1, &depth);
            glBindRenderbuffer(GL_RENDERBUFFER, depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        }
        void bind(int w, int h) {
            uint32_t index = 0;
            XrSwapchainImageAcquireInfo a{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
            check(xrAcquireSwapchainImage(handle, &a, &index), "acquire");
            XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            wait.timeout = XR_INFINITE_DURATION;
            check(xrWaitSwapchainImage(handle, &wait), "wait image");
            glBindFramebuffer(GL_FRAMEBUFFER, buffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                   images.at(index).image, 0);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Incomplete Quest eye framebuffer");
            glViewport(0, 0, w, h);
        }
        void release() {
            GLenum attachment = GL_DEPTH_ATTACHMENT;
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &attachment);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glFlush();
            XrSwapchainImageReleaseInfo r{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
            check(xrReleaseSwapchainImage(handle, &r), "release");
        }
        void close() {
            if (buffer)
                glDeleteFramebuffers(1, &buffer);
            if (depth)
                glDeleteRenderbuffers(1, &depth);
            if (handle)
                xrDestroySwapchain(handle);
        }
    } chains[2];
    XrPath path(const char *s) {
        XrPath p{};
        check(xrStringToPath(instance, s, &p), s);
        return p;
    }
    void bindTouch() {
        XrActionSetCreateInfo set{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy(set.actionSetName, "flight");
        strcpy(set.localizedActionSetName, "Flight");
        check(xrCreateActionSet(instance, &set, &actions), "flight actions");
        XrActionSuggestedBinding map[Count]{};
        auto bind = [&](Control c, const char *name, const char *input,
                        XrActionType type = XR_ACTION_TYPE_BOOLEAN_INPUT) {
            XrActionCreateInfo a{XR_TYPE_ACTION_CREATE_INFO};
            a.actionType = type;
            strcpy(a.actionName, name);
            strcpy(a.localizedActionName, name);
            check(xrCreateAction(actions, &a, &inputs[c]), name);
            map[c] = {inputs[c], path(input)};
        };
        bind(Move, "move", "/user/hand/left/input/thumbstick", XR_ACTION_TYPE_VECTOR2F_INPUT);
        bind(Turn, "turn", "/user/hand/right/input/thumbstick", XR_ACTION_TYPE_VECTOR2F_INPUT);
        bind(LeftTrigger, "grab", "/user/hand/left/input/trigger/value", XR_ACTION_TYPE_FLOAT_INPUT);
        bind(RightTrigger, "fire", "/user/hand/right/input/trigger/value", XR_ACTION_TYPE_FLOAT_INPUT);
        bind(LeftGrip, "dash", "/user/hand/left/input/squeeze/value", XR_ACTION_TYPE_FLOAT_INPUT);
        bind(RightGrip, "rocket", "/user/hand/right/input/squeeze/value", XR_ACTION_TYPE_FLOAT_INPUT);
        bind(A, "jump", "/user/hand/right/input/a/click");
        bind(B, "dive", "/user/hand/right/input/b/click");
        bind(X, "board", "/user/hand/left/input/x/click");
        bind(YButton, "pulse", "/user/hand/left/input/y/click");
        bind(Menu, "pause", "/user/hand/left/input/menu/click");
        bind(StickL, "slow", "/user/hand/left/input/thumbstick/click");
        bind(StickR, "swap", "/user/hand/right/input/thumbstick/click");
        XrInteractionProfileSuggestedBinding bindings{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        bindings.interactionProfile = path("/interaction_profiles/oculus/touch_controller");
        bindings.countSuggestedBindings = Count;
        bindings.suggestedBindings = map;
        check(xrSuggestInteractionProfileBindings(instance, &bindings), "Touch bindings");
        XrSessionActionSetsAttachInfo attachInfo{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attachInfo.countActionSets = 1;
        attachInfo.actionSets = &actions;
        check(xrAttachSessionActionSets(session, &attachInfo), "attach actions");
    }
    void init() {
#ifdef __ANDROID__
        auto env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
        JavaVM *vm = nullptr;
        if (!env || env->GetJavaVM(&vm) != JNI_OK)
            throw std::runtime_error("Missing Android JVM");
        jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (!activity)
            throw std::runtime_error("Missing SDL activity");
        PFN_xrInitializeLoaderKHR loader = nullptr;
        check(xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR",
                                    reinterpret_cast<PFN_xrVoidFunction *>(&loader)),
              "Android XR loader");
        XrLoaderInitInfoAndroidKHR info{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        info.applicationVM = vm;
        info.applicationContext = activity;
        check(loader(reinterpret_cast<XrLoaderInitInfoBaseHeaderKHR *>(&info)), "initialize loader");
        XrInstanceCreateInfoAndroidKHR app{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
        app.applicationVM = vm;
        app.applicationActivity = activity;
        const char *extensions[] = {XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,
                                    XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
        XrInstanceCreateInfo create{XR_TYPE_INSTANCE_CREATE_INFO};
        create.next = &app;
        strcpy(create.applicationInfo.applicationName, "Slipstream");
        create.applicationInfo.applicationVersion = 1;
        create.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
        create.enabledExtensionCount = 2;
        create.enabledExtensionNames = extensions;
        check(xrCreateInstance(&create, &instance), "create OpenXR instance");
        env->DeleteLocalRef(activity);
        XrSystemGetInfo request{XR_TYPE_SYSTEM_GET_INFO};
        request.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        check(xrGetSystem(instance, &request, &sys), "Quest system");
        PFN_xrGetOpenGLESGraphicsRequirementsKHR requirements{};
        check(xrGetInstanceProcAddr(instance, "xrGetOpenGLESGraphicsRequirementsKHR",
                                    reinterpret_cast<PFN_xrVoidFunction *>(&requirements)),
              "graphics requirements");
        XrGraphicsRequirementsOpenGLESKHR limits{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
        check(requirements(instance, sys, &limits), "GLES limits");
        XrGraphicsBindingOpenGLESAndroidKHR gl{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
        gl.display = eglGetCurrentDisplay();
        gl.context = eglGetCurrentContext();
        EGLint id = 0, count = 0;
        if (!eglQueryContext(gl.display, gl.context, EGL_CONFIG_ID, &id))
            throw std::runtime_error("No EGL context");
        EGLint attributes[] = {EGL_CONFIG_ID, id, EGL_NONE};
        if (!eglChooseConfig(gl.display, attributes, &gl.config, 1, &count) || !count)
            throw std::runtime_error("Missing EGL config");
        XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};
        sessionInfo.next = &gl;
        sessionInfo.systemId = sys;
        check(xrCreateSession(instance, &sessionInfo, &session), "create Quest session");
        bindTouch();
        XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        space.poseInReferenceSpace.orientation.w = 1;
        space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        check(xrCreateReferenceSpace(session, &space, &local), "local space");
        space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
        check(xrCreateReferenceSpace(session, &space, &viewer), "view space");
        XrViewConfigurationView config[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW},
                                             {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        uint32_t total = 0;
        check(xrEnumerateViewConfigurationViews(instance, sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2,
                                                &total, config),
              "stereo optics");
        if (total != 2)
            throw std::runtime_error("Expected stereo");
        width = std::min(1344u, config[0].recommendedImageRectWidth * 4 / 5) & ~3u;
        height = (width * config[0].recommendedImageRectHeight / config[0].recommendedImageRectWidth) & ~3u;
        check(xrEnumerateSwapchainFormats(session, 0, &total, nullptr), "format count");
        std::vector<int64_t> formats(total);
        check(xrEnumerateSwapchainFormats(session, total, &total, formats.data()), "formats");
        int format =
            std::find(formats.begin(), formats.end(), GL_RGBA8) != formats.end() ? GL_RGBA8 : GL_SRGB8_ALPHA8;
        for (auto &c : chains)
            c.init(session, format, width, height);
        attach();
        SDL_Log("Quest OpenXR initialized %ux%u per eye", width, height);
#endif
    }
    struct Hands {
        glm::vec2 left{}, right{};
        bool keys[Count]{};
    };
    Hands read() {
        XrActiveActionSet active{actions, XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets = 1;
        sync.activeActionSets = &active;
        if (xrSyncActions(session, &sync) != XR_SUCCESS)
            return {};
        Hands h;
        for (int i = 0; i < Count; i++) {
            XrActionStateGetInfo query{XR_TYPE_ACTION_STATE_GET_INFO};
            query.action = inputs[i];
            if (i <= Turn) {
                XrActionStateVector2f s{XR_TYPE_ACTION_STATE_VECTOR2F};
                check(xrGetActionStateVector2f(session, &query, &s), "stick input");
                if (s.isActive)
                    (i == Move ? h.left : h.right) = {s.currentState.x, s.currentState.y};
            } else if (i <= RightGrip) {
                XrActionStateFloat s{XR_TYPE_ACTION_STATE_FLOAT};
                check(xrGetActionStateFloat(session, &query, &s), "analog input");
                h.keys[i] = s.isActive && s.currentState > .48f;
            } else {
                XrActionStateBoolean s{XR_TYPE_ACTION_STATE_BOOLEAN};
                check(xrGetActionStateBoolean(session, &query, &s), "button input");
                h.keys[i] = s.isActive && s.currentState;
            }
        }
        return h;
    }
    void controls(Hands h, bool flying) {
        if (!js)
            return;
        auto button = [&](int i, bool down) { SDL_JoystickSetVirtualButton(js, i, down); };
        auto axis = [&](int i, float v) {
            SDL_JoystickSetVirtualAxis(js, i, Sint16(glm::clamp(v, -1.f, 1.f) * 32767));
        };
        auto &k = h.keys;
        axis(0, h.left.x);
        axis(1, -h.left.y);
        axis(2, flying ? 0 : h.right.x);
        axis(3, flying ? 0 : -h.right.y);
        axis(4, flying && k[LeftTrigger] ? 1 : -1);
        axis(5, flying && k[RightTrigger] ? 1 : -1);
        button(SDL_CONTROLLER_BUTTON_A, k[A] || (!flying && k[RightTrigger]));
        button(SDL_CONTROLLER_BUTTON_B, k[B] || (!flying && k[LeftTrigger]));
        button(SDL_CONTROLLER_BUTTON_X, k[X]);
        button(SDL_CONTROLLER_BUTTON_Y, k[YButton]);
        button(SDL_CONTROLLER_BUTTON_START, k[Menu]);
        button(SDL_CONTROLLER_BUTTON_LEFTSTICK, k[StickL]);
        button(SDL_CONTROLLER_BUTTON_BACK, !flying && k[StickR]);
        if (flying) {
            button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, k[StickR]);
            button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, h.right.y < -.78f);
            button(SDL_CONTROLLER_BUTTON_DPAD_UP, h.right.y > .78f);
            button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, false);
        }
        button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, k[LeftGrip]);
        button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, k[RightGrip]);
        if (!flying) {
            button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, !flying && h.right.y < -.78f);
            button(SDL_CONTROLLER_BUTTON_DPAD_UP, !flying && h.right.y > .78f);
            button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, !flying && h.right.x < -.78f);
            button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, !flying && h.right.x > .78f);
        }
        SDL_GameControllerUpdate();
    }
    template <class App> void trackingLost(App &a) {
        inPanel = false;
        if (a.padFlight() && !a.hud.room.active())
            a.setMode(Mode::Paused);
    }

    void finish(const XrCompositionLayerBaseHeader *layer = nullptr) {
        if (!begun)
            return;
        XrFrameEndInfo e{XR_TYPE_FRAME_END_INFO};
        e.displayTime = predicted;
        e.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        if (layer) {
            e.layerCount = 1;
            e.layers = &layer;
        }
        begun = false;
        check(xrEndFrame(session, &e), "end frame");
    }
    template <class App> bool poll(App &a) {
        finish();
        XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
        while (xrPollEvent(instance, &event) == XR_SUCCESS) {
            if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                state = reinterpret_cast<XrEventDataSessionStateChanged *>(&event)->state;
                if (state == XR_SESSION_STATE_READY && !running) {
                    XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};
                    b.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    check(xrBeginSession(session, &b), "begin session");
                    running = true;
                } else if (state == XR_SESSION_STATE_STOPPING && running) {
                    check(xrEndSession(session), "end session");
                    running = false;
                    centered = false;
                } else if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING) {
                    a.running = false;
                    return false;
                }
            } else if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
                a.running = false;
                return false;
            } else if (event.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)
                centered = false;
            event = {XR_TYPE_EVENT_DATA_BUFFER};
        }
        if (state != XR_SESSION_STATE_FOCUSED) {
            controls({}, false);
            trackingLost(a);
        }
        if (!running) {
            SDL_Delay(8);
            return false;
        }
        XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};
        XrFrameState frame{XR_TYPE_FRAME_STATE};
        check(xrWaitFrame(session, &wait, &frame), "wait frame");
        predicted = frame.predictedDisplayTime;
        XrFrameBeginInfo b{XR_TYPE_FRAME_BEGIN_INFO};
        check(xrBeginFrame(session, &b), "begin frame");
        begun = true;
#ifdef __ANDROID__
        if (!eglGetCurrentContext()) {
            finish();
            return false;
        }
#endif
        if (!frame.shouldRender) {
            finish();
            return false;
        }
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        check(xrLocateSpace(viewer, local, predicted, &loc), "head pose");
        XrViewLocateInfo v{XR_TYPE_VIEW_LOCATE_INFO};
        v.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        v.displayTime = predicted;
        v.space = local;
        XrViewState flags{XR_TYPE_VIEW_STATE};
        uint32_t count = 0;
        check(xrLocateViews(session, &v, &flags, 2, &count, views), "eye poses");
        constexpr auto valid = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
        constexpr auto tracked =
            XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
        if (count != 2 || (flags.viewStateFlags & valid) != valid ||
            (loc.locationFlags & tracked) != tracked) {
            controls({}, false);
            trackingLost(a);
            finish();
            return false;
        }
        locateEyes(loc.pose);
        auto h = state == XR_SESSION_STATE_FOCUSED ? read() : Hands{};
        bool reset = !a.padFlight() && h.keys[LeftGrip] && h.keys[RightGrip];
        if (!centered || (reset && !resetHeld))
            recenter();
        resetHeld = reset;
        if (reset)
            h = {};
        controls(h, a.padFlight());
        if (a.padFlight()) {
            snap(h.right.x);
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

    void canvas(int &w, int &h) {
        w = 1440;
        h = 810;
        panel.bind(w, h);
    }
    template <class App> void present(App &a, int w, int h, bool flight) {
        auto &r = a.world;
        if (!flight && !inPanel)
            screen = level(head);
        inPanel = !flight;
        XrCompositionLayerProjectionView projections[2] = {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
                                                           {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
        const M center = tracking();
        const V anchor = a.game.p + V(0, a.game.eyeHeight() + .04f, 0) + V(center[3]);
        for (int i = 0; i < 2; i++) {
            auto &chain = chains[i];
            GLuint target = 0;
#ifdef __ANDROID__
            chain.bind(width, height);
            target = chain.buffer;
#else
            eyes[i].bind(width, height);
            target = eyes[i].buffer;
#endif
            if (flight) {
                M view = center * offset[i];
                Renderer::Stereo eye{anchor, anchor + V(view[3]) - V(center[3]), M(glm::mat3(view)), lens[i],
                                     target};
                bool chase = r.chase;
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
            projections[i].pose = views[i].pose;
            projections[i].fov = views[i].fov;
            projections[i].subImage.swapchain = chain.handle;
            projections[i].subImage.imageRect.extent = {int(width), int(height)};
#ifdef __ANDROID__
            chain.release();
#endif
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        r.w = w;
        r.h = h;
        XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space = local;
        layer.viewCount = 2;
        layer.views = projections;
        finish(reinterpret_cast<XrCompositionLayerBaseHeader *>(&layer));
    }
    ~QuestFlight() {
        if (js)
            SDL_JoystickClose(js);
        if (pad >= 0)
            SDL_JoystickDetachVirtual(pad);
        if (program)
            glDeleteProgram(program);
        if (vao)
            glDeleteVertexArrays(1, &vao);
        for (auto &c : chains)
            c.close();
        if (viewer)
            xrDestroySpace(viewer);
        if (local)
            xrDestroySpace(local);
        if (session)
            xrDestroySession(session);
        if (actions)
            xrDestroyActionSet(actions);
        if (instance)
            xrDestroyInstance(instance);
    }
};
