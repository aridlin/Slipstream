namespace {
// Detached skin and condensation turn through the same tilted volume
// sampled by the wingsuit. No collision rail, opaque cone or HUD billboard.
void drawUpdraft(Renderer &r, const Game &g) {
    if (!g.hasUpdraft() || g.shop || g.fleet[4].pose.p.z < r.eye.z - 140.f)
        return;

    const float t = g.time;
    const auto &wing = g.fleet[4];
    const float hand = g.fleet[6].base.x > wing.base.x ? 1.f : -1.f;
    auto curl = [&](float angle, float height, float radius) {
        return g.updraftAt(height) + vec3(hand * radius * cosf(angle), 0, radius * sinf(angle));
    };
    auto &v = r.strip;
    if (!g.updraft.crest) {
        // Taper both ends of a filament. Alternate the paper and ink faces
        // so the movement reads against bright clouds and dark mountains.
        for (int j = 0; j < 12; ++j) {
            float u = fmodf(.375f * t + j / 12.f, 1.f);
            float phase = j % 3 * 2.0944f + 8.7f * u;
            float radius = 3.64f + .56f * (j % 3);
            // Keep a clear centre. Longer, rising strokes reveal the bend
            // well before entry and narrow as the pilot flies through.
            auto at = [&](int k) {
                return curl(phase + .16f * k, u * 22.f - 7.f + .39f * k, radius);
            };
            float width = .20f * ease(u * 7) * ease((1 - u) * 5);
            vec3 a = at(0), edge(0);
            for (int k = 1; k <= 13; ++k) {
                vec3 b = at(k);
                vec3 side = glm::cross(b - a, r.eye - a);
                float span = glm::length(side);
                float weight = width * sinf(3.14159265f * k / 13);
                weight *= ease((glm::distance(b, r.eye) - 1.65f) / 5.f);
                vec3 next = side * (weight / max(.001f, span));
                quad(v, a - edge, a, b, b - next, 0);
                quad(v, a, a + edge, b + next, b, j % 3 ? 3 : 2);
                a = b;
                edge = next;
            }
        }
        // Folded foil catches the light on the way up. The denser tumble
        // at the lip disperses as soon as the runner clears it.
        for (int j = 0; j < 21; ++j) {
            float u = fmodf(t * (.36f + .04f * (j % 3)) + j * .38197f, 1.f);
            float angle = j * 2.19f + u * 8.6f;
            float y = j < 14 ? 19.f * u - 4.f : Game::Updraft::height + 1.2f * sinf(angle * 2);
            vec3 p = curl(angle, y, 2.32f + .66f * (j % 4));
            if (glm::distance(p, r.eye) < 1.55f)
                continue;
            float span = .24f * (j < 14 ? ease(u * 8) * ease((1 - u) * 7) : 1);
            vec3 x = span * vec3(cosf(angle), 0, sinf(angle));
            vec3 z = span * vec3(-sinf(angle), 0, cosf(angle));
            vec3 fold = z * sinf(angle * 3) + vec3(0, span * cosf(angle * 3), 0);
            quad(v, p - x, p - x + fold, p + .48f * x + fold, p + x, j % 3 ? 2 : 3);
            quad(v, p - x, p + x, p + x - .65f * fold - .5f * z, p - .88f * x - .54f * fold, 0);
        }
    }

    // Striped streamers are fixed at both ends of the run: one on the
    // outboard launch side and two bracketing the actual landing surface.
    auto streamer = [&](int deck, float side) {
        const auto &ship = g.fleet[deck];
        if (ship.wreck >= 0)
            return;
        float x = side * 1.74f;
        const vec3 anchor = ship.pose.world({x, roof(ship.hull(), x, .8f) + .09f, .8f});
        vec3 a = anchor;
        vec3 edge = ship.pose.rot * vec3(.16f, 0, 0);
        for (int k = 1; k <= 13; ++k) {
            float u = k / 13.f;
            float wave = 8.f * t - 10.f * u + side;
            vec3 b = anchor + vec3(side * (4.4f + .37f * cosf(wave)), 1.83f + .47f * sinf(wave), 5.34f) * u;
            vec3 next = vec3(.24f, .22f * cosf(wave), -.18f * side);
            vec3 low = a - edge * .66f, end = b - next * .66f;
            quad(v, a - edge, low, end, b - next, 0);
            quad(v, low, a + edge, b + next, end, (k / 2) % 3 == 0 ? 0 : (k / 2) % 3 == 1 ? 2 : 3);
            a = b;
            edge = next;
        }
    };
    if (!g.updraft.crest)
        streamer(4, hand);
    if (g.updraft.climbing || g.updraft.crest)
        for (float side : {-1.f, 1.f})
            streamer(7, side);
}
} // namespace
