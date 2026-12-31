// The cargo hold is the set's moving origin. Cut on the hand closing,
// the visor turn and the take-off step. Both cameras sample one performance.
namespace {
struct Departure {
    float t, h, reach, latch, secure, turn, run, phase, fly, landing, spring;
    vec3 root, chest, hips, prop;
    float heading;
    mat4 body;
    Craft ship;
    mat4 deck;
    explicit Departure(float seconds) : t(seconds) {
        auto beat = [&](float a, float b) { return ease((t - a) / (b - a)); };
        // The rotor, loose papers, and turbine blades rewind together as
        // the seal breaks. Sova's grip continues forward in his own time.
        h = t - 1.19f * beat(4.05f, 4.92f);
        reach = beat(2.93f, 3.83f);
        latch = beat(3.75f, 4.02f);
        secure = beat(4.21f, 5.51f);
        turn = beat(6.26f, 7.19f);
        run = beat(7.05f, 7.65f);
        float d = max(0.f, t - 7.05f);
        float distance = (d < .60f ? d * d / .12f : (d - .30f) * 10.f) * .58f;
        distance = min(11.02f, distance);
        phase = distance * (tau / 2.755f);
        fly = sat((t - 9.25f) / 2.30f);
        float impact = max(0.f, t - 11.55f);
        landing = beat(11.50f, 11.70f) * (1 - beat(11.76f, 12.58f));
        spring = beat(8.99f, 9.12f) * (1 - beat(9.12f, 9.29f));
        float scuff = run * (1 - ease(fly / .13f));
        float breath = .008f * sinf(t * 3.48f);
        float settle = .035f * sinf(impact * 19) * expf(-impact * 7);
        float load = .075f * reach - .055f * secure + .10f * beat(6.01f, 6.54f) * (1 - turn);
        hips = {.035f * sinf(phase) * scuff,
                .925f - load - .14f * spring - .353f * landing + .042f * scuff * cosf(2 * phase) + settle,
                .08f * landing};
        float tilt = .15f * (reach - secure) + .17f * scuff + .40f * landing + .11f * spring +
                     .135f * sinf(fly * 3.141593f);
        chest = hips + vec3(.025f * sinf(phase + .85f) * scuff, .472f + breath - .17f * tilt, -.036f - tilt);
        root = {-.07f, .091f, 1.08f + distance};
        root.y += fly * (11.7f - 19.7f * fly);
        root.z += 10.7f * fly;
        heading = -3.141593f * (turn - ease((fly - .16f) / .8f));
        body = T(root) * Y(heading);
        ship.style = 5;
        ship.pose.rot =
            mat3(X(.032f * sinf(h * .73f)) * Z(.13f * sinf(.85f * h + .3f) * (1 - beat(7.f, 9.f))));
        ship.pose.p = wind * h;
        vec3 stand{-0.07f, -7.909f, 22.80f};
        float bank = (.12f * sinf(1.48f * h)) * (1 - ease(fly));
        deck = T(stand) * Z(bank) * T({0, 0, -4.85f});
        vec3 fixed{.281f, 1.356f, -.41f};
        prop = glm::mix(fixed, chest + vec3(.113f, -.139f, -.175f), secure);
        prop.y += .243f * sinf(3.141593f * secure) +
                  .025f * sinf((t - 5.51f) * 21.f) * beat(5.48f, 5.6f) * (1 - beat(5.6f, 6.1f));
    }

    void camera(Renderer &r, mat4 &orientation, float &fov) const {
        vec3 eye{}, focus{};
        float roll = 0;
        auto at = [&](vec3 p) { return vec3(body * glm::vec4(p, 1)); };
        if (t < 2.45f) {
            float u = t / 2.45f;
            eye = {54.f - 31 * u, 19.f - 15 * u, -92 + 135 * u};
            focus = {0, 1.5f, -3 + u * 7};
            fov = 41 + 14 * sinf(u * 3.141593f);
            roll = -.075f + .12f * u;
        } else if (t < 4.18f) {
            float u = (t - 2.45f) / 1.73f;
            eye = {.43f - .39f * u, 1.50f - .12f * u, -.79f + .22f * u};
            focus = at(glm::mix(vec3(-.06f, 1.49f, -.08f), prop, ease(u * 1.35f)));
            fov = 38;
            roll = .061f;
        } else if (t < 5.86f) {
            float u = (t - 4.18f) / 1.68f;
            eye = {.05f + u * 1.29f, 1.34f + .19f * u, -.47f + .44f * u};
            focus = at(glm::mix(prop, chest + vec3(0, .12f, 0), ease(u)));
            fov = 41;
            roll = .112f * sinf(6.28f * u);
        } else if (t < 7.3f) {
            float u = (t - 5.86f) / 1.44f;
            eye = root + vec3(-.73f - u * .73f, .0f + 1.55f - .52f * u, -.85f + u * .98f);
            focus = at(chest + vec3(0, .21f - .13f * u, -.03f));
            fov = 31 + 26 * ease(u);
        } else if (t < 9.25f) {
            float u = (t - 7.3f) / 1.95f;
            eye = root + vec3(-1.22f - 1.6f * u, .32f + 1.21f * u * u, 2.83f - 5.01f * ease(u));
            focus = root + vec3(0, .925f, .27f);
            fov = 52 + 9 * u;
            roll = .11f * sinf(u * 4);
        } else if (t < 10.78f) {
            float u = (t - 9.25f) / 1.53f;
            eye = root + vec3(-7.3f - 6.7f * u, 2.1f + 1.6f * u, -.6f - 4.5f * u);
            focus = root + vec3(0, .32f - 2.f * u, 1.81f);
            fov = 51 + 13 * ease(u);
            roll = .10f - .19f * ease(u);
        } else {
            float u = ease((t - 10.78f) / 1.9f);
            eye = root + vec3(-3.44f + 2.42f * u, .58f + .81f * u - .22f * landing, -2.84f + 1.83f * u);
            focus = root + vec3(0, .98f + .38f * u - .57f * landing, 0);
            fov = 56 - 18 * u;
            roll = -.045f;
        }
        fov += max(0.f, 1.5f - r.w / float(r.h)) * 20.f;
        r.eye = ship.pose.world(eye);
        orientation = mat4(ship.pose.rot) * mat4(glm::transpose(mat3(glm::lookAt(eye, focus, up)))) *
                      Z(r.sky.smooth() ? 0 : roll);
    }
    void draw(Renderer &r) const {
        auto space = ship.pose.model();
        drawCarrier(r, ship, h);
        r.jet(3, space * deck, h, .1f, .08f, .84f);
        if (t < 9.f)
            for (float side : {1.f, -1.f}) {
                mat4 other = space * T({side * (42.f + 4.f * cosf(.86f * h)), 6 * sinf(.6f * h + side),
                                        -23.f + 3.1f * h});
                r.jet(side > 0 ? 1 : 2, other * Y(.024f * side) * Z(.22f * sinf(.85f * h)), h, .14f, .02f,
                      .75f);
            }
        if (t < 2.45f)
            return;
        // A pressure stand, three sealed rods and a safety pin. The
        // carrier follows the grip from the socket to the shoulder strap.
        struct Cradle : market::Sculpture {
            Mesh casework, fuel, paper;
            Cradle() {
                using namespace market;
                for (int i = 0; i < 2; ++i) {
                    float y = i * .52f;
                    box({0, y + .254f, 0}, {.82f, .50f, .54f}, hide);
                    for (float x : {-.354f, .354f}) {
                        box({x, y + .25f, 0}, {.061f, .51f, .565f}, brass);
                        for (float z : {-.29f, .29f})
                            box({x, y + .28f, z}, {.083f, .12f, .023f}, soot);
                    }
                    for (float h : {.03f, .46f})
                        box({0, y + h, 0}, {.84f, .03f, .56f}, soot);
                }
                rod({0, 1.04f, 0}, {0, 1.18f, 0}, .182f, .139f, soot, 16);
                rod({0, 1.16f, 0}, {0, 1.21f, 0}, .15f, .15f, cotton, 16);
                rod({0, 1.202f, 0}, {0, 1.229f, 0}, .148f, .145f, brass, 16);
                flush(casework);
                for (int i = 0; i < 3; i++) {
                    float a = i * tau / 3;
                    vec3 p{.037f * cosf(a), 0, .037f * sinf(a)};
                    rod(p - up * .113f, p + up * .115f, .028f, .028f, brass, 14);
                    rod(p + up * .068f, p + up * .084f, .029f, .029f, chalk, 14);
                    rod(p + up * .092f, p + up * .109f, .03f, .03f, soot, 14);
                }
                for (float s : {-1.f, 1.f}) {
                    rod(up * (s * .105f), up * (s * .137f), .075f, .072f, soot, 18);
                    rod(up * (s * .117f), up * (s * .125f), .076f, .076f, cotton, 18);
                    rod(up * (s * .136f), up * (s * .155f), .053f, .045f, brass, 16);
                }
                flush(fuel);
                box({}, {.154f, .002f, .11f}, chalk);
                box({.042f, 0, 0}, {.038f, .004f, .112f}, brass);
                flush(paper);
            }
        };
        static Cradle props;
        if (t < 9.5f) {
            drawBeacon(r, ship, h);
            r.draw(props.casework, space * T({.211f, .035f, .67f}));
            for (int i = 0; i < 16; ++i) {
                float a = i * 2.39f, drift = fmodf(h * 1.73f + i * .91f, 9.3f);
                vec3 p{1.86f * sinf(a) + .21f * sinf(h * 4 + a), .33f + .48f * (1 + cosf(a + h * 2.5f)),
                       drift - 1.6f};
                r.draw(props.paper, space * T(p) * X(a + h * 6.1f) * Z(a + h * 4.74f));
            }
        }
        static Suit s;
        s.triangles.clear();
        s.harness(hips, chest);
        auto beat = [&](float a, float b) { return ease((t - a) / (b - a)); };
        // Look first, let the shoulders follow, and keep the weight over
        // the front shoe until the back heel is off the floor.
        float glance = -1.24f * beat(5.68f, 6.08f) * (1 - turn);
        float tilt = -.36f * (reach - secure) - .20f * landing - .14f * sinf(fly * 3.141593f);
        mat3 look = mat3(Y(glance - .19f * (1 - turn)) * X(tilt) * Z(.059f * sinf(t * 3)));
        vec3 head = chest + vec3(0, .224f, -.062f);
        s.loft(bone(chest, head), {{0, .088f, .081f, web}, {.224f, .083f, .081f, black}});
        s.helm({head, look * right, look * up, look * forward});
        float airborne = sinf(3.141593f * fly);
        float moving = run * (1 - ease(fly / .17f)), stride = moving * (1 - spring * .37f);
        for (float side : {-1.f, 1.f}) {
            // During stance the ankle moves backwards at deck speed.
            // Swing is a separate cubic recovery arc with a lifted toe.
            float u = fmodf(phase / tau + (side > 0 ? .5f : 0.f), 1.f);
            float swing = sat((u - .29f) / .71f);
            float lift = sinf(3.141593f * swing);
            float z =
                u < .29f ? (u - .145f) * 2.755f : .3995f - .799f * ease(swing) + .21f * sinf(swing * tau);
            vec3 ankle{.133f * side, .093f + .309f * stride * lift, std::lerp(.107f * side, z, stride)};
            ankle += vec3(.11f * side * airborne, (.24f + .115f * side) * airborne,
                          (.23f - .302f * side) * airborne + .195f * side * landing);
            s.leg(hips + right * (.101f * side), ankle, side, -lift * .69f * stride - .59f * airborne, up);
            float beatArm = cosf(phase - .91f) * side * stride;
            vec3 shoulder = chest + vec3(.204f * side, 0, .043f * beatArm);
            vec3 wrist = shoulder + vec3(side * (.091f + .31f * airborne + .11f * landing),
                                         -.418f + .204f * beatArm + .353f * airborne,
                                         -.164f - .302f * beatArm + .11f * airborne - .124f * landing);
            wrist += vec3(.067f * side, -.16f, .079f) * landing;
            float close = 0;
            if (side > 0) {
                close = reach * (1 - beat(5.56f, 5.98f));
                vec3 taking = prop + vec3(.084f, .014f, .111f);
                taking.y += .107f * sinf(3.141593f * reach);
                wrist = glm::mix(wrist, taking, close);
            }
            vec3 elbow = bend(shoulder, wrist, .32f, .31f, {side * .58f, -1, .78f});
            s.sleeve(shoulder, elbow, wrist, side);
            vec3 dir = unit(glm::mix(unit(wrist - elbow), vec3(-.57f, 0, -.82f), close));
            vec3 normal = unit(glm::mix(vec3(0, 1, 0), vec3(.82f, 0, -.57f), close));
            vec3 x = unit(glm::cross(dir, normal));
            float curl = std::lerp(.68f - .54f * airborne, .1f + .88f * latch, close);
            s.glove({wrist, x * side, glm::cross(x, dir), dir}, curl, .28f + .47f * airborne, side);
        }
        auto model = space * body;
        s.mesh.upload(s.triangles.data(), s.triangles.size(), true);
        r.draw(s.mesh, model);
        r.draw(props.fuel, model * T(prop) * Z(.29f * secure) * Y(1.47f * secure));
        if (t > 3.97f && t < 5.56f) {
            // A seal fractures into flecks of ink, catches in midair and
            // flows back toward the moving cartridge in reverse order.
            float a = sat((t - 3.97f) / 1.59f);
            for (int i = 0; i < 37; ++i) {
                float angle = i * 2.399963f;
                float k = sat((a - (i % 8) * .009f) / .92f);
                float rise = 1 - powf(1 - sat(k / .45f), 3);
                float fade = (1 - ease((k - .47f) / .53f));
                float reach = (.22f + .195f * sinf(i * 34.7f) * .7f) * rise * fade;
                float radius = .069f + reach;
                vec3 p = prop + vec3(radius * sinf(angle + rise), .66f * reach * cosf(angle * 2.77f),
                                     radius * cosf(angle + rise));
                auto m = model * T(p) * Y(angle + rise) * Z(k * 5);
                r.draw(props.paper, glm::scale(m, vec3(.21f, .54f, .06f) * ease(k * 15) * fade));
            }
        }
    }
};
} // namespace
void prologueCamera(Renderer &r, mat4 &orientation, float &fov) {
    Departure(r.opening).camera(r, orientation, fov);
}
void prologueDraw(Renderer &r) {
    Departure(r.opening).draw(r);
}
