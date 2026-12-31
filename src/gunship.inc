// The standard turbine and rotor assembly carries an armoured chin, open
// side door and a gunner on the running board. +X faces out of the bay.
// Mirror this equipment as a unit for port vs starboard approaches.
struct GunshipArt : market::Sculpture {
    Mesh bay, helmet, cannon, barrels, lamps;
    using Ink = market::Ink;
    static constexpr Ink ink{0}, light{3}, signal{2}, oxide{1.05f, .36f}, metal{.51f, .49f, 5},
        shell{2.94f, .52f, 5}, twill{2.25f, .42f, 4};
    GunshipArt() {
        cabin();
        crew();
        flush(bay);
        // Two locking lights on the door brow illuminate before a burst.
        for (float z : {-.98f, .62f}) {
            rod({1.636f, .841f, z}, {1.691f, .841f, z}, .12f, .09f, signal, 12);
            oval({1.703f, .841f, z}, {.042f, .069f, .069f}, light);
        }
        flush(lamps);
        head();
        flush(helmet);
        weapon();
    }
    void cabin() {
        // Deep recess, chamfered tracks, threshold and two skirt braces.
        box({1.42f, -.015f, -.18f}, {.18f, 1.81f, 2.52f}, ink);
        for (float s : {-1.f, 1.f}) {
            float z = -.18f + 1.23f * s;
            box({1.52f, -.01f, z}, {.13f, 1.63f, .135f}, metal);
            rod({1.59f, -.75f, z}, {1.59f, .72f, z}, .041f, .041f, shell);
            for (float q : {-1.f, 1.f})
                rod({1.58f, .72f * q, z}, {1.58f, .915f * q, z - .18f * s}, .059f, .059f, metal);
            rod({1.31f, -1.67f, z}, {1.08f, -.69f, z}, .11f, .12f, ink);
            rod({1.31f, -1.67f, z}, {2.17f, -1.29f, z}, .075f, .075f, shell);
            rod({1.51f, -.73f, z}, {2.14f, -1.29f, z}, .064f, .064f, metal);
            for (int j = 0; j < 3; j++)
                box({1.59f, .18f * j + .04f, z}, {.097f, .101f, .116f}, signal);
        }
        box({1.36f, .91f, -.18f}, {.54f, .18f, 2.47f}, metal);
        box({1.63f, .89f, -.18f}, {.052f, .059f, 2.24f}, signal);
        box({1.45f, -.79f, -.18f}, {.62f, .25f, 2.41f}, metal);
        box({1.79f, -1.29f, -.18f}, {.89f, .127f, 2.57f}, ink);
        for (int i = 0; i < 11; ++i) {
            float z = -1.38f + .23f * i;
            panel({2.245f, -1.35f, z}, {2.245f, -1.35f, z + .115f}, {2.245f, -1.23f, z + .21f},
                  {2.245f, -1.23f, z + .095f}, signal);
        }
        // Forward-facing sensor blister under the cockpit.
        oval({0, -1.05f, -2.62f}, {.56f, .54f, .58f}, metal, 14);
        rod({0, -1.16f, -2.87f}, {0, -1.23f, -3.23f}, .39f, .35f, ink, 14);
        rod({0, -1.23f, -3.23f}, {0, -1.24f, -3.26f}, .245f, .215f, signal, 14);
        // Black cheek rails, flared outriggers and painted recognition bars.
        for (float s : {-1.f, 1.f}) {
            rod({s * .68f, -.62f, -3.41f}, {s * 1.35f, -.37f, -1.58f}, .13f, .23f, ink);
            rod({s * .76f, -.5f, -3.35f}, {s * 1.41f, -.21f, -1.64f}, .054f, .069f, shell);
            rod({s * .94f, .08f, 1.57f}, {s * 2.18f, -.18f, 1.87f}, .31f, .18f, metal, 6);
            rod({s * 2.04f, -.39f, 2.62f}, {s * 2.04f, -.39f, 1.11f}, .268f, .33f, ink, 12);
            for (float z : {1.23f, 2.24f})
                rod({s * 2.04f, -.39f, z}, {s * 2.04f, -.39f, z + .138f}, .343f, .34f, z > 2 ? signal : shell,
                    12);
            for (int j = 0; j < 6; ++j) {
                float a = j * market::tau / 6.f;
                vec3 p = {s * 2.04f + .182f * cosf(a), -.39f + .182f * sinf(a), 1.112f};
                rod(p, p - vec3(0, 0, .044f), .081f, .073f, oxide);
            }
        }
        // Tail-boom stripes remain legible on a distant silhouette.
        for (float z : {3.36f, 3.8f}) {
            float y = .52f + (z - 3.25f) * .1f, w = .664f - (z - 3.25f) * .08f;
            rod({0, y, z}, {0, y + .031f, z + .31f}, w, w - .026f, ink, 16);
            rod({0, y + .009f, z + .102f}, {0, y + .016f, z + .18f}, w + .009f, w + .006f, light, 16);
        }
        // Twin whip aerials and a long keel fairing hide the sling hook.
        for (float s : {-1.f, 1.f})
            rod({s * .37f, 1.29f, 1.45f}, {s * 1.1f, 1.62f, 3.54f}, .046f, .015f, ink);
        rod({0, -1.37f, 1.1f}, {0, -1.45f, -1.52f}, .36f, .44f, metal);
        rod({0, -1.71f, 0}, {0, -2.19f, 0}, .231f, .154f, ink);
    }
    void crew() {
        // Seated gunner, legs braced on either side of the pintle.
        for (float s : {-1.f, 1.f}) {
            float z = -.32f + s * .27f;
            vec3 knee = {1.94f, -.65f, z};
            rod({1.53f, -.55f, -.32f + s * .12f}, knee, .178f, .132f, twill);
            rod(knee, {1.9f, -1.16f, z}, .136f, .10f, twill);
            oval(knee + vec3(.09f, 0, 0), {.091f, .138f, .12f}, shell);
            rod({1.9f, -.938f, z}, {1.91f, -1.192f, z}, .121f, .104f, metal);
            rod({1.9f, -.983f, z}, {1.9f, -1.043f, z}, .128f, .128f, signal);
            oval({2.f, -1.137f, z}, {.184f, .098f, .11f}, metal);
            box({2, -1.192f, z}, {.38f, .072f, .225f}, ink);
        }
        loft({1.608f, 0, -.32f},
             {{-.63f, 0, 0},
              {-.51f, .2f, .256f},
              {-.29f, .162f, .228f},
              {.017f, .205f, .31f},
              {.171f, .191f, .309f},
              {.247f, .14f, .22f},
              {.269f, 0, 0}},
             twill);
        box({1.744f, -.085f, -.32f}, {.188f, .383f, .443f}, metal);
        rod({1.67f, .134f, -.32f}, {1.707f, .439f, -.32f}, .157f, .146f, ink);
        for (float s : {-1.f, 1.f}) {
            rod({1.703f, .213f, -.32f + .192f * s}, {1.834f, -.279f, -.32f + .105f * s}, .046f, .043f, shell);
            vec3 shoulder = {1.63f, .086f, -.32f + .286f * s}, elbow = {1.724f, -.212f, -.32f + .392f * s},
                 grip = {2.045f, -.141f, -.32f + .183f * s};
            rod(shoulder, elbow, .141f, .092f, twill);
            oval(shoulder, {.147f, .145f, .111f}, shell);
            rod(elbow, grip, .109f, .073f, shell);
            oval(elbow, {.091f, .108f, .096f}, metal);
            oval(grip, {.096f, .085f, .078f}, metal);
            rod(grip - vec3(0, .122f, 0), grip + vec3(0, .085f, 0), .035f, .035f, ink);
            rod(grip - vec3(0, .122f, 0), {2.17f, -.236f, -.32f}, .037f, .037f, metal);
        }
        rod({2.09f, -1.303f, -.32f}, {2.17f, -.19f, -.32f}, .068f, .088f, metal);
        // Flexible feed belt crosses the gunner's far thigh to a rear bin.
        box({1.77f, -.445f, .605f}, {.52f, .518f, .531f}, metal);
        for (int i = 0; i < 15; i++) {
            float u = i / 14.f;
            vec3 c = {2.207f + .145f * sinf(3.14f * u) - .206f * u, -.201f - .40f * sinf(2.87f * u),
                      -.2f + .824f * u};
            box(c, {.188f, .082f, .05f}, i % 3 ? shell : oxide);
        }
    }
    void head() {
        oval({0, 0, 0}, {.234f, .235f, .219f}, shell, 16);
        oval({.108f, -.006f, 0}, {.171f, .158f, .21f}, ink, 16);
        oval({.183f, .023f, 0}, {.108f, .072f, .172f}, signal, 12);
        oval({.261f, .046f, .033f}, {.031f, .015f, .094f}, light);
        oval({.185f, -.128f, 0}, {.107f, .096f, .132f}, oxide);
        for (float s : {-1.f, 1.f})
            rod({.257f, -.123f, s * .069f}, {.192f, -.11f, s * .144f}, .046f, .043f, shell);
        for (float s : {-1.f, 1.f}) {
            rod({0, -.023f, s * .154f}, {0, -.023f, s * .248f}, .123f, .113f, shell, 10);
            rod({0, -.023f, s * .248f}, {0, -.023f, s * .261f}, .081f, .069f, signal, 10);
        }
        rod({.15f, -.087f, .118f}, {.045f, -.011f, .24f}, .025f, .023f, ink);
        box({.038f, .219f, 0}, {.184f, .049f, .073f}, ink);
    }
    void weapon() {
        // Receiver and cradle stay fixed while six tubes and their collars spin.
        rod({0, 0, -.135f}, {0, 0, .315f}, .167f, .15f, metal, 12);
        box({0, .165f, .04f}, {.135f, .067f, .345f}, ink);
        box({0, .211f, .114f}, {.072f, .036f, .094f}, signal);
        rod({0, 0, .19f}, {0, 0, .26f}, .17f, .17f, signal, 12);
        flush(cannon);
        for (int i = 0; i < 6; i++) {
            float a = i * market::tau / 6;
            vec3 centre = {.089f * cosf(a), .089f * sinf(a), 0};
            rod(centre + vec3(0, 0, .296f), centre + vec3(0, 0, 1.361f), .039f, .034f, metal);
            rod(centre + vec3(0, 0, 1.36f), centre + vec3(0, 0, 1.396f), .039f, .036f, shell);
            rod(centre + vec3(0, 0, 1.394f), centre + vec3(0, 0, 1.404f), .027f, .026f, ink);
        }
        for (float z : {.329f, .748f, 1.212f}) {
            rod({0, 0, z}, {0, 0, z + .115f}, .142f, .142f, ink, 12);
            rod({0, 0, z + .02f}, {0, 0, z + .058f}, .145f, .145f, z < 1 ? metal : signal, 12);
        }
        flush(barrels);
    }
};
GunshipArt &gunship() {
    static GunshipArt art;
    return art;
}

void drawGunship(Renderer &r, const Enemy &e, const mat4 &base, float t) {
    auto &art = gunship();
    const mat4 kit = glm::scale(base, {e.side > 0 ? -1.f : 1.f, 1, 1});
    r.rotorcraft(base, t);
    r.draw(art.bay, kit);
    if (e.locked)
        r.draw(art.lamps, kit);
    const vec3 pivot = vec3(kit * glm::vec4(2.17f, -.19f, -.32f, 1));
    const vec3 target = e.shot + (e.locked || e.muzzle > 0 || e.volley > 0 ? vec3(0) : vec3(0, -.55f, -2.f));
    const vec3 delta = target - pivot;
    const float distance = glm::length(delta);
    const vec3 z = distance > .1f ? delta / distance : vec3(kit[0]);
    const vec3 x = glm::normalize(glm::cross(abs(z.y) < .99f ? vec3(0, 1, 0) : vec3(1, 0, 0), z));
    const vec3 y = glm::cross(z, x);
    const vec3 look = glm::transpose(mat3(kit)) * z;
    float turn = glm::clamp(-atan2f(look.z, look.x), -1.f, 1.f);
    r.draw(art.helmet, kit * T({1.692f, .458f, -.32f}) * Y(turn) * Z(look.y * .65f));
    float kick = sat(e.muzzle / .08f);
    mat4 gun = mat4(mat3(x, y, z));
    gun[3] = glm::vec4(pivot - z * (kick * .058f), 1);
    r.draw(art.cannon, gun);
    r.draw(art.barrels, gun * Z(-e.volley * 34.f));
    auto face = [&](vec3 a, vec3 b, vec3 c, float tone) {
        for (vec3 p : {a, b, c})
            r.strip.push_back({p, {0, 1, 0}, {tone, 3, 0}});
    };
    // Handful of hot chips flying off the near side of the hull on impact.
    if (e.hit > .01f) {
        float age = 1 - sat(e.hit / .12f);
        vec3 hit = pivot + vec3(kit[2]) * .63f;
        for (int i = 0; i < 9; i++) {
            float a = market::tau * i / 9;
            vec3 ray = x * cosf(a) + y * sinf(a), w = .058f * (x * sinf(a) - y * cosf(a));
            vec3 tail = hit + z * age + ray * age * (1.9f + .29f * (i % 3));
            face(tail - w, tail + w, tail + ray * (1 - age) * .79f, i % 2 ? 2 : 3);
        }
    }
    if (e.volley > 0) {
        // Spent brass tumbles backwards in the slipstream.
        for (int i = 0; i < 6; i++) {
            float u = fmodf((1.1f - e.volley) * 2.5f + i / 6.f, 1.f);
            vec3 c = pivot + mat3(kit) * vec3(.39f + u * .88f, -.18f - u * u * 2.7f, .28f + u * u * 5.7f);
            float a = u * 24.f + i;
            vec3 d = (x * cosf(a) + y * sinf(a)) * .086f, w = (y * cosf(a) - x * sinf(a)) * .032f;
            face(c - d - w, c + d + w, c + d - w, 2);
            face(c - d - w, c + d + w, c - d + w, 3);
        }
    }
    if (kick <= 0 || distance < 2.f)
        return;
    const vec3 muzzle = pivot + z * (1.402f - kick * .058f);
    float bloom = sqrtf(kick);
    for (int j = 0; j < 11; ++j) {
        float a = j * market::tau / 11.f + t * 26;
        vec3 spoke = x * cosf(a) + y * sinf(a), w = .076f * (y * cosf(a) - x * sinf(a));
        vec3 start = muzzle + .089f * spoke;
        face(start - w, start + w,
             muzzle + (spoke * (j % 2 ? .31f : .49f) + z * (j % 2 ? .67f : .32f)) * bloom, 2);
        face(start - w, start + w, muzzle + z * .81f * bloom, 3);
    }
    // A streak travels along the shot, then vanishes before the next round.
    vec3 travel = target - muzzle;
    vec3 w = glm::cross(z, r.eye - muzzle);
    w = glm::length(w) > .01f ? glm::normalize(w) : x;
    float head = sat((1 - kick) * 1.3f);
    vec3 a = muzzle + travel * max(0.f, head - .27f), b = muzzle + travel * head;
    if (glm::distance(b, r.eye) > .82f && glm::dot(r.eye - b, z) > -.35f) {
        face(a, b - .046f * w, b + .046f * w, 2);
        vec3 offset = (r.eye - b) * .007f;
        face(a + offset, b + offset - .016f * w, b + offset + .016f * w, 3);
    }
}
