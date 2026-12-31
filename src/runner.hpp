#pragma once
#include "flight.hpp"

struct Renderer;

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

void drawRunner(Renderer &, const RunnerPose &, const mat4 &);
void drawRunnerTitle(Renderer &, float time, float fov);
