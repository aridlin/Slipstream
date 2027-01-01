#pragma once
#include "render.hpp"
#include <string_view>

// The optional standalone model must never enter a tester or store build.
#if defined(SLIPSTREAM_PLAYTEST) || defined(SLIPSTREAM_DEMO) || defined(SLIPSTREAM_STEAM)
#define SLIPSTREAM_HAS_RUNNER 0
#else
#define SLIPSTREAM_HAS_RUNNER 1
#endif

constexpr bool runnerSelected(Avatar pilot) {
    return SLIPSTREAM_HAS_RUNNER && pilot == Avatar::Sonic;
}

// Both the slash shortcut and the console use this exact allowlist.
constexpr Avatar alternatePilot(std::string_view command) {
#if SLIPSTREAM_HAS_RUNNER
    if (command == "soniic") return Avatar::Sonic;
#endif
    return command == "falcon" ? Avatar::Peregrine : Avatar::Sova;
}

// The view model shares the runner's contact targets with the regular suit.
// The title model uses the proportions of the imported rest skeleton.
struct RunnerPose {
    struct Side {
        vec3 hip, knee, ankle, shoulder, elbow, wrist, fingers;
        mat3 shoe{1};
        vec3 knuckles{0, 1, 0};
        float gloveScale = 1, curl = 0;
    };
    Side left, right;
    vec3 centre{};
    mat3 body{1}, head{1};
    bool firstPerson = true;
};

#if SLIPSTREAM_HAS_RUNNER
void drawRunner(Renderer &, const RunnerPose &, const mat4 &);
void drawRunnerTitle(Renderer &, float time, float fov);
#endif
