// All mechanisms share the simulation's per-hand cooldown, including
// overclock and rewind. The counter shows the same meshes at t = 1.
static float stroke(float t, float a, float b, float c, float d) {
    return ease((t - a) / (b - a)) * (1.f - ease((t - c) / (d - c)));
}
static Frame handle(Frame f, int kind, float t, float side, bool third) {
    // x is travel toward the centre of the view, roll is a wrist cant.
    // Pitch and bank settle at different times, with a little overtravel
    // on the latch. A shorter reach keeps the chase-view elbow bent.
    float x = 0, y = 0, z = 0, pitch = 0, roll = 0, yaw = 0;
    float lock = stroke(t, .73f, .84f, .86f, 1);
    if (kind == Riveter) {
        float ram = stroke(t, .025f, .18f, .21f, .66f);
        roll = .12f * ram - .054f * lock;
        pitch = .032f * ram - .037f * lock;
        x = .014f * ram;
    } else if (kind == RailLance) {
        float pull = stroke(t, .055f, .31f, .57f, .84f);
        float release = stroke(t, .34f, .65f, .73f, .91f);
        roll = .83f * pull - .15f * lock;
        pitch = .39f * pull - .21f * release;
        x = .073f * pull;
        y = .041f * release;
        z = -.05f * pull + .049f * lock;
        yaw = .17f * pull;
    } else if (kind == ArcCaster) {
        float gather = stroke(t, .08f, .34f, .44f, .83f);
        float cast = stroke(t, .38f, .675f, .71f, .89f);
        roll = -.68f * gather + .94f * cast;
        pitch = .35f * gather + .19f * cast - .078f * lock;
        yaw = -.14f * gather + .28f * cast;
        x = .098f * gather;
        y = .055f * cast;
        z = -.043f * gather + .068f * lock;
    } else if (kind == Harpoon) {
        float brace = stroke(t, .04f, .22f, .28f, .47f);
        float haul = stroke(t, .22f, .58f, .635f, .875f);
        roll = -.18f * brace + .98f * haul - .075f * lock;
        pitch = -.08f * brace + .47f * haul - .09f * lock;
        yaw = .23f * haul;
        x = .084f * haul;
        y = .05f * brace + .021f * haul;
        z = .075f * brace - .065f * haul + .04f * lock;
    } else if (kind == Flak) {
        float snap = stroke(t, .03f, .25f, .31f, .58f);
        float load = stroke(t, .19f, .46f, .58f, .84f);
        roll = .19f * snap - .68f * load + .18f * lock;
        pitch = .41f * snap - .17f * load + .055f * lock;
        x = .079f * load;
        y = .048f * load;
        z = -.05f * snap + .026f * lock;
        yaw = .23f * load;
    }
    f.p += (third ? .65f : 1.f) * (-side * x * f.x + y * f.y + z * f.z);
    return breakRoll(breakPitch(breakTurn(f, -side * yaw), pitch), -side * roll);
}

void rib(Frame f, float w, float h, float a, float b, vec3 mat) {
    loft<8>(f, {{a, 0, 0, black}, {a, w, h, mat}, {b, w, h, mat}, {b, 0, 0, mat}}, true);
}
void stud(Frame f, float radius, vec3 mat) {
    loft<10>(f, {{-.004f, 0, 0, black},
                 {-.004f, radius * .54f, radius * .54f, mat},
                 {-.002f, radius, radius, web},
                 {.009f, radius, radius, black}});
}
void linkBar(vec3 start, vec3 end, float r, vec3 mat) {
    auto shaft = bone(start, end, abs(unit(end - start).x) > .9f ? up : right);
    loft<6>(shaft, {{-.001f, r, r, mat}, {glm::distance(start, end) + .001f, r, r, mat}});
}

void collator(Frame f, float t, float side) {
    // An angled strip advances one pitch when the ram returns. The first
    // and last head travel inside the feed lips to hide the wrap.
    float press = stroke(t, .005f, .18f, .32f, .74f);
    Frame strip = breakRoll(f.shifted(-side * .049f, .002f, .132f), side * .72f);
    rib(strip.shifted(0, -.055f, 0), .012f, .070f, -.027f, .036f, rubber);
    rib(strip.shifted(0, -.12f, 0), .016f, .013f, -.03f, .038f, tape);
    float feed = ease((t - .27f) / .46f);
    for (int j = 0; j < 7; j++) {
        Frame nail = strip.shifted(-side * .01f, -.017f * (j + 1 - feed), 0);
        loft<8>(nail, {{-.031f, 0, 0, black},
                       {-.031f, .008f, .008f, stripe},
                       {-.024f, .008f, .008f, black},
                       {-.022f, .005f, .005f, tape},
                       {.031f, .005f, .005f, cloth},
                       {.053f, 0, 0, tape}});
    }
    for (float a : {-1.f, 1.f}) {
        Frame p = f.shifted(a * .041f, .047f, .073f);
        rib(p, .009f, .009f, -.051f, .154f, rubber);
        rib(p, .006f, .012f, -.035f, .138f, tape);
        rib(p, .013f, .014f, .037f - .068f * press, .101f - .068f * press, web);
    }
}
void lance(Frame g, float t) {
    float wide = stroke(t, .045f, .27f, .52f, .788f);
    float slam = stroke(t, .62f, .72f, .755f, .895f);
    Frame shuttle = g.shifted(0, 0, -.056f * wide + .018f * slam);
    loft<12>(g,
             {{-.082f, 0, 0, black},
              {-.081f, .056f, .032f, web},
              {-.067f, .061f, .037f, black},
              {-.059f, .062f, .038f, tape},
              {-.043f, .067f, .042f, web},
              {.112f, .065f, .043f, rubber},
              {.129f, .06f, .038f, flare},
              {.14f, .058f, .034f, black},
              {.172f, .019f, .019f, web},
              {.232f, .018f, .018f, light},
              {.237f, 0, 0, black}},
             true);
    for (float s : {-1.f, 1.f}) {
        rib(g.shifted(s * .051f, -.014f, 0), .018f, .027f, -.059f, .134f, web);
        rib(g.shifted(s * .061f, -.018f, 0), .013f, .009f, -.048f, .088f, stripe);
        stud(g.shifted(s * .043f, 0, -.083f), .009f, tape);
        Frame arm = breakTurn(shuttle.shifted(s * .043f, .01f, .044f), s * .166f * wide);
        rib(arm, .021f, .029f, 0, .443f, black);
        rib(arm.shifted(0, .026f, 0), .016f, .009f, .008f, .438f, tape);
        rib(arm.shifted(-s * .017f, 0, 0), .006f, .02f, .066f, .423f, t > .75f ? light : flare);
        for (int i = 0; i < 8; i++) {
            float z = .081f + i * .033f;
            vec3 hot = t > .18f + .076f * i ? (i % 2 ? stripe : tape) : web;
            rib(arm, .028f, .037f, z, z + .023f, hot);
            rib(arm, .0285f, .039f, z + .003f, z + .008f, black);
        }
        rib(arm, .024f, .031f, .394f, .413f, flare);
        rib(arm, .022f, .033f, .422f, .429f, stripe);
        rib(arm.shifted(0, .036f, 0), .005f, .011f, .408f, .438f, black);
    }
    // An open aperture on a telescopic carrier and a rear charge ladder.
    Frame sight = shuttle.shifted(0, .081f, .06f);
    rib(shuttle.shifted(0, .039f, 0), .016f, .019f, -.004f, .103f, rubber);
    loft<20>(sight, {{-.021f, .031f, .031f, black},
                     {-.021f, .037f, .037f, tape},
                     {-.017f, .042f, .042f, rubber},
                     {.021f, .042f, .042f, web},
                     {.027f, .037f, .037f, flare},
                     {.027f, .031f, .031f, black},
                     {-.021f, .031f, .031f, rubber}});
    rib(sight.shifted(0, -.023f, 0), .003f, .012f, -.011f, .012f, black);
    rib(sight.shifted(0, -.012f, 0), .004f, .003f, -.013f, -.01f, light);
    rib(g, .03f, .024f, -.087f, -.076f, black);
    for (int i = -2; i <= 2; ++i)
        rib(g.shifted(.01f * i, 0, 0), .003f, .016f - .002f * abs(i), -.09f, -.086f,
            t < .14f * (i + 3) ? web : (i == 2 ? stripe : light));
}

void caster(Frame g, float t, float side) {
    float spread = stroke(t, .033f, .21f, .49f, .755f);
    float spin = side * tau * ease((t - .065f) / .79f);
    float charge = ease((t - .3f) / .55f);
    loft<18>(g, {{-.081f, 0, 0, black},
                 {-.08f, .042f, .042f, black},
                 {-.052f, .058f, .058f, web},
                 {.053f, .061f, .061f, rubber},
                 {.079f, .071f, .071f, flare},
                 {.105f, .068f, .068f, tape},
                 {.164f, .042f, .042f, web},
                 {.238f, .017f, .017f, black},
                 {.264f, .014f, .014f, t > .69f ? light : flare},
                 {.284f, 0, 0, black}});
    // Opposed flywheels and an iris on the back of the generator.
    for (int j = 0; j < 2; j++) {
        float dir = j ? 1.f : -1.f;
        Frame disk =
            breakRoll(g.shifted(0, 0, -.054f + .062f * j + dir * .018f * spread), dir * spin + .19f * j);
        loft<18>(disk, {{-.013f, .035f, .035f, rubber},
                        {-.013f, .075f, .075f, black},
                        {-.007f, .081f, .081f, tape},
                        {.013f, .081f, .081f, rubber},
                        {.017f, .064f, .064f, web},
                        {.017f, .042f, .042f, black}});
        for (int i = 0; i < 9; i++) {
            Frame tab = breakRoll(disk, tau * i / 9);
            rib(tab.shifted(0, .074f, 0), .014f, .015f, -.015f, .015f, i % 3 ? web : flare);
            rib(tab.shifted(0, .061f, 0), .007f, .008f, -.017f, -.011f, i % 3 ? stripe : light);
        }
    }
    Frame hub = g.shifted(0, 0, -.081f);
    loft<16>(hub, {{-.01f, 0, 0, black},
                   {-.01f, .024f, .024f, charge > .9f ? light : stripe},
                   {-.009f, .031f, .031f, black},
                   {-.009f, .034f, .034f, tape},
                   {.036f, .039f, .039f, rubber}});
    for (int i = 0; i < 6; i++) {
        Frame iris = breakRoll(hub, spin + i * tau / 6);
        rib(iris.shifted(0, .019f + .012f * charge, 0), .008f, .015f, -.013f, -.009f, black);
    }
    std::array<vec3, 3> ends;
    for (int i = 0; i < 3; i++) {
        Frame arm = breakRoll(g, tau * i / 3 + spin * 2.f / 3);
        Frame bus = breakPitch(arm.shifted(0, .062f, .061f), .18f * spread);
        loft<10>(bus, {{.013f, 0, 0, black},
                       {.031f, .026f, .035f, web},
                       {.117f, .032f, .037f, rubber},
                       {.242f, .02f, .023f, tape, .023f},
                       {.285f, .012f, .015f, web, .019f},
                       {.332f, .014f, .014f, flare, -.011f},
                       {.34f, .017f, .017f, black, -.014f},
                       {.353f, .009f, .01f, light, -.018f},
                       {.356f, 0, 0, tape, -.019f}});
        for (int k = 0; k < 6; k++) {
            float z = .071f + .029f * k, rad = .039f - .001f * k;
            Frame coil = bus.shifted(0, .0036f * k, z);
            loft<12>(coil, {{0, .023f, .023f, black},
                            {.005f, rad, rad, web},
                            {.014f, rad, rad, t > .29f + .074f * k ? stripe : rust},
                            {.018f, .022f, .022f, black}});
        }
        ends[i] = bus.at(0, -.019f, .353f);
    }
    if (t > .18f && t < .86f) {
        int tick = int(t * 32);
        for (int k = 0; k < 3; k++) {
            vec3 p = ends[k];
            for (int j = 1; j <= 6; j++) {
                vec3 q = glm::mix(ends[k], ends[(k + 1) % 3], j / 6.f);
                if (j < 6)
                    q += .018f * (g.z * cosf(13.71f * j + tick) + g.x * sinf(tick - j * 2.7f) +
                                  g.y * cosf(tick + 4.1f * j));
                linkBar(p, q, .004f, j % 2 ? stripe : light);
                p = q;
            }
        }
    }
}

void winch(Frame g, float t, float side) {
    // The line first pays out, then winds in as the cocking carriage
    // gathers the spear. The two pawls open last, after the return.
    float out = ease(t / .18f) - ease((t - .265f) / .435f);
    float haul = stroke(t, .26f, .58f, .635f, .818f);
    float latch = stroke(t, .11f, .30f, .72f, .878f);
    loft<10>(g,
             {{-.076f, 0, 0, black},
              {-.074f, .046f, .037f, web},
              {-.058f, .056f, .044f, tape},
              {.092f, .056f, .044f, rust},
              {.116f, .05f, .042f, black},
              {.187f, .032f, .026f, cloth},
              {.19f, 0, 0, rubber}},
             true);
    // The pawl rides the rear inspection slot. Two bright stops and
    // exposed line make the draw length visible from behind the bow.
    rib(g, .04f, .027f, -.079f, -.073f, black);
    for (float a : {-1.f,1.f}) {
        stud(g.shifted(.032f*a,0,-.08f),.006f,tape);
        rib(g.shifted(0,.018f*a,0),.019f,.002f,-.081f,-.079f,stripe);
        rib(g.shifted(.049f*a,0,0),.01f,.024f,-.041f,.062f,web);
    }
    for (int i=0;i<5;i++)
        rib(g.shifted(.009f*(i-2),0,0),.003f,.011f,-.082f,-.079f,i < 5.f*(1.f-out) ? light : web);
    Frame wheel{g.at(0, -.013f, .157f), g.z, g.y, -g.x};
    loft<20>(wheel, {{-.079f, 0, 0, black},
                     {-.079f, .071f, .071f, black},
                     {-.066f, .081f, .081f, tape},
                     {-.06f, .055f, .055f, black},
                     {.06f, .055f, .055f, rubber},
                     {.066f, .081f, .081f, tape},
                     {.079f, .071f, .071f, web},
                     {.079f, 0, 0, black}});
    float rope = .062f - .008f * out;
    for (int k = -5; k <= 5; k++) {
        float z = k * .0108f;
        loft<18>(wheel, {{z - .006f, .05f, .05f, rubber},
                         {z, rope, rope, k % 3 ? tape : stripe},
                         {z + .006f, .052f, .052f, web}});
    }
    for (float a : {-1.f, 1.f}) {
        Frame hub = breakRoll(wheel.shifted(0, 0, .079f * a), out * 2 * tau);
        for (int i = 0; i < 5; i++) {
            Frame spoke = breakRoll(hub, i * tau / 5);
            rib(spoke.shifted(0, .039f, 0), .009f, .034f, -.009f, .009f, flare);
            rib(spoke.shifted(0, .059f, 0), .005f, .005f, -.013f, .013f, tape);
        }
        rib(hub, .021f, .021f, -.015f, .015f, black);
        rib(hub, .011f, .011f, -.019f, .019f, stripe);
        Frame runner = g.shifted(a * .028f, .049f, 0);
        rib(runner, .011f, .018f, -.024f, .445f, rubber);
        rib(runner.shifted(0, .016f, 0), .007f, .004f, .059f, .435f, tape);
        rib(runner, .019f, .025f, .326f - .22f * haul, .385f - .22f * haul, flare);
        stud(runner.shifted(0, 0, -.025f), .007f, stripe);
        Frame arm = breakTurn(runner.shifted(0, 0, .381f), a * (-.39f + .32f * latch));
        loft<8>(arm, {{-.147f, .006f, .009f, black},
                      {-.119f, .009f, .018f, tape},
                      {-.024f, .008f, .016f, web},
                      {.008f, .012f, .02f, flare},
                      {.009f, 0, 0, black}});
        linkBar(arm.at(0, 0, -.141f), g.at(0, .061f, .186f - .15f * haul), .0029f, cloth);
    }
    // A continuous cable from the drum through the guide eye to the head.
    vec3 guide = g.at(-side * .045f, .017f, .419f);
    vec3 foot = wheel.at(0, -rope, -.043f * cosf(tau * out));
    vec3 sag = glm::mix(foot, guide, .5f) - g.y * (.009f + .066f * out);
    linkBar(foot, sag, .0045f, tape);
    linkBar(sag, guide, .0045f, tape);
    stud(g.shifted(-side * .045f, .017f, .41f), .012f, stripe);
    if (t == 0 || t > .29f) {
        float slide = t == 0 ? 0.f : .205f * (1.f - ease((t - .46f) / .34f));
        Frame shaft = g.shifted(0, .069f - (.048f * slide / .205f), -slide);
        loft<8>(shaft, {{.103f, .012f, .012f, black},
                        {.473f, .012f, .012f, web},
                        {.493f, .029f, .029f, stripe},
                        {.507f, .031f, .031f, black},
                        {.52f, .025f, .026f, tape},
                        {.584f, 0, 0, light}});
        linkBar(shaft.at(0, 0, .49f), guide, .0045f, web);
        for (float a : {-1.f, 1.f}) {
            Frame barb = breakTurn(shaft.shifted(0, 0, .529f), a * (.74f - .54f * latch));
            loft<6>(barb, {{-.089f, 0, 0, black},
                           {-.051f, .012f, .014f, tape},
                           {-.033f, .016f, .016f, flare},
                           {.012f, .006f, .006f, black}});
        }
    }
}

void scatter(Frame g, float t, float side) {
    // A five-round cylinder steps as the spent cup kicks out. Petals are
    // independent hinged facets, so the open gaps expose the inner bell.
    float open = stroke(t, .013f, .265f, .43f, .68f);
    float load = stroke(t, .13f, .365f, .57f, .805f);
    float index = ease((t - .29f) / .394f);
    Frame drum = breakRoll(g.shifted(-side * .045f, 0, -.037f * load), side * tau * index / 5);
    loft<20>(drum, {{-.071f, 0, 0, black},
                    {-.07f, .076f, .076f, web},
                    {-.06f, .084f, .084f, black},
                    {-.053f, .084f, .084f, flare},
                    {.093f, .083f, .083f, rubber},
                    {.108f, .084f, .084f, stripe},
                    {.123f, 0, 0, black}});
    for (int i = 0; i < 5; i++) {
        Frame cell = breakRoll(drum, i * tau / 5).shifted(0, .051f, 0);
        // Keep the outside diameter and clear the neighbouring chambers
        // at the inner corners of the five rear faces.
        rib(cell.shifted(0, .006f, 0), .027f, .029f, -.073f, .091f, web);
        rib(cell, .025f, .025f, -.076f, -.069f, black);
        if (i == 0 && t > .15f && t < .49f)
            continue;
        float seat = i == 0 && t >= .49f ? .078f * (1 - ease((t - .49f) / .213f)) : 0;
        Frame cap = cell.shifted(0, 0, -.08f - seat);
        loft<12>(cap, {{0, 0, 0, black},
                       {0, .017f, .017f, stripe},
                       {.004f, .021f, .021f, tape},
                       {.009f, .021f, .021f, black},
                       {.09f, .02f, .02f, flare}});
        stud(cap, .008f, black);
    }
    rib(drum, .021f, .021f, -.086f, -.071f, black);
    stud(drum.shifted(0, 0, -.087f), .014f, tape);
    if (t > .15f && t < .81f) {
        float a = (t - .15f) / .66f;
        Frame cup = breakPitch(
            breakTurn(g.shifted(-side * (.045f + .24f * a), .051f + a * (.52f - .92f * a), -.08f - .36f * a),
                      side * 5 * a),
            4 * a);
        loft<12>(cup, {{0, 0, 0, black},
                       {0, .022f, .022f, tape},
                       {.009f, .023f, .023f, black},
                       {.012f, .02f, .02f, flare},
                       {.079f, .02f, .02f, rust},
                       {.079f, .016f, .016f, tape},
                       {.019f, .016f, .016f, black},
                       {.019f, 0, 0, web}});
    }
    Frame bell = g.shifted(0, 0, -.053f * open);
    loft<20>(bell, {{.084f, .043f, .047f, black},
                    {.132f, .079f, .082f, web},
                    {.156f, .085f, .085f, flare},
                    {.177f, .085f, .085f, rubber},
                    {.207f, .065f, .065f, cloth},
                    {.30f, .092f, .092f, web},
                    {.328f, .096f, .096f, black},
                    {.328f, .085f, .085f, tape},
                    {.209f, .037f, .037f, black},
                    {.208f, 0, 0, black}});
    for (int i = 0; i < 10; i++) {
        Frame petal = breakPitch(breakRoll(bell, tau * i / 10).shifted(0, .071f, .179f), .23f + .29f * open);
        loft<8>(petal,
                {{0, .021f, .013f, rubber},
                 {.032f, .024f, .013f, web},
                 {.133f, .032f, .012f, i % 2 ? rust : flare},
                 {.14f, .034f, .015f, black},
                 {.158f, .034f, .015f, tape},
                 {.171f, .033f, .012f, rubber},
                 {.171f, 0, 0, black}},
                true);
        rib(petal.shifted(0, .011f, 0), .006f, .005f, .017f, .103f, i % 2 ? web : stripe);
        stud(petal, .007f, tape);
    }
}

void beltDrive(Frame gun, const Game &g) {
    // Indexed links bend over the inlet. A counterweight revolves inside
    // the rear window as the rotor winds down after the trigger is released.
    float phase = (g.rotaryClock % 8) / 8.f;
    float heat = g.rotorHeat;
    Frame axis = breakRoll(gun.shifted(0, 0, -.184f), -g.spin);
    loft<16>(axis, {{-.018f, 0, 0, web},
                    {-.018f, .047f, .047f, black},
                    {-.013f, .061f, .061f, tape},
                    {-.006f, .065f, .065f, web},
                    {.028f, .063f, .063f, rubber}});
    for (int i = 0; i < 6; i++) {
        Frame weight = breakRoll(axis, i * tau / 6);
        rib(weight.shifted(0, .035f, 0), .008f, .016f, -.02f, -.016f, i % 2 ? flare : tape);
        Frame vent = breakPitch(breakRoll(gun, i * tau / 6).shifted(0, .093f, -.115f), .24f * heat);
        rib(vent, .022f, .008f, 0, .134f, black);
        rib(vent.shifted(0, .008f, 0), .016f, .004f, .017f, .111f, heat > .69f ? stripe : rust);
    }
    stud(axis.shifted(0, 0, -.018f), .016f, heat > .7f ? light : stripe);
    rib(gun.shifted(-.084f, 0, -.038f), .048f, .072f, -.058f, .129f, black);
    for (int j = 0; j < 12; j++) {
        float u = j - phase;
        Frame round =
            gun.shifted(-.085f - .026f * u, -.0031f * u * u + .007f * heat * sinf(1.44f * u + g.spin), 0);
        loft<8>(round, {{-.044f, 0, 0, black},
                        {-.044f, .012f, .012f, tape},
                        {-.039f, .013f, .013f, black},
                        {-.036f, .012f, .012f, flare},
                        {.039f, .011f, .011f, rust},
                        {.068f, 0, 0, tape}});
        rib(round, .017f, .014f, -.024f, .014f, web);
    }
}
