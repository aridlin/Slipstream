// Twin-boom marksman, twin ducted capstan and flying fence. The
// three contact shapes stay legible in silhouette without the target HUD.
struct RaidArt : market::Sculpture {
    Mesh body[3], hub, lens;
    RaidArt() {
        using namespace market;
        Ink paint(2), trim(2.84f, .77f, 5), grey(.94f, .7f, 5);
        // Long, forked barrel and elevated tail surfaces.
        oval({}, {.65f, .43f, 1.71f}, trim);
        rod({0, 0, -1}, {0, 0, -3.3f}, .23f, .16f, soot);
        rod({0, 0, -3}, {0, 0, -3.2f}, .2f, .2f, paint);
        for (float s : {-1.f, 1.f}) {
            panel({0, 0, -1}, {s * 3.72f, .42f, 1}, {s * 3.5f, .39f, 1.57f}, {0, 0, .4f}, grey);
            rod({s * 1.27f, 0, -.8f}, {s * 1.27f, .3f, 2.77f}, .31f, .1f, trim);
            panel({s * 1.26f, .26f, 1.5f}, {s * 1.6f, 1.13f, 2.66f}, {s * 1.63f, 1.2f, 3.01f},
                  {s * 1.26f, .3f, 2.77f}, paint);
            rod({s * 1.27f, .3f, 2.75f}, {0, .3f, 2.75f}, .13f, .08f, soot);
        }
        flush(body[0]);
        // Suspended cable drum, fairlead and visibly open fan shrouds.
        rod({-.68f, 0, 0}, {.68f, 0, 0}, .49f, .49f, soot);
        for (int i = -4; i <= 4; ++i)
            rod({i * .124f, 0, 0}, {i * .124f + .07f, 0, 0}, .51f, .51f, grey, 12);
        for (float s : {-1.f, 1.f}) {
            rod({s * .64f, 0, 0}, {s * .76f, 0, 0}, .67f, .67f, paint, 14);
            rod({s * .42f, .34f, 0}, {s * 1.77f, .56f, 0}, .17f, .12f, trim);
            auto ring = [&](int i) {
                float a = tau * i / 18;
                return vec3(s * 1.77f + cosf(a) * .94f, .56f, sinf(a) * .94f);
            };
            for (int i = 0; i < 18; ++i)
                rod(ring(i), ring(i + 1), .115f, .115f, i % 6 ? trim : soot);
        }
        flush(body[1]);
        // High-aspect sickle blade with black-and-signal warning bars.
        for (float s : {-1.f, 1.f}) {
            for (int i = 0; i < 10; ++i) {
                auto bow = [&](int j) { return vec3(s * j * .505f, 0, j * j * .009f); };
                vec3 a = bow(i), b = bow(i + 1);
                rod(a, b, .12f, .12f, i % 2 ? paint : soot);
                panel(a, b, b + vec3(0, 0, .51f), a + vec3(0, 0, .51f), trim);
            }
            oval({s * 3.88f, 0, .65f}, {.43f, .38f, 1.22f}, grey);
            rod({s * 3.88f, 0, -.56f}, {s * 3.88f, 0, -.32f}, .24f, .37f, paint);
            panel({s * 4, 0, .73f}, {s * 4.6f, 1.14f, 1.16f}, {s * 4.67f, 1.2f, 1.52f}, {s * 4, 0, 1.52f},
                  soot);
        }
        oval({0, 0, .25f}, {.58f, .36f, 1.16f}, soot);
        flush(body[2]);
        rod({0, -.15f, 0}, {0, .15f, 0}, .17f, .14f, soot);
        for (int j = 0; j < 4; ++j) {
            float a = j * tau / 4;
            vec3 d(cosf(a), 0, sinf(a)), n(-d.z, 0, d.x);
            panel({}, .82f * d, .77f * d + .17f * n, .1f * d + .12f * n, paint);
        }
        flush(hub);
        oval({}, {.25f, .25f, .25f}, paint);
        flush(lens);
    }
};
void drawRaid(Renderer &r, const Enemy &e, const mat4 &base, float t) {
    static RaidArt art;
    r.draw(art.body[e.kind - Harrier], base);
    if (e.kind == Winch)
        for (float s : {-1.f, 1.f})
            r.draw(art.hub, base * T({s * 1.77f, .56f, 0}) * Y(s * t * 64));
    if (e.hit > 0 || e.locked)
        r.draw(art.lens, base * T({0, 0, e.kind == Harrier ? -3.31f : -.91f}));
    if (!e.locked || e.kind == Scythe)
        return;
    if (e.pattern == Enemy::Bracket || e.pattern == Enemy::FollowUp) {
        // A dashed sight line marks the reserved shot before it becomes
        // solid. Place the bore circles normal to the two actual shot rays.
        auto line = [&](vec3 a, vec3 b, float width, float ink) {
            vec3 n = glm::cross(b - a, r.eye - a);
            n /= max(.0001f, glm::length(n));
            // Taper into the near plane. A laser aimed through the camera
            // should not become an opaque wall in the last metre.
            float za = (r.vp * glm::vec4(a, 1)).w, zb = (r.vp * glm::vec4(b, 1)).w;
            if (max(za, zb) <= 0)
                return;
            if (za < 0)
                a += (b - a) * (-za / (zb - za));
            if (zb < 0)
                b += (a - b) * (-zb / (za - zb));
            vec3 na = n * min(width, max(0.f, za) * .007f);
            vec3 nb = n * min(width, max(0.f, zb) * .007f);
            for (auto v : {a - na, a + na, b + nb, a - na, b + nb, b - nb})
                r.strip.push_back({v, {0, 1, 0}, {ink, 3, 0}});
        };
        auto sight = [&](vec3 target, bool reserve) {
            const vec3 d = target - e.pos;
            const float length = glm::length(d);
            if (length < .01f)
                return;
            const bool flash = !reserve && e.muzzle > 0;
            for (int j = 0; j < 20; ++j)
                line(e.pos + d * (.073f * j), e.pos + d * (.073f * j + (reserve ? .044f : .073f)),
                     flash ? .16f : reserve ? .047f : .035f, reserve || flash ? 3.f : 2.f);
            vec3 x = glm::cross(d, vec3(0, 1, 0));
            x *= 1.17f / max(.001f, glm::length(x));
            const vec3 y = glm::cross(d / length, x);
            const vec3 at = target - d * min(.7f, 10.5f / length);
            auto ring = [&](int j) {
                const float a = j * .26179939f;
                return at + cosf(a) * x + sinf(a) * y;
            };
            for (int j = 0; j < 24; ++j)
                if ((!reserve || j % 2 == 0) && j % 6 != 5)
                    line(ring(j), ring(j + 1), reserve ? .045f : .039f, reserve ? 3.f : 2.f);
        };
        sight(e.aim, false);
        if (e.pattern == Enemy::Bracket)
            sight(e.shot, true);
        return;
    }
    vec3 a = e.pos, b = e.kind == Winch ? e.shot : e.aim;
    if (e.kind == Harrier)
        b = a + (b - a) * 1.47f;
    vec3 across = glm::cross(b - a, r.eye - a);
    across *= (e.muzzle > 0 ? .16f : e.kind == Winch ? .05f : .027f) / max(.001f, glm::length(across));
    for (auto p : {a - across, a + across, b + across, a - across, b + across, b - across})
        r.strip.push_back({p, {0, 1, 0}, {e.muzzle > 0 ? 3.f : 2.f, 3, 0}});
}
