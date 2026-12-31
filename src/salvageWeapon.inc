// A collapsible launcher from the same workshop as the riveter. The inner
// tube travels into its jacket and the sight folds as the player stows it.
void launcherBody(Frame gun, const Game &g, vec3 eye) {
    auto band = [&](Frame f, float a, float b, float w, float h, vec3 ink) {
        loft<10>(f, {{a, 0, 0, black}, {a, w, h, ink}, {b, w, h, ink}, {b, 0, 0, ink}}, true);
    };
    float fold = g.summon > 0 ? ease((g.summon / Game::summonTime - .38f) / .33f)
                              : 1 - ease((g.rocketFX - .073f) / .145f);
    Frame grip{gun.at(0, 0, .009f), gun.x, gun.z, -gun.y};
    loft<10>(grip,
             {{.033f, .027f, .051f, web},
              {.085f, .029f, .038f, rubber, -.004f},
              {.187f, .025f, .036f, black, -.029f},
              {.195f, .031f, .039f, flare, -.029f},
              {.2f, .032f, .037f, web, -.029f},
              {.2f, 0, 0, black, -.029f}},
             true);
    band(grip.shifted(0, .071f, 0), .052f, .113f, .01f, .009f, rubber);
    band(gun.shifted(0, -.106f, 0), .016f, .085f, .012f, .008f, web);
    if(g.run.airburst) {
        auto socket = gun.shifted(.071f,.086f,-.022f);
        band(socket,-.097f,.072f,.043f,.042f,black);
        band(socket,-.08f,.042f,.045f,.044f,flare);
        band(socket,-.1f,-.096f,.028f,.028f,tape);
        band(socket,-.103f,-.099f,.017f,.017f,g.airburstQueued?light:rust);
        for(int i=0;i<3;i++) band(socket,-.05f+.028f*i,-.039f+.028f*i,.049f,.048f,web);
    }
    // Flared exhaust bell, corrugated heat shield and reinforced breech.
    loft<24>(gun, {{-.564f, .109f, .109f, black},
                   {-.56f, .117f, .117f, tape},
                   {-.546f, .117f, .117f, rubber},
                   {-.538f, .108f, .108f, web},
                   {-.428f, .071f, .071f, black},
                   {-.422f, .073f, .073f, flare},
                   {-.325f, .073f, .073f, web},
                   {-.319f, .081f, .081f, black},
                   {-.303f, .081f, .081f, stripe},
                   {-.296f, .078f, .078f, rubber},
                   {-.087f, .077f, .077f, rust},
                   {-.083f, .083f, .083f, black},
                   {-.063f, .083f, .083f, tape},
                   {-.057f, .079f, .079f, black},
                   {.124f, .078f, .078f, cloth},
                   {.134f, .082f, .082f, rubber},
                   {.154f, .082f, .082f, flare},
                   {.162f, .077f, .077f, black},
                   {.162f, .054f, .054f, web}});
    for (int k = 0; k < 8; ++k) {
        float z = -.288f + .0247f * k;
        loft<24>(gun, {{z, .077f, .077f, black},
                       {z + .004f, .082f, .082f, rubber},
                       {z + .019f, .082f, .082f, k % 3 == 0 ? web : rubber},
                       {z + .022f, .077f, .077f, black}});
    }
    Frame muzzle = gun.shifted(0, 0, .421f - .15f * fold);
    loft<20>(muzzle, {{-.33f, .061f, .061f, black},
                      {-.11f, .061f, .061f, web},
                      {-.105f, .066f, .066f, tape},
                      {-.042f, .066f, .066f, flare},
                      {-.035f, .069f, .069f, rubber},
                      {-.025f, .073f, .073f, tape},
                      {-.008f, .073f, .073f, black},
                      {0, .069f, .069f, web},
                      {0, .056f, .056f, black},
                      {-.1f, .056f, .056f, rubber}});
    if (g.summon > 0) {
        // The round travels with the tube until the exact simulation tick
        // on which the separate projectile takes over.
        loft<18>(muzzle, {{-.03f, .043f, .043f, black},
                          {.017f, .045f, .045f, rubber},
                          {.021f, .046f, .046f, tape},
                          {.048f, .045f, .045f, web},
                          {.128f, .083f, .083f, rust},
                          {.148f, .084f, .084f, black},
                          {.153f, .083f, .083f, stripe},
                          {.174f, .082f, .082f, tape},
                          {.329f, .024f, .024f, flare},
                          {.351f, .022f, .022f, black},
                          {.369f, .014f, .014f, stripe},
                          {.374f, 0, 0, tape}});
    }
    for (float side : {-1.f, 1.f}) {
        Frame rail = gun.shifted(side * .071f, 0, 0);
        band(rail, -.026f, .107f, .017f, .036f, black);
        band(rail.shifted(.012f * side, 0, 0), -.023f, .102f, .011f, .023f, rubber);
        for (int k = 0; k < 3; ++k) {
            Frame lamp = rail.shifted(side * .024f, .005f, .036f * k - .006f);
            float a = .013f * side;
            quad(lamp.at(0, -.014f, -a), lamp.at(0, .014f, 0), lamp.at(0, .014f, .018f),
                 lamp.at(0, -.014f, .018f - a), g.run.loaded || k < g.run.scrap ? tape : stripe);
        }
    }
    // Hinged vanes on the extending tube lock just before the catch.
    // The backwash kicks them further out, then pulls them into the sleeve.
    const float sweep = (1.f-fold) * (.145f + .38f*stroke(g.rocketFX,.16f,.24f,.33f,.42f));
    for (int i=0;i<6;i++) {
        Frame fin = breakPitch(breakRoll(muzzle,tau*(i+.5f)/6).shifted(0,.065f,-.044f), -sweep);
        loft<8>(fin, {{-.104f,0,0,black},{-.088f,.012f,.008f,web},{-.072f,.016f,.009f,tape},
                     {-.024f,.013f,.009f,rubber},{-.006f,.012f,.011f,flare},{0,0,0,black}},true);
        band(fin.shifted(0,.009f,0),-.069f,-.029f,.006f,.002f,stripe);
    }
    // Offset iron ring. The notch stays open against a white sky.
    float turn = fold * 1.35f;
    vec3 shaft = gun.y * cosf(turn) + gun.z * sinf(turn);
    Frame stem{gun.at(.048f, .047f, -.015f), gun.x, gun.z * cosf(turn) - gun.y * sinf(turn), shaft};
    band(stem, 0, .083f, .014f, .011f, web);
    Frame ring{stem.at(0, 0, .082f), stem.x, shaft, stem.y};
    loft<28>(ring, {{-.014f, .033f, .033f, rubber},
                    {-.014f, .038f, .038f, stripe},
                    {-.013f, .043f, .043f, black},
                    {.015f, .043f, .043f, web},
                    {.017f, .037f, .037f, tape},
                    {.016f, .033f, .033f, black},
                    {-.014f, .033f, .033f, rubber}});
    band(ring.shifted(0, -.022f, 0), -.011f, .01f, .003f, .012f, rubber);
    band(ring.shifted(0, -.009f, 0), -.012f, .012f, .002f, .003f, light);
    // A short expanding star of propellant leaves the centre clear.
    float hot = ease((g.rocketFX - .324f) / .085f);
    if (hot > 0) {
        vec3 view = unit(eye - muzzle.p);
        for (int k = 0; k < 12; k++) {
            float a = k * tau / 12.f;
            vec3 along = muzzle.x * cosf(a) + muzzle.y * sinf(a), tangent = unit(glm::cross(view, along));
            vec3 root = muzzle.p + along * .066f;
            vec3 end = root + (.16f + .048f * cosf(k * 2.7f)) * hot * along + .124f * hot * muzzle.z;
            float w = .017f * hot;
            quad(root - tangent * w, root + tangent * w, end + tangent * w * .05f, end - tangent * w * .05f,
                 k % 2 ? light : stripe);
        }
    }
}

#include "portal.inc"
