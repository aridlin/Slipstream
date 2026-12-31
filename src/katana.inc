// The hilt datum is the middle of the gripping palm. The tip, folded
// spine and trailing ink all use this same rigid transform.
static Frame drawCut(float t, vec3 base, mat3 view, bool chase) {
    const float draw = ease((t - .048f) / .123f);
    const float cut = ease((t - .118f) / .431f);
    const float turn = ease((t - .49f) / .212f);
    const float lower = ease((t - .691f) / .182f);
    const float drive = sinf(cut * tau * .5f);
    vec3 hand = glm::mix(vec3(-.119f, -.495f, -.34f), vec3(-.097f, -.185f, -.491f), draw);
    hand += vec3(.505f, .156f, .094f) * cut + vec3(.072f, -.052f, -.156f) * drive;
    hand += vec3(-.068f, -.208f, -.049f) * turn + vec3(.139f, -.352f, .171f) * lower;
    if (chase) {
        hand.y -= .181f * (1 - cut) + .095f * drive;
        hand.x *= 1.27f;
        hand.z *= .81f;
    }
    const float a = -1.32f + 2.43f * cut;
    const vec3 diagonal = unit(vec3(1, .52f, 0));
    vec3 blade = diagonal * sinf(a) + forward * cosf(a);
    blade.y += .28f * (1 - cut) - (chase ? .97f : .27f) * drive;
    blade = glm::mix(unit(blade), unit(vec3(-.39f, .87f, -.37f)), turn);
    blade = unit(glm::mix(blade, vec3(.87f, .12f, -.39f), lower));
    // Roll the cutting edge into travel, then turn the back of the blade
    // out as the wrist relaxes. Keep the bevel visible from behind.
    vec3 face = glm::mix(vec3(-.49f, .93f, .54f), vec3(.14f, .11f, 1), turn);
    vec3 edge = unit(glm::cross(blade, face));
    if (chase) {
        const vec3 reach = hand - right * .19f;
        hand = right * .19f + reach * min(1.f, .61f / max(.001f, glm::length(reach)));
    }
    return {base + view * hand, unit(view * glm::cross(edge, blade)), unit(view * edge), unit(view * blade)};
}

void katana(Frame h) {
    // Lacquered oval grip with two interleaved silk wraps. The exposed
    // diamonds and the four rivets in the guard pick up the suit stripe.
    loft<16>(h, {{-.194f, 0, 0, black}, {-.192f, .021f, .026f, black},
                 {-.183f, .021f, .026f, stripe}, {-.179f, .018f, .022f, web},
                 {.069f, .018f, .022f, flare}, {.073f, .021f, .025f, black},
                 {.081f, .021f, .025f, tape}, {.083f, .02f, .024f, rubber}});
    for (float sign : {-1.f, 1.f}) {
        auto cord = [&](float t, float d) {
            float a = sign * t * tau * 5 + d;
            return h.at(.020f * cosf(a), .024f * sinf(a), -.179f + t * .25f);
        };
        for (int j = 0; j < 80; ++j) {
            float t = j / 80.f, u = (j + 1) / 80.f;
            quad(cord(t, -.69f), cord(u, -.69f), cord(u, .69f), cord(t, .69f), black);
        }
    }
    loft<24>(h, {{.083f, .014f, .021f, black}, {.083f, .06f, .071f, black},
                 {.086f, .066f, .077f, web}, {.091f, .066f, .077f, stripe},
                 {.095f, .063f, .072f, black}, {.095f, .017f, .024f, rubber},
                 {.099f, .015f, .026f, tape}, {.121f, .011f, .024f, flare},
                 {.123f, .008f, .022f, black}});
    for (int k = 0; k < 4; ++k) {
        float a = (k + .5f) * tau / 4;
        rib(h.shifted(.036f * cosf(a), .044f * sinf(a), 0), .008f, .008f, .081f, .097f, tape);
    }
    // Continuous curved back, dark fuller, folded steel and bright edge.
    // The asymmetric point sweeps up to meet the spine at the last ring.
    for (float side : {-1.f, 1.f}) {
        auto section = [&](float t) {
            float point = sat((t - .88f) / .12f);
            float width = (.051f - .012f * t) * (1 - point * point);
            float back = -.026f - .052f * t * t;
            float depth = side * .007f * (1 - .5f * t) * (1 - point);
            float z = .119f + .81f * t;
            auto at = [&](float x, float y) { return h.at(x * depth, back + y * width, z); };
            float wave = .616f + .054f * sinf(46.f * t);
            return std::array<vec3, 7>{at(0, 0), at(.8f, .1f), at(1, .24f), at(.75f, .33f),
                                       at(.8f, wave), at(.27f, .918f), at(0, 1)};
        };
        auto prev = section(0);
        constexpr vec3 tones[]{black, rubber, web, stripe, light, black};
        for (int i = 1; i <= 42; ++i) {
            auto next = section(i / 42.f);
            for (int j = 0; j < 6; ++j)
                quad(prev[j], prev[j + 1], next[j + 1], next[j], j == 3 && i > 37 ? tape : tones[j]);
            prev = next;
        }
    }
}

void slashWake(float t, vec3 base, mat3 view, bool chase) {
    if (t <= .145f || t >= .723f)
        return;
    // Sample the blade at prior instants, keeping both edges joined at
    // every station. The charge breaks into two fine trails at the tip.
    const float start = max(.125f, t - .246f), stop = min(t, .548f);
    auto tip = [&](float u) {
        return drawCut(u, base, view, chase).at(0, -.07f, .912f);
    };
    auto section = [&](float u) {
        // Keep the tip's path in three dimensions. Feather across that
        // path in the view plane so an edge-on swing still reads.
        const vec3 point = tip(u);
        vec3 tangent = tip(u + .002f) - tip(u - .002f);
        const float span = ease((u - start) / .145f) * (1 - ease((t - .52f) / .203f));
        vec3 width = unit(glm::cross(tangent, view * forward), up) * ((chase ? .207f : .096f) * span);
        return std::array<vec3, 7>{point - .75f * width, point - .61f * width, point - .18f * width,
            point + .24f * width, point + .33f * width, point + .58f * width, point + .68f * width};
    };
    auto prev = section(start);
    constexpr vec3 ink[]{black, flare, light, black, web, tape};
    for (int n = 1; n <= 24; ++n) {
        auto next = section(std::lerp(start, stop, n / 24.f));
        for (int j : {0, 1, 2, 3, 5})
            quad(prev[j], prev[j + 1], next[j + 1], next[j], ink[j]);
        prev = next;
    }
}
