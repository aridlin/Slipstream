namespace {
// The lost take only carries a pose. Give the suit a neutral body to animate
// so it cannot inherit this timeline's gun, cockpit, injuries or climbing hand.
void drawEcho(Renderer &r, const Game &g) {
    const auto &e = g.echo;
    constexpr vec3 up(0, 1, 0);
    const float range = glm::distance(r.eye, e.p + up);
    const float fade = ease(e.age / .15f) * ease(e.remaining / .27f) *
                       ease((range - 1.49f) / 1.66f) * ease((glm::distance(g.p, e.p) - .68f) / 1.16f);
    if (fade < .01f)
        return;

    static Game body;
    body.p = e.p;
    body.velocity = e.velocity;
    body.yaw = e.yaw;
    body.pitch = e.pitch;
    body.time = e.age;
    body.gait = e.gait;
    body.speed = e.speed;
    body.wingPose = e.wingPose;
    body.gliding = e.wingPose > .1f;
    const bool planted = e.floor >= 0 && e.floor < int(g.fleet.size());
    body.airborne = planted ? 0.f : 1.f;
    body.floor = planted ? 0 : -1;
    body.fleet.clear();
    if (planted)
        body.fleet.push_back(g.fleet[e.floor]);

    const GLint pass = glGetUniformLocation(r.prog, "echoInk");
    glUniform1f(pass, fade);
    const bool following = r.following;
    const auto avatar = r.avatar;
    const float form = r.form;
    r.following = true;
    r.avatar = Avatar::Sova;
    r.form = 0;
    drawSuit(r, body);
    r.following = following;
    r.avatar = avatar;
    r.form = form;
    glUniform3fv(glGetUniformLocation(r.prog, "feet"), 1, glm::value_ptr(g.p));

    // Two-tone brush marks keep a paper edge against both sky and hull.
    // These are world-space strokes. The deck still hides the replay below.
    r.strip.clear();
    auto stroke = [&](vec3 a, vec3 b, float wa, float wb, float tone = 3.f) {
        vec3 axis = glm::cross(b - a, r.eye - a);
        const float span = glm::length(axis);
        if (span < .0001f)
            return;
        axis /= span;
        // Interpolate across the strip for a dark keyline without coincident faces.
        const Vertex lo{a - axis * wa, up, {tone, -5, -1}}, hi{a + axis * wa, up, {tone, -5, 1}};
        const Vertex endLo{b - axis * wb, up, {tone, -5, -1}}, endHi{b + axis * wb, up, {tone, -5, 1}};
        r.strip.insert(r.strip.end(), {lo, hi, endHi, lo, endHi, endLo});
    };
    const vec3 side = mat3(Y(e.yaw))[0];
    const float wing = planted ? 0.f : ease(e.wingPose);
    const float breeze = ease(e.speed / 11.f);
    const float width = clamp(.0026f * range, .021f, .061f);
    for (float s : {-1.f, 1.f}) {
        // Torn twin streamers leave the shoulder and catch the discarded path.
        const vec3 root = e.p + up * 1.27f + side * (s * (.18f + .5f * wing));
        const vec3 drift = -min(.14f, 2.4f / max(1.f, glm::length(e.velocity))) * e.velocity + up * (.12f * sinf(e.age * 8 + s));
        const vec3 bend = root + drift * .41f + side * (s * .09f);
        stroke(root, bend, width * breeze, .8f * width * breeze, 2);
        stroke(bend, root + drift, .8f * width * breeze, 0);
    }

    // The broken arcs coincide with the spring's collision cylinder. Lift
    // chevrons move only a few centimetres; after use the arcs peel apart.
    if (!e.stepped || e.stepFX > 0) {
        const float used = e.stepped ? 1 - sat(e.stepFX / .32f) : 0;
        const vec3 center = e.p + up * (Game::Echo::height + .34f * used);
        const float radius = Game::Echo::radius + .48f * used;
        const float line = width * (1 - used);
        const vec3 lateral = glm::cross(up, r.eye - center);
        const vec3 axis = glm::length(lateral) < .02f ? side : glm::normalize(lateral);
        for (float s : {-1.f, 1.f}) {
            const vec3 across = axis * s, along = glm::cross(up, across);
            auto arc = [&](float angle) {
                return center + radius * (across * cosf(angle) + along * sinf(angle));
            };
            for (int k = -6; k < 6; ++k)
                stroke(arc(.15f * k), arc(.15f * (k + 1)), line * (1 - abs(k) / 6.f),
                       line * (1 - abs(k + 1) / 6.f));
            if (!e.stepped) {
                const vec3 peak = center + across * (radius * .8f) + up * (.2f + .055f * sinf(e.age * 7));
                for (float dir : {-1.f, 1.f})
                    stroke(peak, peak + across * (dir * .126f) - up * .114f, line * 1.43f, line * .61f, 2);
            }
        }
    }
    if (!r.strip.empty()) {
        r.effects.upload(r.strip.data(), r.strip.size(), true);
        r.draw(r.effects, mat4(1));
    }

    if (e.flash > 0) {
        const float heat = sat(e.flash / .14f);
        const vec3 start = e.p + up * 1.3f;
        const float tip = clamp(.0017f * glm::distance(e.end, r.eye), .015f, .2f);
        r.strip.clear();
        stroke(start, e.end, width * 1.65f, tip * 1.28f, 2);
        // Paper glint travelling along the path makes its direction clear.
        stroke(glm::mix(start, e.end, sat(1.05f - heat)), glm::mix(start, e.end, sat(1.46f - heat)),
               width * 1.75f, tip * 1.25f);
        if (!r.strip.empty()) {
            glUniform1f(pass, fade * ease(heat * 1.6f));
            r.effects.upload(r.strip.data(), r.strip.size(), true);
            r.draw(r.effects, mat4(1));
        }
    }
    glUniform1f(pass, 0);
}
} // namespace
