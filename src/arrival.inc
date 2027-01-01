// A swept twin-tail interceptor. Both wingtip wakes sample the same
// world-space path as the launch rail, including the pull-up and roll.
struct InterceptorArt : market::Sculpture {
    Mesh airframe, exhaust;
    using Ink = market::Ink;
    static constexpr Ink black{0}, chalk{3}, signal{2}, steel{.64f, .52f, 5}, body{2.83f, .64f, 5};
    InterceptorArt(bool dark = false) {
        const Ink body = dark ? Ink{.59f, .52f, 4} : InterceptorArt::body;
        const Ink steel = dark ? Ink{1.35f, .67f, 5} : InterceptorArt::steel;
        struct Ring {
            float z, x, y, up;
            Ink ink;
        };
        const Ring sections[] = {
            {-8.8f, .012f, .012f, 0, black}, {-6.1f, .58f, .52f, 0, steel},    {-5.8f, .63f, .56f, 0, signal},
            {-3.3f, .93f, .84f, .07f, body}, {-1.6f, 1.42f, .93f, .05f, body}, {1.8f, 1.94f, .81f, 0, steel},
            {4.9f, 1.76f, .52f, .04f, body}, {6.7f, .28f, .24f, 0, steel},     {7.4f, 0, 0, 0, black}};
        auto point = [](Ring q, int j) {
            float t = j * market::tau / 12;
            return vec3(q.x * cosf(t), q.up + q.y * sinf(t), q.z);
        };
        for (int i = 1; i < int(std::size(sections)); ++i)
            for (int j = 0; j < 12; ++j) {
                Ring a = sections[i - 1], b = sections[i];
                panel(point(a, j), point(a, j + 1), point(b, j + 1), point(b, j), b.ink);
            }
        oval({0, .69f, -3.18f}, {.71f, .82f, 2.18f}, black, 16);
        oval({0, .73f, -3.68f}, {.632f, .784f, 1.65f}, steel, 16);
        rod({0, 1.48f, -3.3f}, {0, 1.18f, -1.59f}, .062f, .175f, body);
        for (float s : {-1.f, 1.f}) {
            float x = s * .97f;
            rod({x, -.15f, -2.62f}, {x, -.15f, 4.52f}, .67f, .81f, steel, 12);
            rod({x, -.15f, -2.65f}, {x, -.15f, -2.62f}, .56f, .58f, black, 12);
            rod({x, -.15f, 4.52f}, {x, -.15f, 6.42f}, .81f, .65f, body, 12);
            rod({x, -.15f, 6.42f}, {x, -.15f, 6.87f}, .68f, .55f, black, 12);
            // Knife edges, raised mid-chord and a striped underside.
            auto leaf = [&](vec3 a, vec3 b, vec3 c, vec3 d, float h, Ink paint) {
                vec3 mid = .25f * (a + b + c + d);
                for (float u : {-h, h}) {
                    vec3 m = mid + vec3(0, u, 0);
                    tri(a, b, m, paint);
                    tri(b, c, m, paint);
                    tri(c, d, m, steel);
                    tri(d, a, m, paint);
                }
            };
            leaf({s * .8f, 0, -4}, {s * 6.9f, .05f, 3.04f}, {s * 6.9f, .05f, 4.2f}, {s * 1.1f, 0, 4.62f},
                 .32f, body);
            leaf({x, 0, 3.55f}, {s * 3.93f, -.21f, 6.1f}, {s * 3.67f, -.21f, 7.44f}, {x, 0, 6.55f}, .11f,
                 steel);
            rod({s * 6.9f, .05f, 2.65f}, {s * 6.9f, .05f, 4.31f}, .065f, .12f, signal);
            vec3 a(s * 1.4f, .22f, 2.68f), b(s * 2.35f, 2.86f, 5.48f), c(s * 2.44f, 2.73f, 7.11f),
                d(s * 1.52f, .22f, 6.25f);
            vec3 l = glm::mix(a, b, .8f), r = glm::mix(d, c, .8f);
            panel(a, l, r, d, steel);
            panel(l, b, c, r, signal);
            box({s * 3.1f, -.24f, 1.12f}, {.2f, .37f, 1.84f}, black);
            rod({s * .53f, 1.19f, -3.12f}, {s * .44f, 1.13f, -4.42f}, .045f, .017f, chalk);
        }
        flush(airframe);
        for (float x : {-.97f, .97f}) {
            rod({x, -.15f, 0}, {x, -.15f, 3.64f}, .47f, .017f, signal, 12);
            rod({x, -.15f, .01f}, {x, -.15f, 1.38f}, .49f, .31f, chalk, 12);
        }
        flush(exhaust);
    }
};
void drawInterceptor(Renderer &r, const Enemy &e, float t) {
    static InterceptorArt jet;
    float scale = interceptorScale(e);
    if (scale < .001f)
        return;
    mat4 base = glm::scale(interceptor(e), vec3(scale));
    r.draw(jet.airframe, base);
    r.draw(jet.exhaust, glm::scale(base * T({0, 0, 6.84f}), {1, 1, 1 + .2f * sinf(t * 63)}));
    for (float side : {-1.f, 1.f}) {
        glm::vec4 tip(side * 6.9f, .05f, 4.2f, 1);
        vec3 a(base * tip), prev(0);
        for (int j = 1; j <= 20; ++j) {
            float past = j * .028f;
            if (past > 2.64f - e.flyTime)
                break;
            vec3 b(interceptor(e, past) * tip);
            vec3 w = glm::cross(b - a, r.eye - a);
            w *= scale * .125f * (1.f - j * .05f) / max(.001f, glm::length(w));
            for (vec3 p : {a - prev, a + prev, b + w, a - prev, b + w, b - w})
                r.strip.push_back({p, {0, 1, 0}, {3, 3, 0}});
            a = b;
            prev = w;
        }
    }
}
