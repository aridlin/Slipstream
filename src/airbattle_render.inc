// Reuse the missile interceptor's silhouette, with distinct paper and
// charcoal liveries. Trails and shots use the same poses as the airframes.
void drawAirBattle(Renderer &r, const Game &g) {
    using namespace airbattle;
    if (!enabled(g))
        return;
    static InterceptorArt air[2]{{false}, {true}};
    auto ribbon = [&](vec3 a, vec3 b, float radius, float ink) {
        vec3 n = glm::cross(b - a, r.eye - a);
        n *= radius / max(.0001f, glm::length(n));
        for (auto v : {a - n, a + n, b + n, a - n, b + n, b - n})
            r.strip.push_back({v, {0, 1, 0}, {ink, 3, 0}});
    };
    for (int pass = 0; pass < int(g.sorties.size()); ++pass) {
        float age = g.sorties[pass];
        if (age <= 0 || age >= duration)
            continue;
        vec3 center = anchor(g, pass);
        float s = side(g, pass);
        // Keep old trails in world coordinates as the convoy advances.
        auto point = [&](int id, float t) {
            return center + (t - age) * wind + offset(pass, id, t, s);
        };
        auto pose = [&](int id, float t) {
            vec3 v = velocity(pass, id, t, s);
            mat4 m = T(point(id, t)) * Y(atan2f(-v.x, -v.z)) *
                     X(atan2f(v.y, glm::length(vec2(v.x, v.z)))) * Z(roll(pass, id, t, s));
            return glm::scale(m, vec3(airbattle::scale(pass, id, t)));
        };
        for (int id = 0; id < count(pass); ++id) {
            float a = airbattle::scale(pass, id, age);
            if (a < .002f || glm::distance(r.eye, point(id, age)) > 238.f)
                continue;
            mat4 base = pose(id, age);
            bool falling = destroyed(pass, id) && age >= strike(pass, id);
            auto &jet = air[id & 1];
            if (falling)
                glUniform1f(glGetUniformLocation(r.prog, "sheared"), -s);
            r.draw(jet.airframe, base);
            if (falling)
                glUniform1f(glGetUniformLocation(r.prog, "sheared"), 0);
            else
                r.draw(jet.exhaust, base * T({0, 0, 6.84f}));
            vec3 prev[2]{}, width[2]{};
            for (int j = 0; j <= 13; ++j) {
                float t = age - j * .041f;
                if (t <= 0)
                    break;
                mat4 past = j ? pose(id, t) : base;
                for (int edge = 0; edge < 2; ++edge) {
                    const bool torn = destroyed(pass, id) && t >= strike(pass, id);
                    float wing = torn ? .89f : 6.9f;
                    vec3 at = vec3(past * glm::vec4(edge ? wing : -wing, 0, 4.2f, 1));
                    if (j) {
                        auto b = prev[edge];
                        auto w = width[edge];
                        vec3 n = glm::cross(at - b, r.eye - b);
                        float k = j / 13.f;
                        float rad = torn ? .81f + .72f * k : .12f * a;
                        n *= rad * (1.f - k) / max(.001f, glm::length(n));
                        float ink = torn ? (j < 5 ? 2 : 0) : (id & 1) ? 2 : 3;
                        for (auto v : {b - w, b + w, at + n, b - w, at + n, at - n})
                            r.strip.push_back({v, {0, 1, 0}, {ink, 3, 0}});
                        width[edge] = n;
                    }
                    prev[edge] = at;
                }
            }
        }
        // Fire from the gun at shot time, not from its current position.
        // On the last crossing a trailing wingman clips the pursuer too.
        for (int victim : {0, 3}) {
            if (victim && pass != 4)
                break;
            int shooter = victim ? 2 : 1;
            float hitAt = strike(pass, victim);
            for (int k = 0; k < 5; ++k) {
                float end = hitAt - .054f * (4 - k);
                float start = end - fireLead;
                float u = (age - start) / fireLead;
                if (u < 0 || u >= 1.24f)
                    continue;
                vec3 gun = vec3(pose(shooter, start) * glm::vec4(0, -.38f, -5.3f, 1));
                vec3 target = point(victim, end) + vec3(0, k == 4 ? 0.f : k % 2 ? 2.4f : -2.7f, 0);
                if (!pass)
                    target.y += 4.9f;
                vec3 p = glm::mix(gun, target, min(u, 1.f));
                vec3 q = glm::mix(gun, target, max(u - .24f, 0.f));
                ribbon(p, q, .18f, victim ? 2 : 3);
                ribbon(p, glm::mix(p, q, .38f), .31f, victim ? 3 : 2);
            }
            float t = age - hitAt;
            if (pass && t > 0 && t < .93f) {
                for (int j = 0; j < 23; ++j) {
                    float angle = 2.39996f * j;
                    vec3 v(19.f * sinf(angle), 1.8f * (j - 10), 18.f * cosf(angle));
                    v += velocity(pass, victim, hitAt, s) * .68f;
                    auto shard = [&](float k) {
                        return point(victim, hitAt) + v * k - vec3(0, 12.f * k * k, 0);
                    };
                    ribbon(shard(t), shard(max(0.f, t - .078f)), .31f * (1.f - t), j % 3 ? 2 : 3);
                }
            }
        }
    }
}
