// The action, fore-end and case heads use the same local datum. The hinge
// remains fixed to the receiver in the stock's local coordinates.
static Frame breakPitch(Frame f, float a) {
    float c = cosf(a), s = sinf(a);
    return {f.p, f.x, f.y * c - f.z * s, f.z * c + f.y * s};
}
static Frame breakRoll(Frame f, float a) {
    float c = cosf(a), s = sinf(a);
    return {f.p, f.x * c - f.y * s, f.y * c + f.x * s, f.z};
}
static Frame breakTurn(Frame f, float a) {
    float c = cosf(a), s = sinf(a);
    return {f.p, f.x * c - f.z * s, f.y, f.z * c + f.x * s};
}

// The forward pair shares a single hinge. All stations are measured from
// the breech face, including the ribs, extractor, shell rims and sight.
static constexpr float chamber = .027f, choke = .020f, tubes = .666f, breechZ = .100f;
static constexpr vec3 gunmetal{.13f, 1, .245f}, silver{2.72f, 1, .35f}, walnut{1.15f, 4, .17f};

// Tapered lines cut into flat metal. The blade ends of a feather converge
// onto its spine, so the ornament stays legible at the size of the glove.
void inlay(Frame face, vec2 a, vec2 b, vec2 c, float width, vec3 ink) {
    auto edge = [&](float t, float s) {
        vec2 l = glm::mix(a, b, t), r = glm::mix(b, c, t);
        vec2 d = glm::normalize(r - l);
        vec2 v = glm::mix(l, r, t) + vec2(-d.y, d.x) * (s * width * (1 - t * t));
        return face.at(v.x, v.y, 0);
    };
    for (int i = 0; i < 6; ++i) {
        float t = i / 6.f, u = (i + 1) / 6.f;
        quad(edge(t, 1), edge(t, -1), edge(u, -1), edge(u, 1), ink);
    }
}

void breakReceiver(Frame stock, float unlock, float spent) {
    // Swept bird's-head grip, capped in horn. Keep the palm swell inside
    // the same fist as the other single-hand weapons.
    Frame grip{stock.at(0, 0, .013f), stock.x, stock.z, -stock.y};
    loft<12>(grip, {{.009f, .033f, .056f, black, -.013f},
                    {.035f, .033f, .055f, walnut, -.011f},
                    {.061f, .026f, .038f, rust, -.004f},
                    {.085f, .024f, .035f, walnut, -.004f},
                    {.127f, .026f, .036f, walnut, -.015f},
                    {.162f, .028f, .039f, rust, -.033f},
                    {.184f, .03f, .043f, walnut, -.063f},
                    {.195f, .03f, .044f, black, -.076f},
                    {.198f, .029f, .043f, silver, -.079f},
                    {.211f, .025f, .038f, gunmetal, -.083f},
                    {.215f, 0, 0, black, -.084f}}, true);
    // One uninterrupted return strip, with a bright edge under the bow.
    loft<10>(stock, {{.021f, .009f, .008f, black, -.09f},
                     {.047f, .008f, .005f, web, -.102f},
                     {.081f, .009f, .004f, silver, -.105f},
                     {.102f, .009f, .005f, gunmetal, -.101f},
                     {.116f, .009f, .006f, gunmetal, -.089f},
                     {.122f, .009f, .008f, web, -.066f},
                     {.123f, .008f, .009f, black, -.043f}});
    loft<10>(grip, {{.036f, .008f, .008f, black, .063f},
                    {.053f, .007f, .006f, web, .064f},
                    {.072f, .007f, .004f, silver, .058f},
                    {.084f, .006f, .004f, silver, .061f},
                    {.088f, 0, 0, black, .071f}});

    // Low, hammerless boxlock. Chamfers run uninterrupted along the tang
    // and standing breech instead of placing raised hardware behind them.
    struct Station { float z, width, top, base, bevel; };
    constexpr Station casting[] = {
        {-.098f, .017f, -.004f, -.020f, .004f}, {-.064f, .031f, .013f, -.035f, .007f},
        {-.030f, .043f, .022f, -.042f, .011f}, {.002f, .054f, .029f, -.043f, .012f},
        {.088f, .054f, .029f, -.043f, .012f}, {.096f, .054f, .029f, -.043f, .012f},
        {.099f, .053f, .027f, -.041f, .011f}};
    auto edge = [&](Station s, float sign, int i) {
        const float h = s.bevel, w = s.width;
        const vec2 p[] = {{0, s.top}, {w - h, s.top}, {w, s.top - h},
                          {w, s.base + h}, {w - h, s.base}, {0, s.base}};
        return stock.at(sign * p[i].x, p[i].y, s.z);
    };
    for (float sign : {-1.f, 1.f}) {
        for (int i = 1; i < int(std::size(casting)); ++i) {
            Station a = casting[i - 1], b = casting[i];
            const vec3 top = i < 3 ? walnut : i == 3 ? gunmetal : silver;
            const vec3 inks[] = {top, i < 3 ? rust : light, i < 3 ? walnut : gunmetal, web, black};
            for (int k = 0; k < 5; ++k)
                quad(edge(a, sign, k), edge(b, sign, k), edge(b, sign, k + 1), edge(a, sign, k + 1),
                     i == 6 ? black : i == 5 ? gunmetal : inks[k]);
        }
        for (auto s : {casting[0], casting[6]}) {
            for (int i = 0; i < 5; ++i)
                quad(stock.at(0, -.012f, s.z), edge(s, sign, i), edge(s, sign, i + 1),
                     stock.at(0, -.012f, s.z), gunmetal);
        }
        // Inlaid swept feathers flank the top lever. The small red status
        // marks sink flush as the sear drops.
        Frame top{stock.at(sign * .014f, .0296f, .005f), stock.x * sign, stock.z, stock.y};
        // A raised spine covers the ends of the shorter engraved strokes.
        inlay(top.shifted(0, 0, .0005f), {.002f, .003f}, {.027f, .022f}, {.025f, .079f}, .0024f, black);
        for (int i = 0; i < 3; ++i) {
            float y = .018f + .016f * i;
            inlay(top, {.003f, y}, {.012f, y + .002f}, {.023f, y + .026f}, .0036f, gunmetal);
        }
        rib(stock.shifted(sign * .032f, .028f - .006f * spent, 0), .0038f, .003f, .067f, .082f, stripe);
        Frame panel{stock.at(sign * .0546f, -.006f, .045f), stock.z, stock.y, stock.x * sign};
        auto at = [&](float u, float v) { return panel.at(u, v, 0); };
        quad(at(-.039f, -.014f), at(-.031f, .018f), at(.037f, .018f), at(.023f, -.017f), silver);
        panel.p += panel.z * .0007f;
        inlay(panel, {-.035f, -.011f}, {.002f, -.019f}, {.035f, .016f}, .0023f, black);
        for (int i = 0; i < 4; ++i) {
            float u = -.030f + .012f * i;
            inlay(panel, {u, .010f}, {u + .003f, -.005f}, {u + .022f, -.008f + i * .003f}, .0029f, black);
        }
        Frame pin{stock.at(sign * .040f, -.044f, .166f), stock.z, stock.y, stock.x * sign};
        loft<12>(pin, {{-.006f, .012f, .012f, black}, {.007f, .012f, .012f, gunmetal},
                       {.009f, .009f, .009f, silver}, {.009f, 0, 0, silver}});
        rib(breakRoll(pin, .52f), .008f, .0014f, .009f, .010f, black);
    }
    loft<12>(stock, {{.030f, .036f, .012f, black, -.033f},
                     {.094f, .044f, .009f, gunmetal, -.044f},
                     {.147f, .044f, .010f, silver, -.044f},
                     {.166f, .044f, .011f, gunmetal, -.044f},
                     {.178f, 0, 0, web, -.044f}}, true);
    // Slim thumb key pivots from the forward end of the tang.
    Frame key = breakTurn(stock.shifted(0, .030f, .068f), unlock * .66f);
    loft<10>(key, {{-.116f, 0, 0, black, -.002f},
                   {-.110f, .009f, .004f, black},
                   {-.095f, .013f, .006f, gunmetal, .002f},
                   {-.068f, .011f, .006f, gunmetal, .005f},
                   {-.049f, .006f, .004f, black, .004f},
                   {-.008f, .007f, .005f, gunmetal, .004f},
                   {.008f, .009f, .005f, black, .003f},
                   {.013f, 0, 0, gunmetal}}, true);
    rib(breakPitch(key.shifted(0, .009f, -.077f), .113f), .008f, .002f, -.026f, .004f, stripe);
}

void breakTubes(Frame breech) {
    // The pair tapers continuously into plain, hollow muzzles. Slim
    // polished facets catch a long reflection on the blued crowns.
    for (float sign : {-1.f, 1.f}) {
        Frame b = breech.shifted(sign * chamber, 0, 0);
        loft<24>(b, {{.083f, 0, 0, black}, {.083f, .020f, .020f, black},
                     {.003f, .020f, .020f, black}, {0, .021f, .021f, gunmetal},
                     {0, .026f, .026f, silver}, {.003f, .027f, .027f, web},
                     {.023f, .027f, .027f, gunmetal}, {.025f, .027f, .027f, silver},
                     {.101f, .026f, .026f, gunmetal}, {.105f, .025f, .025f, black},
                     {tubes - .004f, .019f, .019f, gunmetal, 0, sign * (choke - chamber)},
                     {tubes, .018f, .018f, silver, 0, sign * (choke - chamber)},
                     {tubes, .015f, .015f, web, 0, sign * (choke - chamber)},
                     {tubes - .120f, .015f, .015f, black, 0, sign * (choke - chamber)},
                     {tubes - .120f, 0, 0, black, 0, sign * (choke - chamber)}});
        auto reflection = [&](float angle, float width, vec3 ink) {
            auto at = [&](float t, float s) {
                float a = angle + s * width * (1 - .5f * t), r = .0253f - .006f * t;
                return b.at(r * cosf(a) + sign * (choke - chamber) * t, r * sinf(a),
                            std::lerp(.105f, tubes - .004f, t));
            };
            quad(at(0, -1), at(0, 1), at(1, 1), at(1, -1), ink);
        };
        reflection(tau * .25f, .105f, light);
        reflection(tau * .125f, .078f, web);
        reflection(tau * .375f, .078f, web);
    }
    // A solid tapered rib sits just proud of the tubes. The bore gap is
    // closed underneath it, leaving the raised bead alone on the sightline.
    loft<8>(breech, {{.001f, .008f, .022f, black, .006f},
                     {.099f, .007f, .022f, web, .006f},
                     {tubes, .004f, .016f, gunmetal, .004f},
                     {tubes, 0, 0, black, .004f}}, true);
    loft<8>(breech, {{.002f, .007f, .003f, gunmetal, .028f},
                     {.102f, .006f, .003f, gunmetal, .028f},
                     {tubes, .004f, .002f, web, .021f},
                     {tubes, 0, 0, black, .021f}}, true);
    rib(breech.shifted(0, .024f, tubes - .018f), .005f, .005f, -.012f, .010f, black);
    loft<10>(breech.shifted(0, .030f, tubes - .018f),
             {{-.008f, 0, 0, light}, {-.006f, .004f, .004f, light},
              {-.003f, .007f, .007f, stripe}, {.004f, .007f, .007f, black}, {.007f, 0, 0, black}});

    // Cut the fore-end as a single piece, including the raised shoulders.
    // Grain follows the taper on both sides, down to the horn tip.
    struct Cut { float z, width, top, bottom; };
    constexpr Cut cuts[] = {
        {.075f, .030f, -.018f, -.043f}, {.096f, .051f, -.011f, -.060f},
        {.125f, .054f, -.009f, -.063f}, {.218f, .055f, -.007f, -.060f},
        {.293f, .050f, -.007f, -.053f}, {.334f, .046f, -.009f, -.047f},
        {.348f, .043f, -.010f, -.044f}, {.374f, .027f, -.014f, -.034f},
        {.382f, .002f, -.018f, -.019f}};
    auto point = [&](Cut c, float sign, int i) {
        float bevel = min(1.f, (c.top - c.bottom) / .026f);
        vec2 section[] = {{0, c.top}, {.80f * c.width, c.top}, {c.width, c.top - .009f * bevel},
                          {c.width, c.bottom + .015f * bevel}, {.67f * c.width, c.bottom + .002f * bevel},
                          {0, c.bottom}};
        return breech.at(sign * section[i].x, section[i].y, c.z);
    };
    for (float sign : {-1.f, 1.f}) {
        for (Cut cap : {cuts[0], cuts[std::size(cuts) - 1]}) {
            vec3 centre = breech.at(0, .5f * (cap.top + cap.bottom), cap.z);
            for (int k = 0; k < 5; ++k)
                quad(centre, point(cap, sign, k), point(cap, sign, k + 1), centre, gunmetal);
        }
        for (int j = 1; j < int(std::size(cuts)); ++j) {
            Cut a = cuts[j - 1], b = cuts[j];
            const vec3 grain[] = {gunmetal, flare, walnut, rust, web};
            for (int k = 0; k < 5; ++k)
                quad(point(a, sign, k), point(b, sign, k), point(b, sign, k + 1), point(a, sign, k + 1),
                     j == 1 || j >= 7 ? gunmetal : j == 6 ? web : grain[k]);
            if (j < 2 || j > 5)
                continue;
            for (int i = 0; i < 3; ++i) {
                auto at = [&](Cut c, float w) {
                    float d = .19f + .27f * i + .10f * sinf(27.f * c.z + i * 1.43f);
                    return glm::mix(point(c, sign, 2), point(c, sign, 3), d + w)
                           + sign * .0006f * breech.x;
                };
                quad(at(a, -.046f), at(a, .046f), at(b, .046f), at(b, -.046f), i == 1 ? flare : web);
            }
        }
    }
}

void breakShell(Frame hull, bool fired) {
    hull.x *= .79f;
    hull.y *= .79f;
    // Brass rim, recessed primer and a hollow mouth on extracted shells.
    loft<16>(hull, {{-.001f, 0, 0, black},
                    {-.001f, .005f, .005f, fired ? black : light},
                    {0, .009f, .009f, web},
                    {0, .018f, .018f, tape},
                    {0, .021f, .021f, rust},
                    {0, .027f, .027f, light},
                    {.005f, .027f, .027f, tape},
                    {.006f, .023f, .023f, black},
                    {.01f, .024f, .024f, web},
                    {.026f, .024f, .024f, tape},
                    {.029f, .024f, .024f, rust},
                    {.031f, .023f, .023f, black},
                    {.069f, .023f, .023f, fired ? rust : flare},
                    {.072f, .023f, .023f, web},
                    {.081f, .023f, .023f, fired ? rust : flare},
                    {.081f, .019f, .019f, black},
                    {fired ? .061f : .08f, .019f, .019f, rubber},
                    {fired ? .061f : .08f, 0, 0, fired ? black : rust}});
}

// Two separate, outwards-fanning gas jets. Their hot cores burn out
// first. Slivers of powder continue along the original line of fire.
void powderFlash(Frame bore, vec3 eye, float sign, float age, bool third) {
    vec3 view = unit(eye - bore.p), x = unit(glm::cross(bore.y, view)), y = glm::cross(view, x);
    const float flareTime = sat(age / .098f);
    const float radius = (third ? 1.65f : 1.f) * (.8f + .2f * ease(age / .013f)) *
                         (1 - ease((age - .022f) / .076f));
    auto ray = [&](float angle) { return x * (sign * cosf(angle)) + y * sinf(angle); };
    if (radius > 0) {
        vec3 root = bore.at(0, 0, .038f + .45f * flareTime);
        vec3 centre = root + ray(0) * (.081f * radius);
        for (int layer = 0; layer < 3; ++layer) {
            vec3 ink = layer == 0 ? black : layer == 1 ? stripe : light;
            float size = radius * (layer == 0 ? 1.f : layer == 1 ? .89f : .63f - .32f * flareTime);
            vec3 lift = view * (.004f * layer);
            for (int j = 0; j < 11; ++j) {
                float a = (j - 5) * tau / 11 + .105f * sign;
                float r = .083f + .021f * cosf(a);
                float tooth = .103f + .038f * sinf(j * 13.72f + sign) + .208f * max(0.f, cosf(a));
                auto edge = [&](float angle, float len) { return centre + ray(angle) * (size * len) + lift; };
                quad(centre + lift, edge(a - tau / 22, r), edge(a, tooth), edge(a + tau / 22, r), ink);
            }
            vec3 w = y * (.043f * size);
            // Tuck the plume under its crown, clear of the previous ink layer.
            vec3 plume = lift - view * .001f;
            quad(root + plume, centre + w + plume, centre + ray(0) * (.109f * size) + plume,
                 centre - w + plume, ink);
        }
    }
    const float travel = sat(age / .16f);
    for (int j = 0; j < 9; ++j) {
        vec3 d = ray(.47f * (j - 4) + .071f * sign);
        float speed = .68f + .21f * sinf(j * 8.19f + sign);
        vec3 p = bore.at(0, -.19f * travel * travel, .062f + 1.27f * travel);
        vec3 tip = p + d * (speed * (.33f + travel));
        float heat = 1 - travel;
        vec3 tail = tip - d * (.153f * heat), mid = glm::mix(tip, tail, .29f);
        vec3 across = glm::cross(d, view) * (.012f * heat);
        quad(tip, mid + across, tail, mid - across, black);
        vec3 lift = view * .003f;
        across *= .58f;
        quad(tip + lift, mid + across + lift, tail + lift, mid - across + lift, j % 3 ? stripe : light);
    }
}

struct ShellLoad {
    vec3 wrist{}, fingertips{}, dorsal{};
    float weight = 0, curl = 0;
};
void doubleBarrel(Frame &gun, const Game &g, vec3 eye, float side, float shotFX, float cycle, bool third,
                  float &close, ShellLoad *assist = nullptr, float strength = 1.f) {
    auto ramp = [](float t, float lo, float hi) { return ease((t - lo) / (hi - lo)); };
    struct Action {
        Frame stock, breech;
    };
    // Clear the sightline early. The catch settles before the next shot,
    // with no change to the per-hand cadence or the overclock multiplier.
    cycle = sat(cycle + .155f * ramp(cycle, .12f, .84f));
    const Frame aim = gun;
    auto pose = [&](float t) -> Action {
        auto rise = [&](float lo, float hi) { return ramp(t, lo, hi); };
        // The slide back reaches the wrist before the long barrels flip up.
        const float kick = strength * (rise(0, .012f) - rise(.018f, .112f));
        const float recoil = strength * (rise(.003f, .027f) - rise(.043f, .166f));
        const float open = rise(.09f, .215f) - rise(.75f, .825f);
        const float cant = rise(.034f, .208f) - rise(.721f, .916f);
        const float release = rise(.19f, .308f) - rise(.31f, .423f);
        const float catchDown = rise(.644f, .752f) - rise(.752f, .824f);
        const float snap = rise(.749f, .815f) - rise(.818f, .92f);
        const float settle = rise(.842f, .927f) - rise(.927f, 1.f);
        const float flightTime = sat((t - .33f) / .395f);
        const float toss = 4.f * flightTime * (1.f - flightTime);
        // With a spare hand, draw the breech in across the chest and
        // keep hold of the stock. Dual wield still uses the airborne catch.
        const float throwHeight = assist ? .039f : third ? .159f : .133f;
        Frame gunBody = aim.shifted(side * (third ? .11f * cant + .069f * toss
                                                  : (assist ? -.08f : -.015f) * cant +
                                                    .006f * toss + .013f * catchDown),
                                    -.006f * cant + .037f * recoil - .035f * release + throwHeight * toss -
                                        .022f * catchDown + .035f * snap - .009f * settle,
                                    -.082f * kick - .021f * cant - .002f * toss - .022f * catchDown);
        gunBody = breakTurn(gunBody, side * (.058f * cant + .055f * toss + .042f * kick));
        const float bank = third ? .034f : .265f;
        gunBody = breakRoll(gunBody, -side * (std::lerp(bank, assist ? .18f : .685f, cant)
                                                  - (assist ? 0.f : .285f) * toss - .14f * snap));
        gunBody = breakPitch(gunBody, .402f * recoil + .159f * cant - .121f * release + .21f * toss -
                                          .159f * catchDown + .161f * snap - .041f * settle);
        Frame hinge = gunBody.shifted(0, -.044f, .166f);
        Frame front = breakPitch(hinge, -1.08f * open);
        return {gunBody, front.shifted(0, .044f, breechZ - .166f)};
    };
    auto rise = [&](float lo, float hi) { return ramp(cycle, lo, hi); };
    const Action live = pose(cycle);
    const Frame &stock = live.stock, &breech = live.breech;
    breakReceiver(stock, side * (rise(.035f, .09f) - rise(.817f, .863f)),
                  rise(.005f, .06f) - rise(.15f, .214f));
    breakTubes(breech);
    for (float sign : {-1.f, 1.f}) {
        const float x = sign * chamber;
        // The shot has already left the bore when the hinge starts moving.
        Frame blast = breakRoll(aim, -side * (third ? .034f : .265f)).shifted(sign * choke, 0, breechZ + tubes);
        if (shotFX > 0) {
            Frame puff = blast;
            float follow = .72f * (1 - rise(.029f, .109f));
            puff.p = glm::mix(blast.p, breech.at(sign * choke, 0, tubes), follow);
            powderFlash(puff, eye, sign, .16f - shotFX, third);
        }
        discharge(blast, g, eye, Shotgun, shotFX);
        const float eject = sign * side > 0 ? .212f : .195f;
        if (cycle < eject) {
            breakShell(breech.shifted(x, 0, -.014f * rise(.159f, eject)), true);
        } else if (cycle < eject + .5f) {
            // Fix the release pose before integrating each arc. The shells
            // separate only after both lips have cleared the mouths.
            Frame hull = pose(eject).breech.shifted(x, 0, -.014f);
            float dt = cycle - eject, flight = max(0.f, dt - .045f);
            float outward = sign * side;
            hull.p += hull.z * (-1.97f * dt) + aim.x * (sign * .79f * flight) +
                      aim.y * (flight * (1.34f + .26f * outward - 2.12f * flight)) +
                      aim.z * (flight * (.42f + .13f * outward));
            // In chase view the discarded pair falls behind the runner.
            if (third)
                hull.p -= aim.z * (42.f * flight * flight);
            else if (assist)
                hull.p += aim.x * side * (1.33f * flight);
            hull = breakPitch(breakTurn(hull, sign * 10.f * flight), (21.f + outward * 6.f) * flight);
            breakShell(hull, true);
        }
    }

    // One arm does the entire exchange. The glove opens on release, cups
    // both rounds, pushes on the heads, then falls back onto the grip.
    gun = stock;
    close = 1.f;
    if (assist) {
        const float present = rise(.294f, .464f);
        const float drive = rise(.475f, .594f);
        const float release = rise(.594f, .654f);
        const float reach = rise(.199f, .308f) - rise(.62f, .772f);
        // Keep both fingertips on the rim plane while seating the pair.
        // On the return stroke release the fingers before the action closes.
        Frame pair = breech.shifted(0, 0, -.119f * (1.f - drive));
        pair.p += (aim.x * (-.285f * side) - aim.y * .71f + aim.z * .036f) * (1.f - present);
        pair = breakTurn(breakPitch(pair, .48f * (1.f - present)), side * .25f * (1.f - present));
        if (cycle >= .294f && cycle < .844f)
            for (float sign : {-1.f, 1.f})
                breakShell(pair.shifted(sign * chamber, 0, 0), false);
        assist->weight = reach;
        assist->curl = .29f - .17f * release;
        assist->fingertips = unit(aim.y * .77f + aim.x * side * .625f +
                                  aim.z * (.08f + .14f * drive));
        assist->dorsal = -aim.z;
        assist->wrist = pair.p - .183f * assist->fingertips - .048f * aim.z
                       - (aim.y * .137f + aim.x * side * .112f) * release;
        return;
    }
    if (cycle < .297f)
        return;
    const float align = rise(.362f, .465f);
    const float press = rise(.508f, .575f);
    const float pull = rise(.575f, .64f);
    const float catchGrip = rise(.584f, .725f);
    Frame pair = breech.shifted(0, 0, -.147f * (1.f - press));
    pair.p += (-aim.x * side * .182f - aim.y * (third ? .22f : .39f) - aim.z * .045f) * (1.f - align);
    const float sweep = rise(.371f, .419f) - rise(.453f, .514f);
    pair.p -= aim.x * side * (.135f * sweep) + aim.y * (.027f * sweep);
    pair = breakTurn(breakPitch(pair, .15f * (1.f - align)), side * .31f * (1.f - align));
    pair = breakRoll(pair, side * .54f * sweep);
    if (cycle >= .363f && cycle < .844f) {
        for (float sign : {-1.f, 1.f})
            breakShell(pair.shifted(sign * chamber, 0, 0), false);
    }
    const float carry = rise(.327f, .386f) - catchGrip;
    close = 1.f - rise(.297f, .356f) + .39f * (rise(.352f, .38f) - rise(.535f, .582f)) + rise(.676f, .725f);
    if (carry <= 0)
        return;
    vec3 reach = unit(aim.y * .911f + aim.x * ((.145f + .24f * press - .195f * sweep) * side) +
                      aim.z * (.012f + .33f * press));
    vec3 dorsal = -aim.z + aim.x * (.035f * side);
    Frame hand = bone(pair.p, pair.p + reach, dorsal * side);
    const vec3 wrist = pair.p - (.195f - .021f * sweep) * reach + (.024f + .026f * press) * dorsal +
                       aim.x * (side * (.009f + .012f * sweep)) - aim.y * (.112f * pull);
    vec3 neutral = stock.at(.043f * side, -.111f, -.044f);
    vec3 follow = glm::mix(neutral, wrist, carry);
    // Keep the wrist as the pivot when interpolating palm orientations.
    auto orientation = [](Frame f) { return glm::quat_cast(mat3(f.x, f.y, -f.z)); };
    mat3 m = glm::mat3_cast(glm::slerp(orientation(stock), orientation(hand), carry));
    gun = {follow, m[0], m[1], -m[2]};
    gun.p = gun.at(-.043f * side, .111f, .044f);
}
