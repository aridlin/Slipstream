// Replaying a shot is a short disruption, never a second kill, explosion,
// pickup or objective. Resolve it against this timeline's aircraft.
void Game::echoTick(vec3 from, Input i) {
    if (echo.pulsed) {
        echo.p += wind * timestep;
        echo.remaining -= timestep;
        if (echo.remaining <= 0 || !echoAllowed() || dead)
            echo = {};
        return;
    }
    if (!echo.active) return;
    if (!echoAllowed() || dead) {
        echo = {};
        return;
    }
    // Resolve a deliberate sacrifice before a shot on this same tick.
    if (i.pulse && i.ignite && canPulseEcho()) {
        echo.fired = false;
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

// The remote wave only interrupts attacks. It cannot deal hull damage,
// detonate missiles, spawn salvage or trigger a second copy of this effect.
void Game::pulseEcho() {
    const vec3 center = echo.p + vec3(0, 1.15f, 0);
    echo = {};
    echo.pulsed = true;
    echo.p = center;
    echo.remaining = Echo::pulseLife;
    const float radius = pulseRange();
    for (auto &e : foes) {
        if (e.hp <= 0 || e.arrival > 0 || e.boarded || e.stolen || !e.pilot ||
            e.kind == Cathedral || glm::distance(p, e.pos) < radius)
            continue;  // The local EMP owns the overlap.
        const bool inside = glm::distance(center, e.pos) < radius;
        // A live shell can cross the sphere well away from its launcher.
        // Match the visible ballistic arc. A distant hull stays operational.
        if (e.kind == Mortar && (inside ||
            (e.locked && glm::distance(center, e.shellAt(sat(1 - e.volley / 1.04f))) < radius) ||
            (e.pattern == Enemy::Pressure && glm::distance(center, e.aim) < radius))) {
            e.pattern = Enemy::Ordinary;
            e.locked = false;
            e.volley = max(e.volley, 1.44f);
            e.muzzle = 0;
            e.duration = e.age + e.volley;
        }
        if (!inside)
            continue;
        e.stagger = max(e.stagger, 1.15f);
        e.locked = false;
        e.muzzle = 0;
        e.deck = -1;
        // A frozen countdown must not turn into an untelegraphed hit when
        // the stun ends. Start a new approach or make the spent pass peel off.
        if (e.kind == Hornet || e.kind == Kite || e.kind == Splitter) {
            e.start = e.pos;
            e.duration = max(1.35f, e.remaining());
            e.age = 0;
        } else if (e.kind == Gunship) {
            e.age -= fmodf(e.age, 2.72f);
            e.duration = e.age + 2.72f;
            e.volley = 0;
        } else if (e.kind == Harrier && e.age >= 1.62f) {
            e.pattern = Enemy::Ordinary;
            e.age = max(e.age, 2.71f);
        } else if (e.kind == Winch && e.age >= 1.4f && !e.pistol) {
            e.pistol = e.age;
            e.volley = 0;
        } else if (e.kind == Scythe && e.age >= 1.4f)
            e.pistol = 1;
    }
}
