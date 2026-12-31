// Folded vanes are swept back along the arm. On deployment the basal
// feathers overlap the primaries. Their tips lag the wrist in the airflow.
void vane(vec3 root, vec3 tip, vec3 normal, float width, float sweep, int index, float flex) {
    vec3 along = unit(tip - root);
    vec3 across = unit(glm::cross(along, normal));
    vec3 face = unit(glm::cross(across, along));
    auto point = [&](float t, float s) {
        float bow = 4 * t * (1 - t);
        float chord = (.60f + .44f * sinf(t * 3.141593f)) * (1 - ease((t - .54f) / .46f));
        return glm::mix(root, tip, t) + across * width * (s * chord + sweep * bow) +
               face * (width * ((.21f - .21f * abs(s)) * chord + .12f * bow) + flex * t * t);
    };
    constexpr float span[]{0, .35f, .48f, .56f, .71f, .79f, .84f, .93f, 1};
    for (int k = 1; k < 9; k++) {
        float a = span[k - 1], b = span[k];
        vec3 col = (k == 3 || k == 6) ? (index % 3 == 0 ? tape : stripe)
                   : k == 8           ? black
                   : k == 7           ? flare
                   : k < 3            ? cloth
                                      : rubber;
        for (float s : {-1.f, 1.f}) {
            quad(point(a, 0), point(a, s), point(b, s), point(b, 0),
                 s > 0 ? col : vec3(col.x * .77f, col.y, col.z));
            quad(point(a, s), point(a, s * 1.065f), point(b, s * 1.065f), point(b, s), black);
        }
        if (k < 7)
            quad(point(a, -.048f), point(a, .048f), point(b, .048f), point(b, -.048f), k < 5 ? tape : stripe);
    }
}
void pinions(vec3 elbow, vec3 wrist, float side, float open, float form, float time, bool title) {
    vec3 along = unit(wrist - elbow);
    vec3 out = unit(right * side + .14f * up - along * (side * along.x));
    vec3 normal = unit(glm::cross(out, along) * side, up);
    if (normal.y < 0)
        normal = -normal;
    vec3 outer = unit(out + .25f * normal);
    vec3 axis = title ? unit(vec3(side * .82f, .16f, .56f)) : unit(vec3(side, .23f, .25f));
    for (int j = 0; j < 8; j++) {
        float a = j / 7.f;
        float extend = ease((form - .18f * a) / .82f);
        if (extend < .005f)
            continue;
        vec3 base = glm::mix(wrist, elbow, .07f + a * .91f) + outer * .045f + normal * (.023f - .012f * a);
        vec3 sweep = title ? unit(axis + vec3(-side * .65f * a, -a * .95f, .48f * a))
                           : unit(axis + vec3(-side * .28f * a, -.67f * a, .54f * a));
        vec3 fold = unit(-along + out * (.64f - .35f * a) + normal * (.26f - .26f * a));
        vec3 dir = unit(glm::mix(fold, sweep, open));
        float length = std::lerp(.204f - .088f * a, (title ? .78f : .56f) * (1 - .52f * a), open);
        vec3 end = base + dir * length * extend;
        vane(base, end, title ? forward : normal, (.029f + .045f * open) * extend, side * .35f, j,
             sinf(time * 15.f - j * .63f) * .018f * open * extend);
    }
    // Raised overlapping scales wrap the leading edge and glove cuff.
    for (int j = 0; j < 5; j++) {
        float a = .12f + .153f * j;
        vec3 base = glm::mix(wrist, elbow, a) + normal * (.046f + a * .022f);
        vec3 tip = base + unit(outer * .68f - along) * form * (.139f + .04f * a);
        vane(base, tip, normal, .038f * form, .21f * side, j, 0);
    }
}
void falconHand(Frame hand, float form, bool closed) {
    if (form < .01f)
        return;
    for (int j = -1; j <= 1; j++) {
        float x = j * .028f;
        Frame cap = hand.shifted(x, .032f, .009f - .01f * abs(j));
        loft<8>(cap, {{0, .011f, .003f, black},
                      {.018f, .019f, .017f * form, web},
                      {.046f, .017f, .018f * form, j == 0 ? tape : flare},
                      {.063f, .016f, .015f * form, black},
                      {.083f, .012f, .008f * form, stripe},
                      {.094f, 0, 0, black}});
    }
    if (!closed) {
        for (int j = 0; j < 4; j++) {
            float s = (j - 1.5f) * .028f;
            Frame claw = hand.shifted(s, .013f, .106f - .005f * abs(j - 1));
            loft<8>(claw, {{-.023f, .011f, .012f, rubber},
                           {.005f, .016f, .014f, black},
                           {.022f * form, .014f, .012f, tape, .002f},
                           {.058f * form, .011f, .009f, web, .003f},
                           {.081f * form, .008f, .009f, black, -.005f},
                           {.102f * form, 0, 0, black, -.027f}});
        }
    }
}
void breastplate(vec3 hips, vec3 chest, float form) {
    Frame body = bone(hips, chest);
    body.y = -body.y;
    float size = glm::distance(hips, chest);
    for (float side : {-1.f, 1.f}) {
        for (int k = 0; k < 4; k++) {
            float z = size * (.87f - .113f * k);
            vec3 tip = body.at(.009f * side, .17f * form, z - .093f);
            vec3 root = body.at((.221f - .015f * k) * side, .094f * form, z + .018f);
            vane(root, tip, body.y, .047f * form, -.21f * side, k, 0);
        }
    }
}
// The title pose uses the same articulated suit as the first-person model.
void falconPose(float t) {
    float flap = sinf(t * 2.35f), sway = cosf(t * 1.28f);
    vec3 hips{0, .84f, .07f}, chest{.032f, 1.30f + flap * .018f, -.137f};
    harness(hips, chest);
    breastplate(hips, chest, 1);
    mat3 head = mat3(Y(.18f + .13f * sway) * X(-.11f + .045f * flap));
    vec3 centre = chest + vec3(0, .202f, -.135f);
    loft(bone(chest, centre),
         {{-.012f, .109f, .093f, black}, {.085f, .096f, .089f, tape}, {.174f, .086f, .09f, web}});
    helm({centre, head * right, head * up, head * forward});
    for (float s : {-1.f, 1.f}) {
        bool lead = s > 0;
        vec3 ankle = lead ? vec3(.196f, .309f, -.356f) : vec3(-.212f, .05f, .52f);
        ankle.y += s * .019f * flap;
        talonLeg(hips + right * s * .105f, ankle, s, lead ? -.37f : -1.02f, up, 1);
        vec3 shoulder = chest + vec3(s * .207f, -.018f, s * -.045f);
        vec3 wrist = shoulder + vec3(s * .481f, (lead ? -.20f : .144f) + .037f * flap, lead ? -.28f : .19f);
        vec3 elbow = bend(shoulder, wrist, .337f, .301f, -up + right * .45f * s - forward * .41f);
        sleeve(shoulder, elbow, wrist, s);
        pinions(elbow, wrist, s, .96f + .04f * flap, 1, t, true);
        vec3 d = unit(wrist - elbow + vec3(0, -.14f, -.345f));
        vec3 x = unit(glm::cross(d, up));
        Frame h{wrist, x * s, glm::cross(x, d), d};
        glove(h, .25f, .76f, s);
        falconHand(h, 1, false);
        for (int k = 0; k < 4; k++) {
            float u = k * .33f;
            vec3 root = chest + vec3(s * .175f, -.042f, .087f);
            vec3 tip = root + vec3(s * (.29f + .14f * u), -.13f + .21f * u, .73f - .38f * u);
            vane(root, tip, up, .072f, s * .41f, k, .024f * flap);
        }
    }
}
