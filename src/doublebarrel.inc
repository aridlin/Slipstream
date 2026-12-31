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

void breakReceiver(Frame stock, float unlock, float spent) {
    constexpr vec3 pewter{1.72f, 1, .63f};
    // Palm swell and flared heel. The top of the grip slips into the tang.
    Frame grip{stock.at(0, 0, .013f), stock.x, stock.z, -stock.y};
    loft<16>(grip,
             {{.014f, .039f, .064f, black},
              {.042f, .036f, .053f, rubber},
              {.055f, .031f, .044f, pewter, -.003f},
              {.059f, .031f, .042f, black, -.004f},
              {.084f, .025f, .035f, rust, -.004f},
              {.112f, .027f, .037f, rust, -.009f},
              {.148f, .029f, .04f, rust, -.018f},
              {.178f, .029f, .04f, rubber, -.028f},
              {.202f, .032f, .043f, rubber, -.046f},
              {.207f, .035f, .046f, tape, -.048f},
              {.218f, .034f, .045f, web, -.048f},
              {.224f, .028f, .036f, black, -.048f},
              {.225f, 0, 0, rubber, -.048f}},
             true);
    for (int i = 0; i != 4; ++i) {
        float t = .092f + .018f * i, z = -.003f - .005f * i;
        loft<10>(grip,
                 {{t, .029f, .038f, rubber, z},
                  {t + .003f, .03f, .04f, web, z},
                  {t + .006f, .027f, .039f, black, z}},
                 true);
    }

    // Deep open bow. One continuous bent strip returns from the hinge
    // under the trigger to the web of the grip.
    loft<12>(stock, {{.022f, .012f, .008f, black, -.089f},
                     {.048f, .011f, .006f, web, -.1f},
                     {.081f, .011f, .005f, pewter, -.104f},
                     {.103f, .012f, .006f, pewter, -.101f},
                     {.114f, .012f, .009f, web, -.094f},
                     {.126f, .013f, .016f, web, -.078f},
                     {.134f, .014f, .014f, web, -.057f},
                     {.136f, .012f, 0, rubber, -.047f}});
    Frame trigger = breakPitch(grip, -.18f);
    loft<10>(trigger, {{.023f, .009f, .009f, web, .052f},
                       {.049f, .008f, .009f, pewter, .057f},
                       {.065f, .008f, .005f, tape, .054f},
                       {.077f, .007f, .004f, tape, .055f},
                       {.085f, 0, 0, rust, .063f}});

    // Flat breech face and scalloped shoulders, with a lowered waist
    // beneath the chamber to clear the moving half of the frame.
    loft<20>(stock,
             {{-.075f, 0, 0, black, -.002f},
              {-.074f, .033f, .022f, black, -.002f},
              {-.066f, .047f, .029f, pewter},
              {-.047f, .06f, .036f, web},
              {-.021f, .064f, .039f, pewter},
              {.02f, .067f, .041f, pewter},
              {.055f, .069f, .042f, pewter},
              {.076f, .068f, .042f, web},
              {.083f, .071f, .043f, tape},
              {.094f, .071f, .043f, pewter},
              {.099f, .068f, .04f, black},
              {.099f, 0, 0, web}},
             true);
    loft<12>(stock,
             {{.028f, .044f, .017f, black, -.028f},
              {.086f, .056f, .016f, rubber, -.039f},
              {.1f, .056f, .012f, rust, -.046f},
              {.156f, .055f, .011f, web, -.047f},
              {.176f, .052f, .01f, web, -.044f},
              {.183f, 0, 0, black, -.044f}},
             true);
    for (float sign : {-1.f, 1.f}) {
        // Paired mechanical windows at the back of the standing breech.
        Frame rear = stock.shifted(sign * .016f, -.002f, -.074f);
        loft<16>(rear, {{-.005f, 0, 0, black},
                        {-.005f, .005f, .005f, spent > .5f ? black : tape},
                        {-.005f, .008f, .008f, black},
                        {-.005f, .011f, .011f, flare},
                        {-.003f, .013f, .013f, web},
                        {.001f, .014f, .014f, rubber}});
        // Twin hammer spurs with contrasting cocked indicators.
        Frame hammer = stock.shifted(sign * .032f, .018f, .004f);
        hammer = breakPitch(hammer, .49f * spent - .23f);
        loft<10>(hammer,
                 {{-.073f, 0, 0, black, .023f},
                  {-.072f, .011f, .006f, light, .023f},
                  {-.066f, .014f, .01f, spent > .5f ? rust : tape, .023f},
                  {-.052f, .014f, .009f, black, .019f},
                  {-.029f, .012f, .013f, web, .006f},
                  {.012f, .012f, .014f, rubber}},
                 true);
        Frame striker = stock.shifted(sign * .035f, 0, .099f);
        loft<12>(striker, {{0, .016f, .016f, black},
                           {.001f, .014f, .014f, black},
                           {.001f, .006f, .006f, rust},
                           {.002f, 0, 0, tape}});
        // A pressed sideplate and the inset screw of the hinge pintle.
        Frame panel{stock.at(sign * .061f, .001f, .024f), stock.z, stock.y, stock.x * sign};
        loft<16>(panel,
                 {{-.01f, .061f, .029f, black},
                  {.003f, .058f, .028f, web},
                  {.009f, .05f, .023f, black},
                  {.011f, .045f, .017f, rust},
                  {.011f, 0, 0, rubber}},
                 true);
        for (int n : {-1, 1}) {
            Frame stud = panel.shifted(n * .031f, 0, .011f);
            loft<8>(stud, {{0, .006f, .006f, web}, {.002f, .005f, .005f, tape}, {.002f, 0, 0, pewter}});
        }
        Frame pin{stock.at(sign * .047f, -.044f, .166f), stock.z, stock.y, stock.x * sign};
        loft<20>(pin, {{-.009f, .018f, .018f, web},
                       {.003f, .021f, .021f, web},
                       {.015f, .021f, .021f, rubber},
                       {.018f, .018f, .018f, tape},
                       {.019f, .013f, .013f, pewter},
                       {.019f, 0, 0, black}});
        loft<6>(pin, {{.018f, .01f, .01f, rubber}, {.021f, .01f, .01f, web}, {.022f, 0, 0, tape}});
    }
    // Thumb lever sweeps sideways to unlock the pair.
    Frame lock = breakTurn(stock.shifted(0, .041f, .062f), unlock * .78f);
    loft<12>(lock,
             {{-.105f, 0, 0, black, .012f},
              {-.1f, .012f, .006f, web, .012f},
              {-.09f, .016f, .007f, tape, .012f},
              {-.066f, .014f, .006f, pewter, .01f},
              {-.047f, .008f, .005f, rubber, .006f},
              {-.009f, .011f, .006f, web},
              {.014f, .013f, .007f, web},
              {.02f, 0, 0, black}},
             true);
}

void breakTubes(Frame breech) {
    constexpr vec3 blueSteel{.92f, 1, .6f}, brushed{1.96f, 1, .57f};
    // Each barrel has a recessed throat, turned breech collar, drawn tube
    // and a second hollow return surface at the muzzle.
    for (float sign : {-1.f, 1.f}) {
        Frame b = breech.shifted(sign * .035f, 0, 0);
        loft<20>(b, {{.083f, 0, 0, black},
                     {.082f, .025f, .025f, black},
                     {.003f, .025f, .025f, black},
                     {0, .026f, .026f, rust},
                     {0, .032f, .032f, tape},
                     {.003f, .0345f, .0345f, brushed},
                     {.017f, .0345f, .0345f, web},
                     {.021f, .034f, .034f, tape},
                     {.024f, .034f, .034f, black},
                     {.081f, .034f, .034f, blueSteel},
                     {.092f, .033f, .033f, web},
                     {.097f, .033f, .033f, brushed},
                     {.104f, .03f, .03f, black},
                     {.338f, .026f, .026f, blueSteel},
                     {.344f, .029f, .029f, web},
                     {.351f, .029f, .029f, brushed},
                     {.354f, .03f, .03f, black},
                     {.39f, .031f, .031f, rubber},
                     {.395f, .032f, .032f, brushed},
                     {.398f, .032f, .032f, tape},
                     {.402f, .031f, .031f, web},
                     {.413f, .031f, .031f, blueSteel},
                     {.415f, .029f, .029f, brushed},
                     {.415f, .022f, .022f, tape},
                     {.41f, .021f, .021f, rust},
                     {.29f, .021f, .021f, black},
                     {.29f, 0, 0, black}});
        for (int j = 0; j < 3; j++) {
            float t = .355f + j * .012f;
            loft<12>(b, {{t, .03f, .03f, black},
                         {t + .002f, .032f, .032f, web},
                         {t + .007f, .032f, .032f, blueSteel},
                         {t + .009f, .03f, .03f, black}});
        }
    }
    // A fitted beavertail curls up from the knuckle, with a bright tip
    // and a recessed black line above the checkered grip.
    loft<20>(breech,
             {{.032f, 0, 0, black, -.029f},
              {.052f, .042f, .014f, black, -.033f},
              {.066f, .047f, .024f, web, -.039f},
              {.092f, .05f, .024f, web, -.039f},
              {.099f, .053f, .023f, tape, -.039f},
              {.104f, .053f, .024f, black, -.04f},
              {.151f, .056f, .023f, rust, -.04f},
              {.214f, .057f, .02f, flare, -.039f},
              {.262f, .054f, .02f, rust, -.036f},
              {.276f, .051f, .019f, web, -.035f},
              {.282f, .05f, .018f, tape, -.034f},
              {.302f, .04f, .014f, web, -.029f},
              {.316f, .021f, .008f, black, -.022f},
              {.32f, 0, 0, black, -.02f}},
             true);
    for (float sign : {-1.f, 1.f}) {
        for (int i = 0; i < 5; i++) {
            float z = .138f + i * .022f;
            Frame cut = breech.shifted(sign * .055f, -.04f, z);
            quad(cut.at(0, -.013f, 0), cut.at(0, .014f, .011f), cut.at(0, .014f, .019f),
                 cut.at(0, -.013f, .008f), web);
        }
    }
    // Soldered rib, ventilated upper bridge and a luminous bead.
    loft<10>(breech,
             {{.001f, .01f, .018f, web},
              {.1f, .014f, .024f, web},
              {.398f, .016f, .016f, blueSteel},
              {.41f, 0, 0, web}},
             true);
    Frame rib = breech.shifted(0, .036f, 0);
    loft<8>(rib,
            {{.006f, .009f, .003f, web},
             {.015f, .013f, .005f, brushed},
             {.393f, .009f, .005f, black},
             {.405f, 0, 0, brushed}},
            true);
    for (int j = 0; j < 7; j++) {
        float t = .016f + j * .059f;
        loft<8>(rib,
                {{t, .008f, .009f, web, -.011f},
                 {t + .017f, .008f, .012f, blueSteel, -.011f},
                 {t + .019f, 0, 0, web, -.011f}},
                true);
    }
    loft<10>(rib.shifted(0, .01f, 0), {{.373f, 0, 0, black},
                                       {.376f, .007f, .008f, light},
                                       {.388f, .007f, .008f, tape},
                                       {.395f, 0, 0, web}});
}

void breakShell(Frame hull, bool fired) {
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

void doubleBarrel(Frame &gun, const Game &g, vec3 eye, float side, float shotFX, float cycle, bool third,
                  float &close) {
    auto ramp = [](float t, float lo, float hi) { return ease((t - lo) / (hi - lo)); };
    struct Action {
        Frame stock, breech;
    };
    const Frame aim = gun;
    auto pose = [&](float t) -> Action {
        auto rise = [&](float lo, float hi) { return ramp(t, lo, hi); };
        const float recoil = rise(0, .063f) - rise(.069f, .218f);
        const float open = rise(.09f, .215f) - rise(.75f, .825f);
        const float cant = rise(.034f, .208f) - rise(.721f, .916f);
        const float release = rise(.19f, .308f) - rise(.31f, .423f);
        const float catchDown = rise(.644f, .752f) - rise(.752f, .824f);
        const float snap = rise(.749f, .815f) - rise(.818f, .92f);
        const float settle = rise(.842f, .927f) - rise(.927f, 1.f);
        const float flightTime = sat((t - .33f) / .395f);
        const float toss = 4.f * flightTime * (1.f - flightTime);
        const float throwHeight = third ? .159f : .133f;
        Frame gunBody = aim.shifted(side * (third ? .029f + .11f * cant + .069f * toss
                                                  : -.015f * cant + .006f * toss + .013f * catchDown),
                                    -.006f * cant + .023f * recoil - .035f * release + throwHeight * toss -
                                        .022f * catchDown + .035f * snap - .009f * settle,
                                    -.043f * recoil - .021f * cant - .002f * toss - .022f * catchDown);
        gunBody = breakTurn(gunBody, side * (.058f * cant + .055f * toss));
        gunBody = breakRoll(gunBody, -side * (.033f + .66f * cant - .285f * toss - .14f * snap));
        gunBody = breakPitch(gunBody, .202f * recoil + .159f * cant - .121f * release + .21f * toss -
                                          .159f * catchDown + .161f * snap - .041f * settle);
        Frame hinge = gunBody.shifted(0, -.044f, .166f);
        Frame front = breakPitch(hinge, -1.08f * open);
        return {gunBody, front.shifted(0, .044f, -.066f)};
    };
    auto rise = [&](float lo, float hi) { return ramp(cycle, lo, hi); };
    const Action live = pose(cycle);
    const Frame &stock = live.stock, &breech = live.breech;
    breakReceiver(stock, side * (rise(.035f, .09f) - rise(.817f, .863f)),
                  rise(.005f, .06f) - rise(.15f, .214f));
    breakTubes(breech);
    for (float sign : {-1.f, 1.f}) {
        const float x = sign * .035f;
        // The shot has already left the bore when the hinge starts moving.
        Frame blast = aim.shifted(x, 0, .515f);
        blast.p = glm::mix(breech.at(x, 0, .415f), blast.p, rise(.062f, .135f));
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
            hull = breakPitch(breakTurn(hull, sign * 10.f * flight), (21.f + outward * 6.f) * flight);
            breakShell(hull, true);
        }
    }

    // One arm does the entire exchange. The glove opens on release, cups
    // both rounds, pushes on the heads, then falls back onto the grip.
    gun = stock;
    close = 1.f;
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
            breakShell(pair.shifted(sign * .035f, 0, 0), false);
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
