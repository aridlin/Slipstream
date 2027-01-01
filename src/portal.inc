// A shutter in the air. Distances are in the same camera-relative frame
// as the hands, so even fast turns keep the grip and breech aligned.
float launcherGrip(const Game &g) const {
    return ease((1.f - g.summon / Game::summonTime - .475f) / .127f);
}

void launcherIris(const Frame &gate, float t) {
    float size = .313f * ease((t - .038f) / .182f) * (1 - ease((t - .537f) / .188f));
    if (size < .003f)
        return;
    auto at = [&](float a, float r, float z) { return gate.at(size * r * cosf(a), size * r * sinf(a), z); };
    auto arc = [&](float a, float length, float inner, float outer, float z, vec3 ink, int n) {
        for (int i = 0; i < n; ++i) {
            float u = a + length * i / n, v = a + length * (i + 1) / n;
            quad(at(u, inner, z), at(v, inner, z), at(v, outer, z), at(u, outer, z), ink);
        }
    };
    // Offset the shutter vanes at both ends. The blades clear the centre
    // as the tube crosses the rim, leaving a view straight through it.
    float aperture = .094f + .664f * ease((t - .183f) / .19f);
    constexpr int leaves = 11;
    constexpr float step = tau / leaves;
    for (int k = 0; k < leaves; k++) {
        float a = k * step + t * 3.1f, twist = 1.53f * (.81f - aperture);
        for (int j = 0; j < 4; j++) {
            float u = a + step * j * .25f, v = u + step * .25f;
            quad(at(u + twist, aperture, .001f), at(v + twist, aperture, .001f), at(v, .775f, 0),
                 at(u, .775f, 0), j < 3 ? black : web);
        }
        quad(at(a + twist, aperture, -.001f), at(a + twist + .036f, aperture, -.001f),
             at(a + .017f, .767f, -.002f), at(a, .767f, -.002f), rust);
    }
    arc(0, tau, .754f, 1.056f, -.003f, black, 72);
    arc(0, tau, .767f, .794f, -.005f, light, 72);
    arc(0, tau, .807f, .846f, -.005f, stripe, 72);
    arc(0, tau, .997f, 1.015f, -.005f, light, 72);
    // Opposed indexing rings and illuminated timing marks.
    for (int i = 0; i < 16; ++i) {
        float a = tau * i / 16 + 1.79f * t;
        arc(a, .338f, .86f, .974f, -.006f, i % 4 ? stripe : light, 4);
        float b = tau * i / 16 - 1.11f * t;
        quad(at(b - .086f, 1.045f, -.006f), at(b, 1.142f, -.006f), at(b + .086f, 1.045f, -.006f),
             at(b, 1.067f, -.006f), i % 4 ? stripe : light);
        arc(a, .042f, .707f, .748f, -.004f, light, 2);
    }
    for (int k = 0; k < 3; ++k) {
        float a = tau * k / 3 + t * 4.82f;
        arc(a, 1.34f, 1.178f, 1.193f, 0, stripe, 20);
    }
}

void launcherSparks(Frame f, float age, float radius) {
    if (age <= 0 || age >= 1)
        return;
    for (int i = 0; i < 21; ++i) {
        float a = i * 2.399963f;
        float t = sat(age * 1.23f - .23f * fabsf(cosf(i * 4.12f)));
        vec3 axis = f.x * cosf(a) + f.y * sinf(a), side = f.y * cosf(a) - f.x * sinf(a);
        float reach = radius * (.54f + .44f * sinf(i * 2.127f));
        // The glint is in front, then the shock ring. Scatter the sparks
        // through a shallow volume behind it so crossing streaks stay distinct.
        const vec3 source = f.p + f.z * (radius * .003f * (1 + i));
        vec3 head = source + axis * (reach * (1 - (1 - t) * (1 - t))) - f.y * (.43f * reach * t * t);
        vec3 tail = head - axis * (.34f * radius * (1 - t) * t * 3.f);
        vec3 w = side * (.018f * radius * sinf(3.141593f * t));
        quad(tail - w, head - w * .14f, head + w * .14f, tail + w, i % 3 ? stripe : light);
    }
    float wave = ease(age);
    for (int k = 0; k < 32; ++k) {
        float a = tau * k / 32.f, b = tau * (k + 1) / 32.f;
        vec3 u = f.x * cosf(a) + f.y * sinf(a), v = f.x * cosf(b) + f.y * sinf(b);
        float r = .66f * wave * radius, w = .018f * radius * (1 - wave);
        quad(f.p + r * u, f.p + r * v, f.p + (r + w) * v, f.p + (r + w) * u, k % 4 == 0 ? light : stripe);
    }
    // A crisp four-point glint at magnetic contact.
    float flash = sinf(3.141593f * sat(age * 1.82f)) * radius;
    if (flash > 0) {
        const vec3 c = f.p - f.z * (.008f * radius);
        for (float s : {-1.f, 1.f})
            for (float t : {-1.f, 1.f}) {
                const vec3 x = f.x * (s * flash), y = f.y * (t * flash);
                quad(c, c + x * .67f, c + (x + y) * .049f, c + y * .44f, light);
            }
    }
}

// The returned frame drives the actual left wrist. Until the catch, the
// launcher and open glove travel independently towards the same point.
Frame launcher(Frame gun, const Game &g, vec3 eye, bool third = false) {
    if (g.summon <= 0) {
        launcherBody(gun, g, eye);
        return gun;
    }
    float t = sat(1.f - g.summon / Game::summonTime);
    vec3 x = gun.x, y = gun.y, z = gun.z;
    vec3 origin = eye - x * .985f + y * .159f + z * 1.425f;
    vec3 u = unit(x - .385f * z + .142f * y);
    vec3 normal = unit(glm::cross(y, u));
    Frame gate{origin, u, glm::cross(u, normal), normal};
    launcherIris(gate, t);

    float raise = ease(t / .325f), flight = ease((t - .238f) / .332f);
    float aim = ease((t - .636f) / .346f);
    float snap = sinf(3.141593f * sat((t - .552f) / .155f));
    vec3 catchPoint = third ? gun.p + y * .21f + z * .055f : eye - x * .369f + y * .014f + z * .625f;
    vec3 grip = glm::mix(catchPoint, gun.p, aim) - (.028f * y + .039f * z) * snap;
    auto pose = [&](vec3 p, float pitch, float yaw, float bank) {
        vec3 bore = (z * cosf(yaw) + x * sinf(yaw)) * cosf(pitch) + y * sinf(pitch);
        vec3 lateral = unit(glm::cross(bore, y));
        vec3 horizontal = lateral * cosf(bank) + glm::cross(lateral, bore) * sinf(bank);
        return Frame{p, horizontal, glm::cross(horizontal, bore), bore};
    };
    float pitch = (.845f + .065f * snap) * (1 - aim);
    float yaw = .072f * (1 - aim);
    float bank = .291f * (1 - aim);
    Frame hand =
        pose(glm::mix(gun.p - y * .095f, grip, raise), pitch * raise, yaw * raise, bank - .32f * (1 - raise));
    if (t > .21f) {
        float swing = sinf(flight * 3.141593f);
        vec3 p = glm::mix(origin - .066f * normal, grip, flight) + (.028f * y - .074f * x) * swing;
        Frame body =
            pose(p, pitch + .52f * (1 - flight), yaw + .23f * (1 - flight), bank + .41f * (1 - flight));
        float scale = ease((t - .21f) / .193f);
        if (scale > .002f) {
            body.x *= scale;
            body.y *= scale;
            body.z *= scale;
            launcherBody(body, g, eye);
        }
    }
    launcherSparks({hand.at(.041f, -.147f, -.053f), x, y, z}, (t - .524f) / .292f, .233f);
    return hand;
}
