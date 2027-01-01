        // Emissive wing lamps and searchlight cones are depth-tested with
        // the convoy. The storm and front use the simulation's hazard clock.
        auto lamp = [&](vec3 origin, float size, float tone) {
            vec3 u = vec3(camera[0]) * size, v = vec3(camera[1]) * size;
            quad(strip, origin - u, origin + v, origin + u, origin - v, tone, -2);
        };
        if (partner && g.linked && g.peerLive) {
            for (bool incoming : {false, true}) {
                auto &team = g.team;
                float age = incoming ? team.receiveFX : team.sendFX;
                if (age <= 0)
                    continue;
                int kind = incoming ? team.incoming : team.kind;
                vec3 a = g.p + vec3(camera[0]) * .28f + vec3(0, 1.21f, 0) - vec3(camera[2]) * .63f;
                vec3 b = partner->p + vec3(0, 1.18f, 0);
                if (incoming)
                    std::swap(a, b);
                if (kind == Game::Team::Hand || kind == Game::Team::Hook) {
                    vec3 mid = .5f * (a + b) - vec3(0, .19f, 0);
                    ribbon(a, mid, .037f, 2);
                    ribbon(mid, b, .04f, 2);
                    lamp(mid, .075f, 3);
                } else {
                    float u = sat(1 - age / .45f);
                    vec3 pos = glm::mix(a, b, u) + vec3(0, 1.7f * sinf(3.14159f * u), 0);
                    vec3 barrel =
                        vec3(camera[0]) * .32f * cosf(u * 6.28f) + vec3(0, .32f * sinf(u * 6.28f), 0);
                    vec3 handle = glm::cross(barrel, vec3(camera[2]));
                    if (kind == Game::Team::Gun) {
                        ribbon(pos - barrel, pos + barrel, .125f, 0);
                        ribbon(pos - barrel * .4f, pos - barrel * .4f + handle * .74f, .088f, 1);
                        ribbon(pos, pos + barrel, .069f, 2);
                    } else
                        quad(strip, pos - barrel * .62f, pos + handle * .46f, pos + barrel * .62f,
                             pos - handle * .46f, 2);
                    lamp(pos, .086f, 3);
                }
            }
        }
        for (auto &d : g.fleet) {
            if (d.wreck >= 0 || abs(d.pose.p.z - eye.z) > 210)
                continue;
            if (d.supply) {
                for (float s : {-1.f, 1.f}) {
                    vec3 a = d.pose.world({s * 6.6f, .44f, .86f});
                    vec3 u = d.pose.rot * vec3(2.22f, 0, 0), v = d.pose.rot * vec3(0, 0, 2.22f);
                    for (int j = 0; j < 2; ++j) {
                        quad(strip, a - u - v * .31f, a - u + v * .31f, a + u + v * .31f, a + u - v * .31f,
                             2);
                        std::swap(u, v);
                    }
                }
            }
            bool night = g.weather == Weather::Night;
            if (night) {
                float span = d.compact() ? 2.45f : 13.93f;
                float z = d.compact() ? 2.2f : d.style == 3 ? 9.18f : 3.2f;
                for (float s : {-1.f, 1.f}) {
                    vec3 at = d.pose.world({span * s, d.compact() ? .16f : -.52f, z});
                    lamp(at, .22f, s < 0 ? 2 : 0);
                    if (sinf(t * 5 + d.phase) > .84f)
                        lamp(at, .11f, 3);
                }
                lamp(d.pose.world({0, d.compact() ? .14f : 3.98f, d.compact() ? 2.45f : 12.9f}), .135f, 3);
            }
            if (d.heli()) {
                // Short rising threads follow the lift band around the sling.
                for (int j = 0; j < 16; ++j) {
                    float a = j * .3926991f + t * 1.6f;
                    float h = fmodf(t * 9 + j * 2.35f, 11.f) - 3;
                    vec3 a0(6.6f * cosf(a), h, 6.6f * sinf(a));
                    vec3 a1(6.6f * cosf(a + .22f), h + 1.24f, 6.6f * sinf(a + .22f));
                    ribbon(d.pose.world(a0), d.pose.world(a1), .033f, 3);
                }
            } else if (d.finned() || d.style == 3) {
                for (float x : {-5.28f, 5.28f}) {
                    for (int j = 0; j < 5; ++j) {
                        float u = fmodf(t * 1.6f + .2f * j, 1.f);
                        vec3 at(x + .52f * sinf(j * 3.71f), -2.64f + .39f * cosf(j * 4.f), 4 + 14 * u);
                        ribbon(d.pose.world(at), d.pose.world(at + vec3(0, 0, 2.4f)), .12f * (1 - u), 2);
                    }
                }
            }
        }
        const float origin = g.originZ(), skyTime = g.weatherClock();
        if (g.weather == Weather::Storm) {
            for (int j = 0; j < 260; ++j) {
                float a = j * 2.399963f, r = 4 + fmodf(j * 14.23f, 26.f);
                vec3 v = eye + vec3(r * cosf(a), fmodf(j * 19.12f + 36 * skyTime, 45.f) - 22,
                                    9 - fmodf(j * 47.93f + origin - eye.z, 57.f));
                ribbon(v, v + vec3(.034f * g.gust(), -1.25f, 2.7f), .012f, 3);
            }
            if (g.lightning() > .16f) {
                float bolt = floorf((skyTime + (g.seed % 31) * .1f) / 6.87f);
                vec3 top(eye.x + 138 * sinf(31 * bolt + .83f), eye.y + 195, eye.z - 290);
                vec3 prev = top;
                for (int j = 1; j <= 23; ++j) {
                    vec3 at = top + vec3(12 * sinf(12.2f * j + bolt) + 7 * cosf(j * 7.7f), -10 * j,
                                         5 * cosf(j * 41.f));
                    ribbon(prev, at, 1.58f * g.lightning(), 3);
                    if (j % 6 == 1)
                        ribbon(at, at + vec3(24, -32, 7), .76f * g.lightning(), 3);
                    prev = at;
                }
            }
        }
        if (g.weather == Weather::Night) {
            for (int j = -1; j < 6; ++j) {
                float z = 87 * (floorf((eye.z - origin) / 87) - j);
                float s = cosf(z * .0361f) > 0 ? 1.f : -1.f;
                vec3 a(48 * s, -58, z + origin);
                vec3 b =
                    a + vec3(-s * (49 + 42 * sinf(skyTime * .97f + z)), 96, 27 * cosf(skyTime * 1.2f + z));
                vec3 u = glm::normalize(glm::cross(b - a, eye - a)) * 8.f;
                quad(strip, a - u * .033f, a + u * .033f, b + u, b - u, 3, -4);
                lamp(a, .86f, 3);
            }
        }
        if (g.weather == Weather::Valley) {
            // Fixed world Z keeps the rock faces sweeping past the runner.
            // Contour the gorge to the route with room for both fork lanes.
            std::array<vec3, 23> row{};
            for (int k = -15; k <= 62; ++k) {
                float z = origin + 6 * (floorf((eye.z - origin) / 6) - k);
                float x = g.corridor(z).x;
                vec3 a{}, left{};
                for (int j = 0; j < int(row.size()); ++j) {
                    float u = j - 11.f;
                    float at = x + u * (4.1f + .022f * u * u);
                    vec3 v(at, g.terrain(at, z), z);
                    if (j && k > -15) {
                        vec3 n = glm::normalize(glm::cross(v - left, a - left));
                        float shade = 1.09f + .89f * glm::dot(n, vec3(-.72f, .55f, .39f));
                        float stratum = .2f * sinf(floorf(v.y * .9f) + floorf((v.z - origin) * .095f));
                        if (abs(u) > 7 && v.y > g.corridor(z).y + 23)
                            shade += .92f;
                        quad(strip, a, row[j], v, left, shade + stratum, -3);
                    }
                    left = v;
                    a = row[j];
                    row[j] = v;
                }
            }
        }
        if (g.weather == Weather::Front) {
            const float ground = g.battlefield();
            auto runway = [&](vec3 at, float width, float depth, float tone) {
                vec3 u(width, 0, 0), v(0, 0, depth);
                quad(strip, at - u - v, at + u - v, at + u + v, at - u + v, tone, -5);
            };
            auto block = [&](vec3 at, float w, float h, float d, float tone) {
                vec3 u(w, 0, 0), v(0, h, 0), z(0, 0, d);
                for (float s : {-1.f, 1.f}) {
                    vec3 a = at + s * z, b = at + s * u;
                    quad(strip, a - u, a + u, a + u + v, a - u + v, tone + .21f, -5);
                    quad(strip, b - z, b + z, b + z + v, b - z + v, tone - s * .12f, -5);
                }
                runway(at + v, w, d, tone + .67f);
            };
            runway(vec3(eye.x, ground, eye.z), 408, 408, .73f);
            for (int k = -9; k <= 9; ++k) {
                float z = 46 * (floorf((eye.z - origin) / 46) - k);
                vec3 hub(0, ground, z + origin);
                runway(hub + vec3(0, .08f, 0), 340, 2.4f, .42f);
                runway(hub + vec3(0, .17f, 0), 9.5f, 23, .18f);
                for (int m = -2; m <= 2; ++m)
                    runway(hub + vec3(0, .22f, m * 9.2f), .2f, 2.3f, 1.9f);
                for (float s : {-1.f, 1.f}) {
                    runway(hub + vec3(8.7f * s, .24f, 0), .13f, 23, 1.9f);
                    runway(hub + vec3(33 * s, .13f, 0), 3.6f, 23, .28f);
                    vec3 base = hub + vec3(s * 55, 0, 11);
                    for (int j = 0; j < 7; ++j) {
                        float a = z * .21f + 15.36f * j + 1.93f * s;
                        vec3 at = base + vec3(s * (j * 22 + 3 * cosf(a)), 0, 3.8f * sinf(a));
                        if (glm::distance(eye, at) > 355)
                            continue;
                        float h = 6.7f + 3.3f * sinf(.61f * a) + j * (1.f + sinf(a));
                        float w = 7.6f + 1.7f * cosf(.28f * a);
                        if (g.shellLeft > 0 && glm::distance(at, g.battery) < 16)
                            continue;
                        block(at, w, h, 7.2f, .29f + .19f * cosf(a));
                        if (j < 3 || h > 10) {
                            block(at + vec3(2, h, 1), 2, 1.35f, 4, .31f);
                            block(at + vec3(-4, h, 4), .84f, 1.1f, 1.29f, .19f);
                        }
                        if (sinf(a * 2.9f) < .18f) {
                            block(at + vec3(0, 0, -20), w * .85f, h * .63f, 6, .45f);
                        } else if (j < 5 && sinf(a * 5.31f) > .65f && abs(z + origin - eye.z) < 245) {
                            // Successive angular curls shear downwind from a burning roof.
                            vec3 fire = at + vec3(-2, h + .2f, -1);
                            for (int m = 0; m < 8; ++m) {
                                float p = fmodf(skyTime * .21f + m * .125f + abs(a), 1.f);
                                float sway = 1.6f * sinf(15 * p + a);
                                vec3 here = fire + vec3(p * p * 18 + sway, p * (24 + 9 * cosf(a)),
                                                        2 * cosf(p * 13 + a));
                                float size = (2.25f + 5 * p + .44f * sway) * min(1.f, 6 * (1 - p));
                                vec3 u = vec3(camera[0]) * size, v = vec3(camera[1]) * size;
                                float shade = .04f + .67f * p + .1f * sway;
                                quad(strip, here - u - v * .4f, here + v - u * .38f, here + u + v * .49f,
                                     here + u * .44f - v, shade, -5);
                                quad(strip, here - u * .84f + v * .65f, here + v * .86f + u * .44f,
                                     here + u * .92f - v * .54f, here - u * .46f - v * .86f, shade, -5);
                            }
                            lamp(fire + vec3(0, 1, 1), 1.3f + .64f * sinf(skyTime * 18 + a), 2);
                        }
                    }
                    if (abs(z + origin - eye.z) > 190)
                        continue;
                    float phase = fmodf(skyTime * .74f + abs(z) * .013f + s * .17f + 1, 1.f);
                    vec3 ray(-s * 40, 65, -40);
                    ribbon(base + phase * ray, base + (phase + .095f) * ray, .14f, 2);
                }
            }
            if (g.shellLeft > 0) {
                float u = 1 - g.shellLeft / 1.48f;
                auto shell = [&](float v) {
                    return glm::mix(g.battery, g.impact, v) + vec3(0, 12 * sinf(v * 3.14159f), 0);
                };
                ribbon(shell(max(0.f, u - .16f)), shell(u), .28f, 2);
                lamp(shell(u), .44f, 3);
                auto arc = [&](int j) {
                    float a = j * .19635f;
                    return g.impact + vec3(4.65f * cosf(a), 0, 4.65f * sinf(a));
                };
                for (int j = 0; j < 32; ++j)
                    ribbon(arc(j), arc(j + 1), .11f, j / 32.f < u ? 2 : 3);
                block(g.battery - vec3(0, 5, 0), 4.8f, 2.35f, 4.2f, .16f);
                block(g.battery - vec3(0, 2.65f, 0), 2.6f, 2.15f, 2.65f, .34f);
                for (float x : {-1.f, 1.f}) {
                    vec3 foot = g.battery + vec3(x * .6f, -.7f, 0);
                    ribbon(foot, foot + glm::normalize(g.impact - g.battery) * 6.f, .57f, 0);
                    ribbon(foot + vec3(-3, -.6f, 0), foot + vec3(3, -.6f, 0), 1.83f, 1);
                }
            }
        }
