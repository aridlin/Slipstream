// The standard leg is the lining. Plates slide up around the same knee,
// so changing suits never resets the stride or moves a planted heel.
void talonLeg(vec3 hip, vec3 ankle, float side, float pitch, vec3 support, float form) {
    leg(hip, ankle, side, pitch, support);
    float armor = ease(form / .78f);
    if (armor < .001f)
        return;
    vec3 knee = bend(hip, ankle, .445f, .445f, forward + right * side * .155f);
    float a = glm::distance(knee, hip), b = glm::distance(ankle, knee);
    Frame thigh = bone(hip, knee), calf = bone(knee, ankle);
    auto shell = [&](Frame frame) {
        frame.x *= armor * side;
        frame.y *= armor;
        return frame;
    };
    loft<8>(shell(thigh),
            {{.27f * a, .079f, .060f, black, .026f},
             {.38f * a, .108f, .078f, rubber, .043f},
             {.42f * a, .107f, .078f, tape, .044f},
             {.53f * a, .102f, .076f, web, .044f},
             {.57f * a, .101f, .075f, black, .042f},
             {.74f * a, .096f, .062f, rubber, .046f},
             {.78f * a, .085f, .059f, flare, .045f},
             {.93f * a, .043f, .036f, black, .043f}},
            true);
    // Segmented, tapered greave with paired swept fins over the outside edge.
    loft<8>(shell(calf),
            {{.02f * b, .072f, .042f, black, .026f},
             {.16f * b, .092f, .062f, web, .046f},
             {.21f * b, .094f, .061f, tape, .047f},
             {.27f * b, .093f, .058f, black, .047f},
             {.56f * b, .076f, .048f, rubber, .042f},
             {.61f * b, .073f, .048f, web, .041f},
             {.72f * b, .066f, .041f, black, .039f},
             {.76f * b, .068f, .042f, flare, .039f},
             {.92f * b, .061f, .037f, rubber, .034f},
             {b, .035f, .023f, black, .023f}},
            true);
    for (int k = 0; k < 2; k++) {
        Frame fin = shell(calf).shifted(.061f, .012f, b * (.197f + k * .179f));
        loft<6>(fin,
                {{-.107f, 0, 0, black, -.089f, .042f},
                 {-.046f, .013f, .029f, tape, -.044f, .03f},
                 {-.031f, .016f, .034f, black, -.035f, .028f},
                 {.032f, .024f, .046f, web, .006f, .013f},
                 {.076f, .02f, .041f, rubber, .018f, .004f},
                 {.124f, 0, 0, black, .027f, -.008f}},
                true);
    }
    Frame cap = shell(bone(knee, knee + unit(ankle - hip)));
    loft<8>(cap,
            {{-.124f, 0, 0, black, .045f},
             {-.094f, .054f, .045f, web, .063f},
             {-.063f, .082f, .064f, tape, .075f},
             {-.042f, .089f, .063f, black, .073f},
             {-.021f, .088f, .063f, rubber, .073f},
             {.051f, .071f, .058f, web, .073f},
             {.073f, .064f, .052f, black, .071f},
             {.103f, .042f, .036f, flare, .066f},
             {.143f, 0, 0, black, .046f}},
            true);
    // Raised central keel is distinct from the orange suit when seen from above.
    loft<6>(cap, {{-.114f, 0, 0, black, .084f},
                  {-.051f, .025f, .017f, flare, .134f},
                  {-.024f, .023f, .015f, light, .134f},
                  {.012f, .02f, .014f, rust, .132f},
                  {.116f, 0, 0, black, .105f}});
    vec3 across = unit(glm::cross(forward, support));
    mat3 surface{across, support, glm::cross(across, support)};
    mat3 turn = surface * mat3(Y(-side * .108f) * X(pitch));
    Frame foot{ankle, turn * right * side, turn * up, turn * forward};
    Frame cuff{ankle, foot.x * armor, foot.y * armor, foot.z};
    loft<10>(cuff,
             {{-.099f, 0, 0, black, -.014f},
              {-.058f, .077f, .083f, web, -.004f},
              {.011f, .081f, .093f, rubber},
              {.046f, .08f, .082f, tape},
              {.062f, .077f, .079f, black},
              {.102f, .081f, .061f, rubber, -.011f},
              {.137f, .089f, .053f, web, -.017f},
              {.156f, .088f, .051f, flare, -.019f},
              {.182f, .079f, .044f, black, -.022f},
              {.207f, .057f, .032f, rubber, -.027f},
              {.215f, 0, 0, black, -.03f}},
             true);
    // Digits open into a fan. The asymmetric inner toe opposes a short
    // rear hallux. The feet curl on the recovery half of a stride.
    float spread = ease((form - .14f) / .86f), curl = ease(-pitch * 1.6f);
    for (int k = -1; k <= 2; k++) {
        bool rear = k == 2;
        float extend = ease((form - (k == 0 ? .07f : .15f)) / .85f);
        if (extend < .005f)
            continue;
        float fan = (rear ? -.24f : k < 0 ? -.324f : k > 0 ? .472f : .019f) * spread * (1 - .28f * curl);
        vec3 along = rear ? -foot.z : foot.z;
        vec3 out = foot.x * cosf(fan) - along * sinf(fan);
        vec3 aim = along * cosf(fan) + foot.x * sinf(fan);
        vec3 root = foot.at(rear ? -.016f : k * .042f * spread, -.023f, rear ? -.046f : .143f);
        float size = extend * (rear ? .785f : k > 0 ? .864f : 1.f);
        float len = extend * (rear ? .103f : k == 0 ? .221f : k < 0 ? .176f : .159f);
        Frame toe{root, out * size, foot.y * size, aim};
        loft<10>(toe, {{-.038f, .023f, .024f, black},
                       {.088f * len, .036f, .038f, black},
                       {.201f * len, .035f, .036f, web, .004f},
                       {.273f * len, .033f, .031f, tape, .005f},
                       {.364f * len, .029f, .027f, rubber, .004f},
                       {.438f * len, .028f, .024f, black, -.001f},
                       {.51f * len, .029f, .027f, flare, -.003f},
                       {.609f * len, .026f, .027f, tape, -.008f},
                       {.647f * len, .024f, .024f, rubber, -.009f},
                       {.74f * len, .021f, .021f, black, -.012f},
                       {.83f * len, .026f, .026f, web, -.01f},
                       {.925f * len, .026f, .025f, flare, -.005f},
                       {len, .02f, .019f, rubber, 0},
                       {len + .009f, 0, 0, black, 0}});
        // A continuously tapered hook. Sweep elliptical cross sections
        // normal to a cubic arc, including the return beneath the point.
        float length = (k == 0 ? .136f : rear ? .105f : .115f) * extend;
        vec3 p0 = root + aim * (len - .011f * extend);
        vec3 p1 = p0 + aim * (length * .58f) + foot.y * (.035f * extend);
        vec3 p2 = p0 + aim * length + foot.y * (.007f * extend);
        vec3 p3 = p0 + aim * (length * (.79f - .26f * curl)) - foot.y * ((.071f + .022f * curl) * extend);
        p3 -= out * ((k == 1 ? .024f : -.012f) * extend);
        std::array<vec3, 10> prev{}, ring{};
        float handed = glm::dot(glm::cross(out, aim), foot.y) < 0 ? -1.f : 1.f;
        for (int i = 0; i <= 9; i++) {
            float t = i / 9.f, u = 1 - t;
            vec3 at = u * u * u * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t * p3;
            vec3 tangent = unit(u * u * (p1 - p0) + 2 * u * t * (p2 - p1) + t * t * (p3 - p2), aim);
            vec3 dorsal = unit(glm::cross(out, tangent) * handed, foot.y);
            vec3 lateral = unit(out - glm::dot(out, tangent) * tangent, out);
            float radius = size * (.023f + .006f * sinf(t * tau * .5f)) * u;
            for (int j = 0; j < 10; j++) {
                float angle = j * tau / 10.f;
                ring[j] = at + radius * (lateral * cosf(angle) + dorsal * (1.14f * sinf(angle)));
            }
            if (i)
                for (int j = 0; j < 10; j++) {
                    int next = (j + 1) % 10;
                    vec3 ink = i == 1 ? tape : j == 2 && i < 7 ? web : j == 1 && i < 5 ? tape : black;
                    quad(prev[j], prev[next], ring[next], ring[j], ink);
                }
            prev = ring;
        }
    }
}
