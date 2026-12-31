// The standard turbine and rotor assembly carries an armoured chin, open
// side door and a gunner on the running board. +X faces out of the bay.
// Mirror this equipment as a unit for port vs starboard approaches.
struct GunshipArt : market::Sculpture {
    Mesh bay, helmet, cannon, barrels, lamps, gunner, interior, legs, officer, sidearm, flash;
    using Ink = market::Ink;
    static constexpr Ink ink{0}, light{3}, signal{2}, oxide{1.05f, .36f}, metal{.51f, .49f, 5},
        shell{2.94f, .52f, 5}, twill{2.25f, .42f, 4};
    GunshipArt() {
        cabin();
        flush(bay);
        crew();
        flush(gunner);
        cockpit();
        aviator();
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
    // With the player aboard, open windscreen bays look directly into the
    // level. The sliding door and pintle are on the side they climbed in on.
    void cockpit() {
        box({0, -.965f, 0}, {2.92f, .176f, 4.7f}, metal);
        box({0, 1.228f, 0}, {2.95f, .202f, 4.7f}, ink);
        box({0, 0, 2.284f}, {2.93f, 2.24f, .146f}, metal);
        for (float s : {-1.f, 1.f}) {
            float x = 1.41f * s;
            // Pitched A-pillars, sills, overhead grab rails and two hoops.
            vec3 c = {.912f * s, -.31f, -3.14f}, b = {.883f * s, .897f, -2.36f};
            rod(c, b, .116f, .088f, ink);
            rod(b, {x, 1.09f, -1.47f}, .093f, .122f, metal);
            rod(c, {x, -.4f, -1.47f}, .153f, .16f, metal);
            panel({x, -.84f, -1.46f}, {x, -.35f, -1.46f}, c, {.87f * s, -.84f, -3.14f}, ink);
            rod({x, -.49f, -1.49f}, {x, -.49f, 2.18f}, .121f, .121f, ink);
            rod({x, 1.03f, -1.49f}, {x, 1.03f, 2.18f}, .139f, .139f, metal);
            rod({1.12f * s, .946f, -1.18f}, {1.12f * s, .946f, 1.6f}, .035f, .035f, shell);
            for (float z : {-1.42f, 1.77f}) {
                rod({x, -.936f, z}, {x, .67f, z}, .132f, .121f, metal);
                rod({x, .67f, z}, {.98f * s, 1.085f, z}, .12f, .134f, metal);
                rod({1.287f * s, -.51f, z}, {1.287f * s, .644f, z}, .046f, .046f, shell);
                for (int i = 0; i < 4; i++) {
                    float y = i * .175f - .31f;
                    rod({1.287f * s, y, z}, {1.287f * s, y + .076f, z}, .049f, .049f, signal);
                }
            }
            box({x, -.69f, .28f}, {.145f, .39f, 3.54f}, metal);
            box({.76f * s, -.87f, .11f}, {.067f, .05f, 4.32f}, shell);
            for (int i = 0; i < 13; i++)
                box({.76f * s, -.842f, -1.92f + .32f * i}, {.054f, .01f, .174f}, ink);
            // Overhead utility lamps in armoured troughs.
            box({.656f * s, 1.09f, -.21f}, {.24f, .13f, 2.59f}, metal);
            for (int i = 0; i < 4; i++)
                box({.656f * s, 1.021f, -1.09f + .619f * i}, {.105f, .018f, .529f}, i == 0 ? signal : light);
            // Flight instruments below the windshield with contrasting needles.
            for (int i = 0; i < 3; i++) {
                vec3 p = {s * (.225f + .264f * i), -.204f, -2.72f};
                rod(p, p + vec3(0, 0, .033f), .117f, .114f, metal, 12);
                rod(p, p + vec3(0, 0, .043f), .097f, .097f, ink, 12);
                p.z += .049f;
                rod(p, p + vec3(.039f * (i - 1) * s, .065f, 0), .014f, .009f, light);
                rod(p, p + vec3(0, 0, .01f), .019f, .019f, signal);
            }
            // Seat bolsters and harness spool.
            rod({s * .249f, -.521f, -2.035f}, {s * .249f, .166f, -2.167f}, .095f, .075f, metal);
            box({s * .257f, -.432f, -1.824f}, {.083f, .097f, .465f}, shell);
        }
        box({0, -.49f, -2.969f}, {1.89f, .728f, .504f}, metal);
        rod({-.928f, -.095f, -2.732f}, {.928f, -.095f, -2.732f}, .062f, .062f, ink);
        rod({0, -.13f, -3.14f}, {0, .897f, -2.36f}, .038f, .04f, ink);
        rod({-.97f, .897f, -2.36f}, {.97f, .897f, -2.36f}, .107f, .104f, ink);
        panel({-1.44f, 1.145f, -2.22f}, {1.44f, 1.145f, -2.22f}, {.93f, .897f, -2.36f},
              {-.93f, .897f, -2.36f}, metal);
        for (float z : {-1.42f, 1.77f})
            rod({-1.11f, 1.079f, z}, {1.11f, 1.079f, z}, .091f, .091f, metal);
        box({0, -.716f, -1.873f}, {.49f, .31f, .487f}, ink);
        box({0, -.554f, -1.836f}, {.609f, .134f, .655f}, metal);
        // Pintle, locking fork and feed box remain after dismount.
        rod({1.23f, -.924f, -.24f}, {1.3f, -.12f, -.24f}, .083f, .055f, metal);
        rod({1.294f, -.295f, -.24f}, {1.308f, -.154f, -.24f}, .083f, .076f, signal);
        for (float z : {-.41f, -.07f})
            rod({1.305f, -.171f, -.24f}, {1.3f, .032f, z}, .057f, .032f, ink);
        box({1.235f, -.52f, .285f}, {.36f, .457f, .525f}, metal);
        box({1.231f, -.359f, .29f}, {.39f, .066f, .557f}, signal);
        flush(interior);
    }
    void aviator() {
        // The officer is twisting around in the seat. The hips stay put as
        // the upper body recoils and slumps over the armrest.
        for (float s : {-1.f, 1.f}) {
            vec3 knee = {s * .209f, -.389f, -2.204f};
            rod({s * .148f, -.419f, -1.791f}, knee, .132f, .121f, twill);
            rod(knee, {s * .215f, -.758f, -2.293f}, .11f, .079f, metal);
            oval({s * .207f, -.773f, -2.38f}, {.1f, .086f, .162f}, ink);
        }
        flush(legs);
        loft({0, 0, 0},
             {{-.495f, 0, 0},
              {-.436f, .234f, .168f},
              {-.295f, .192f, .174f},
              {-.032f, .281f, .199f},
              {.088f, .244f, .173f},
              {.147f, .112f, .118f}},
             metal);
        rod({0, .087f, 0}, {0, .322f, 0}, .133f, .126f, ink);
        for (float s : {-1.f, 1.f}) {
            oval({s * .265f, .012f, 0}, {.129f, .141f, .127f}, twill);
            rod({s * .185f, .074f, .112f}, {s * .081f, -.292f, .173f}, .043f, .039f, shell);
            box({s * .153f, -.069f, .169f}, {.109f, .074f, .069f}, signal);
        }
        box({0, -.275f, .184f}, {.202f, .097f, .052f}, ink);
        box({0, -.275f, .211f}, {.089f, .068f, .011f}, shell);
        // One arm braces, the other presents a short sidearm past the visor.
        rod({.266f, .034f, 0}, {.4f, -.242f, -.083f}, .115f, .081f, twill);
        rod({.4f, -.24f, -.083f}, {.287f, -.343f, .136f}, .085f, .059f, shell);
        oval({.282f, -.356f, .124f}, {.082f, .069f, .087f}, ink);
        rod({-.254f, .041f, 0}, {-.352f, -.011f, .246f}, .114f, .081f, twill);
        rod({-.352f, -.011f, .246f}, {-.218f, .116f, .48f}, .091f, .062f, shell);
        rod({-.254f, .086f, .416f}, {-.224f, .112f, .477f}, .079f, .069f, signal);
        oval({-.202f, .142f, .536f}, {.073f, .077f, .094f}, metal);
        for (int i = 0; i < 3; i++)
            rod({-.217f, .11f + .028f * i, .618f}, {-.16f, .11f + .028f * i, .597f}, .017f, .015f, ink);
        flush(officer);
        rod({0, -.154f, -.033f}, {0, 0, 0}, .032f, .047f, ink, 6);
        box({0, 0, .042f}, {.077f, .072f, .261f}, shell);
        box({0, .044f, .137f}, {.016f, .026f, .023f}, signal);
        rod({0, 0, .149f}, {0, 0, .191f}, .032f, .031f, metal, 10);
        rod({0, 0, .189f}, {0, 0, .194f}, .019f, .019f, ink, 10);
        flush(sidearm);
        for (int i = 0; i < 9; i++) {
            float a = i * market::tau / 9;
            vec3 d = {cosf(a), sinf(a), 0}, w = {-d.y * .042f, d.x * .042f, 0};
            tri(-w, w, d * (i % 2 ? .28f : .146f) + vec3(0, 0, .157f), signal);
            tri(-w, w, d * .101f + vec3(0, 0, .196f), light);
        }
        flush(flash);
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

void drawGunshipInterior(Renderer &r, const Enemy &e, const mat4 &base, float t) {
    auto &art = gunship();
    const mat4 kit = glm::scale(base, {e.side > 0 ? -1.f : 1.f, 1, 1});
    r.draw(art.interior, kit);
    if (!e.stolen) {
        mat4 mount = kit * T({1.3f, 0, -.24f}) * Y(1.91f) * X(.104f);
        r.draw(art.cannon, mount);
        r.draw(art.barrels, mount * Z(-e.volley * 34.f));
    }
    // Rolling the whole helicopter also rolls the rail and the horizon.
    // Keep the seat and boots locked while the pilot twists at the hips.
    r.draw(art.legs, base);
    const bool alive = e.pilot > 0;
    const float fall = alive ? 0 : e.fall;
    const float down = ease(fall / .53f);
    const float kick = alive ? sat(e.muzzle / .091f) : 0;
    const float flinch = sat(e.hit / .123f);
    mat4 body = base * T({0, -.414f, -1.768f}) * Z(.023f * sinf(t * 3.f) - .086f * flinch + down * 1.287f) *
                X(.187f + .012f * sinf(4.f * t) - kick * .073f + down * .45f) * T({0, .414f, 0});
    r.draw(art.officer, body);
    r.draw(art.helmet,
           body * T({0, .312f, .015f}) * X(-.226f + down * .711f) * Y(-1.571f + .025f * sinf(t * 4.2f)));
    // A loose sidearm spins away from the collapsing left arm, then bounces
    // on the deck. Work in aircraft space so it travels with the crash.
    mat4 pistol = body * T({-.2f, .215f, .516f}) * Y(.109f) * X(-.247f - .179f * kick);
    if (!alive) {
        float u = sat(fall / .453f), bounce = sat((fall - .453f) / .183f);
        vec3 p = {-.2f - .49f * u, .102f - .899f * u * u + .093f * sinf(bounce * 3.14159f),
                  -1.136f + .605f * u + .109f * bounce};
        pistol = base * T(p) * Y(.109f + u * 2.7f) * Z(u * 4.712f) * X(-.06f);
    }
    r.draw(art.sidearm, pistol);
    if (kick > 0)
        r.draw(art.flash, glm::scale(pistol * T({0, 0, .197f}) * Z(t * 19), vec3(sqrtf(kick))));
}

void drawGunship(Renderer &r, const Enemy &e, const mat4 &base, float t) {
    auto &art = gunship();
    const mat4 kit = glm::scale(base, {e.side > 0 ? -1.f : 1.f, 1, 1});
    r.rotorcraft(base, t);
    r.draw(art.bay, kit);
    if (e.stolen)
        return;
    r.draw(art.gunner, kit);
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
