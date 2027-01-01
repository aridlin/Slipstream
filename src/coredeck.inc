struct CoreDeck : market::Sculpture {
    Mesh spine, breaker, live;
    CoreDeck() {
        using namespace market;
        constexpr Ink signal(2), rail(1.58f, .37f, 1);
        // The narrow raceway runs from the open iris to the upper breaker.
        // Match Breach::at limits and the moving contact plane at 2.83 m.
        box({0, 2.685f, .21f}, {3.29f, .27f, 11.1f}, soot);
        for (int j = -7; j <= 7; j++) {
            float z = .71f * j;
            box({0, 2.815f, z}, {2.84f, .03f, .67f}, j % 3 ? cotton : rail);
            if (j % 2 == 0)
                for (float s : {-1.f, 1.f}) {
                    vec3 a{0, 2.835f, z + .14f}, b{s * .81f, 2.835f, z - .19f}, v{0, 0, .18f};
                    panel(a, b, b + v, a + v, j == 4 ? signal : soot);
                }
        }
        for (float s : {-1.f, 1.f}) {
            box({s * 1.52f, 2.82f, .16f}, {.16f, .075f, 10.94f}, signal);
            for (int j = -2; j <= 2; j++) {
                float z = j * 2.35f;
                rod({s * 1.51f, .51f, z}, {s * 1.51f, 3.54f, z}, .084f, .064f, soot);
                rod({s * 1.5f, 1.05f, z}, {s * .44f, 2.67f, z}, .1f, .14f, rail);
                box({s * 1.52f, 3.21f, z}, {.17f, .22f, .17f}, signal);
            }
            rod({s * 1.51f, 3.54f, -4.76f}, {s * 1.51f, 3.54f, 4.76f}, .073f, .073f, soot);
            rod({s * 1.51f, 3.21f, -4.76f}, {s * 1.51f, 3.21f, 4.76f}, .027f, .027f, rail);
        }
        box({0, 3.39f, 5.25f}, {2.28f, 1.32f, .81f}, soot);
        box({0, 3.58f, 4.8f}, {1.98f, .79f, .13f}, rail);
        for (float s : {-1.f, 1.f}) {
            box({.96f * s, 3.45f, 4.75f}, {.21f, 1.07f, .15f}, cotton);
            rod({s * .5f, 3.58f, 4.75f}, {s * .5f, 3.58f, 4.58f}, .22f, .15f, soot);
        }
        flush(spine);
        for (float s : {-1.f, 1.f})
            rod({s * .5f, 0, 0}, {s * .5f, .47f, -.21f}, .092f, .076f, cotton);
        rod({-.68f, .47f, -.21f}, {.68f, .47f, -.21f}, .11f, .11f, signal);
        flush(breaker);
        for (int i = -3; i <= 3; i++)
            box({.22f * i, 4.f, 4.72f}, {.15f, .12f, .1f}, signal);
        flush(live);
    }
};
void drawCoreDeck(Renderer &r, const Game &g, const Enemy &h, const mat4 &m) {
    static CoreDeck deck;
    r.draw(deck.spine, m);
    float cut = h.boarded || g.bossDown ? g.breach.cut : 0;
    r.draw(deck.breaker, m * T({0, 3.58f, 4.58f}) * X(-2.16f * cut));
    if (cut < 1 && !g.bossDown)
        r.draw(deck.live, m);
}
