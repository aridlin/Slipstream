// The cargo hold is the set's moving origin. Cut on the hand closing,
// the visor turn and the take-off step. Both cameras sample one performance.
namespace {
// Blender's evaluated deck action, including heel roll, poles and wrists.
// The same samples drive both the close-up and the wide camera.
struct Performance {
    vec3 node[20]{};
    explicit Performance(float t) {
        constexpr int stride = 20 * 3;
        static const auto frames = [] {
            std::array<int16_t, 771 * stride> raw;
            if (sovaMotion_end - sovaMotion != sizeof raw)
                throw std::runtime_error("Invalid deck performance");
            std::memcpy(raw.data(), sovaMotion, sizeof raw);
            return raw;
        }();
        float k = clamp(t * 60, 0.f, 769.999f);
        int start = int(k) * stride;
        for (int i = 0; i < 20; i++)
            for (int axis = 0; axis < 3; axis++) {
                int m = start + i * 3 + axis;
                node[i][axis] = std::lerp(float(frames[m]), float(frames[m + stride]), k - int(k)) * .001f;
            }
    }
};
struct Departure {
    Performance pose;
    float t, h, reach, latch, secure, fly, landing;
    vec3 root, chest, hips, prop;
    mat4 body;
    Craft ship;
    mat4 deck;
    explicit Departure(float seconds) : pose(seconds), t(seconds) {
        auto beat = [&](float a, float b) { return ease((t - a) / (b - a)); };
        h = t - 1.19f * beat(4.05f, 4.92f);
        reach = beat(2.94f, 3.825f);
        latch = beat(3.75f, 4.02f);
        secure = beat(4.10f, 5.47f);
        fly = sat((t - 9.25f) / 2.30f);
        landing = beat(11.52f, 11.715f) * (1 - beat(11.79f, 12.34f));
        root = pose.node[0];
        hips = pose.node[1];
        chest = pose.node[2];
        prop = pose.node[4];
        body = T(root) * Y(pose.node[5].x);
        ship.style = 5;
        ship.pose.rot =
            mat3(X(.032f * sinf(h * .73f)) * Z(.13f * sinf(.85f * h + .3f) * (1 - beat(7.f, 9.f))));
        ship.pose.p = wind * h;
        vec3 stand{-0.07f, -7.909f, 22.80f};
        float bank = (.12f * sinf(1.48f * h)) * (1 - ease(fly));
        deck = T(stand) * Z(bank) * T({0, 0, -4.85f});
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
            eye = {.69f + .22f * u, 1.63f - .155f * u, -1.32f + .29f * u};
            focus = at(glm::mix(vec3(-.06f, 1.49f, -.08f), prop, ease(u * 1.35f)));
            fov = 38;
            roll = .061f;
        } else if (t < 5.86f) {
            float u = (t - 4.18f) / 1.68f;
            eye = {-.447f - u * .34f, 1.43f + .104f * u, -1.26f + .60f * u};
            focus = at(glm::mix(prop, chest + vec3(0, .12f, 0), ease(u)));
            fov = 41;
            roll = .112f * sinf(6.28f * u);
        } else if (t < 7.24f) {
            // Stay clear of his silhouette as his gaze leads the pivot.
            float u = ease((t - 5.86f) / 1.38f);
            eye = root + vec3(-1.06f - u * .51f, 1.58f - .53f * u, -.67f + .44f * u);
            focus = at(chest + vec3(0, .15f - .12f * u, -.04f));
            fov = 38 + 21 * u;
        } else if (t < 7.88f) {
            float u = (t - 7.24f) / .64f;
            eye = root + vec3(-1.28f - .59f * u, .54f + .22f * u, 2.77f - .35f * u);
            focus = root + vec3(0, .92f, .12f);
            fov = 47;
            roll = .029f - .06f * u;
        } else if (t < 9.25f) {
            float u = (t - 7.88f) / 1.37f;
            // Keep the entire contact patch in view through toe-off.
            eye = root + vec3(-3.23f - .31f * u, .75f + .47f * u, .76f - 2.22f * u);
            focus = root + vec3(0, .902f + .105f * ease((u - .79f) / .21f), .41f);
            fov = 46 + 6 * ease(u);
            roll = -.025f + .045f * u;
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
            r.draw(props.casework, space * T({.211f, .035f, .399f}));
            for (int i = 0; i < 16; ++i) {
                float a = i * 2.39f, drift = fmodf(h * 1.73f + i * .91f, 9.3f);
                vec3 p{1.86f * sinf(a) + .21f * sinf(h * 4 + a), .33f + .48f * (1 + cosf(a + h * 2.5f)),
                       drift - 1.6f};
                r.draw(props.paper, space * T(p) * X(a + h * 6.1f) * Z(a + h * 4.74f));
            }
        }
        static Suit s;
        s.triangles.clear();
        s.dress(r);
        s.harness(hips, chest);
        auto beat = [&](float a, float b) { return ease((t - a) / (b - a)); };
        vec3 attitude = pose.node[5];
        mat3 look = mat3(Y(attitude.y) * X(attitude.z));
        vec3 head = pose.node[3];
        s.loft(bone(chest, head),
               {{0, .088f, .081f, web}, {glm::distance(chest, head), .083f, .081f, black}});
        s.helm({head, look * right, look * up, look * forward});
        float airborne = sinf(3.141593f * fly);
        for (float side : {-1.f, 1.f}) {
            const vec3 *p = pose.node + (side > 0 ? 13 : 6);
            vec3 sole = p[3] - p[2];
            float pitch = atan2f(sole.y, -sole.z);
            s.leg(p[0], p[2], side, pitch, up, 0, &p[1]);
            vec3 shoulder = p[4], elbow = p[5], wrist = p[6];
            float close = side > 0 ? reach * (1 - beat(5.52f, 6.12f)) : 0;
            s.sleeve(shoulder, elbow, wrist, side);
            vec3 dir = unit(wrist - elbow);
            // Knuckles face out, thumb up. Let the forearm orient the wrist.
            vec3 normal = unit(glm::mix(right * side, up, side < 0 ? landing : 0.f));
            vec3 x = unit(glm::cross(dir, normal));
            float curl = std::lerp(.68f - .54f * airborne - (side < 0 ? .58f * landing : 0.f),
                                    .085f + .78f * latch * (1 - beat(5.48f, 5.72f)), close);
            s.glove({wrist, x * side, glm::cross(x, dir), dir}, curl, .28f + .47f * airborne, side);
        }
        auto model = space * body;
        s.mesh.upload(s.triangles.data(), s.triangles.size(), true);
        r.draw(s.mesh, model);
        r.draw(props.fuel, model * T(prop) * Z(.065f * secure) * Y(.22f * secure));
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
