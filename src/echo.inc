// Replaying a shot is a short disruption, never a second kill, explosion,
// pickup or objective. Resolve it against this timeline's aircraft.
void Game::echoTick(vec3 from, Input i) {
    if (!echo.active) return;
    if (!echoAllowed() || dead) {
        echo = {};
        return;
    }
    if (echo.fired) {
        const vec3 eye = echo.p + vec3(0, 1.3f, 0);
        float depth = glm::distance(eye, echo.end);
        Enemy *hit = nullptr;
        for (auto &e : foes) {
            if (e.hp <= 0 || e.mounted() || e.boarded || e.stolen || e.kind == Cathedral ||
                &e == (ride < 0 ? nullptr : &foes[ride])) continue;
            const vec3 v = e.pos - eye;
            const float d = glm::dot(v, echo.aim);
            if (d <= 0 || d >= depth) continue;
            if (glm::length(v - d * echo.aim) > (e.kind == Gunship ? 2.85f : .91f) + d * .015f)
                continue;
            hit = &e;
            depth = d;
        }
        if (hit && clearSegment(*this, eye, hit->pos)) {
            hit->stagger = max(hit->stagger, .14f);
            hit->hit = .09f;
            if (hit->hp > 1)
                --hit->hp;
            echo.end = hit->pos;
        }
    }
    // A held jump or a buffered tap accepts a single spring on descent.
    // Never pop an unsuspecting glider or steal a genuine deck landing.
    if (echo.stepped || floor >= 0 || ride >= 0 || mantle >= 0 || section >= 0 ||
        diving || i.dive || !(i.hold || i.jump || buffer > 0) || velocity.y > 0)
        return;
    const float top = echo.p.y + Echo::height;
    if (p.y > top + .17f || from.y < top - .24f || p.y < top - .56f ||
        glm::length(vec2(p.x - echo.p.x, p.z - echo.p.z)) > Echo::radius)
        return;
    echo.stepped = true;
    echo.stepFX = .32f;
    p.y = max(p.y, top);
    velocity.y = 11.6f;
    hang = buffer = 0;
    gliding = false;
    charged = true;
    flags |= Leap;
}
