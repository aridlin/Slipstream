// The same helmet and webbing used in the prologue, with the packed suit
// anchored to the spine. Everything here uses the live hip and shoulder pose.
void flightRig(const sova::Pose &pose, float glide) {
    const vec3 hips = pose.hips, chest = pose.chest;
    harness(hips, chest, pose.across);
    const Frame back = bone(hips, chest, pose.across);
    const float h = glm::distance(hips, chest);
    const vec3 head = chest + .212f * back.z - .028f * back.y;
    const mat3 look = pose.head;
    loft(bone(chest, head), {{0, .084f, .09f, rubber}, {.18f, .088f, .086f, web}});
    helm({head, look * right, look * up, look * forward});
    Frame pack = back.shifted(0, .149f, h * .48f);
    loft<12>(pack, {{-.152f, 0, 0, black}, {-.134f, .117f, .05f, web},
                    {-.084f, .141f, .073f, rubber}, {.046f, .151f, .079f, black},
                    {.117f, .13f, .068f, web}, {.151f, .072f, .042f, rubber},
                    {.157f, 0, 0, black}}, true);
    for (float s : {-1.f,1.f}) {
        // Split housing, two cable guides, chevron and a reflective pull tab.
        Frame guide = pack.shifted(s * .134f, .016f, 0);
        loft<8>(guide, {{-.13f, 0, 0, black}, {-.11f, .026f, .038f, web},
                       {-.061f,.029f,.04f, flare}, {.073f, .029f, .04f, rubber},
                       {.087f,.022f,.035f,tape}, {.109f,0,0,web}});
        quad(pack.at(.012f*s,.083f,-.062f),pack.at(.116f*s,.074f,.034f),
             pack.at(.115f*s,.072f,.076f), pack.at(.012f*s,.084f,-.018f), tape);
        vec3 line = pack.at(.103f*s,.044f,.093f);
        vec3 other = back.at(.165f*s,.056f,h + .008f);
        loft<8>(bone(line, other), {{0,.031f,.019f,rubber},
                {glm::distance(line, other),.028f,.018f,web}}, true);
        const float u = glide * .042f;
        quad(pack.at(.112f*s,.064f,-.066f),pack.at((.118f+u)*s,.079f,-.123f),
             pack.at((.084f+u)*s,.079f,-.136f),pack.at(.079f*s,.075f,-.076f), stripe);
    }
}

// Ram-air cells unfold along the arm as the pilot extends the elbow. The
// outer hem trails from cuff to boot. It flutters only between the anchors.
void airfoil(vec3 shoulder, vec3 cuff, vec3 root, vec3 ankle, vec3 normal,
             float open, float time, float side, bool fullSpan = false) {
    constexpr int ribs = 7, chords = 12;
    auto skin = [&](float u, float v) {
        const float width = open * (1.f - (fullSpan ? .24f : .58f) * v * v);
        vec3 fore = glm::mix(shoulder, cuff, u * width);
        vec3 aft = glm::mix(root, ankle, u * width);
        float bow = sinf(v * tau * .5f), cell = sinf(u * (tau * .5f * ribs));
        float pressure = bow * (.034f + .029f * cell * cell);
        float wave = bow * u * u * .022f * sinf(time * 29.f + 7.f * v + 1.3f * side);
        return glm::mix(fore, aft, v) + normal * (open * (pressure + wave));
    };
    constexpr int rows = ribs * 3;
    std::array<vec3, rows+1> lastRow{};
    for (int j = 0; j <= chords; ++j) {
        vec3 previous{}, old{};
        for (int k = 0; k <= rows; ++k) {
            const vec3 next = skin(float(k) / rows, float(j) / chords);
            if (k && j) {
                vec3 ink = k == rows || j == chords ? web
                           : k == rows - 1 || j == 2 || j == 3 ? tape
                           : j == 4 || j == 10 ? rubber
                           : k % 3 == 1 ? rust : stripe;
                if (fullSpan && (j == 1 || j == 2))
                    ink = j == 1 ? web : flare;
                quad(old, lastRow[k], next, previous, ink);
            }
            previous = next;
            old = lastRow[k];
            lastRow[k] = next;
        }
    }
}
