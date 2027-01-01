// The hood closes around the neck. Shell plates, optics and the hooked intake
// below use millimetres so adjoining panels can share their exact seams.
void helm(Frame f) {
    const vec3 crown = print(tape, signal, light, black);
    const vec3 shell = print(rubber, signal, tape, rubber);
    const vec3 rimBand = print(web, flare, light, stripe);
    loft<20>({f.p, f.x, f.z, f.y}, {{-.177f, .074f, .077f, black, -.015f},
                                    {-.158f, .093f, .092f, web, -.011f},
                                    {-.148f, .104f, .105f, black},
                                    {-.133f, .107f, .118f, stripe},
                                    {-.124f, .11f, .125f, rubber},
                                    {-.077f, .129f, .141f, rimBand, -.005f},
                                    {-.019f, .139f, .15f, print(black, light, black, rubber), -.006f},
                                    {.041f, .136f, .147f, shell, -.005f},
                                    {.096f, .12f, .135f, print(web, signal, light, black), -.013f},
                                    {.133f, .095f, .106f, shell, -.02f},
                                    {.159f, .057f, .072f, web, -.025f},
                                    {.17f, 0, 0, rubber, -.037f}});
    for (float side : {-1.f, 1.f}) {
        auto v = [&](float x, float y, float z) { return f.at(side * x * .001f, y * .001f, z * .001f); };
        auto facet = [&](vec3 a, vec3 b, vec3 c, vec3 ink) {
            vec3 n = unit(glm::cross(b - a, c - a), up);
            for (auto p : {a, b, c})
                triangles.push_back({p, n, ink});
        };
        // Layered vanes sweep backwards from the brow and taper into the slipstream.
        for (int i = 0; i < 3; i++) {
            float y = 51.f - i * 48.f, length = 222.f - i * 23.f;
            vec3 root = v(124, y + 29, 45), lower = v(129, y - 29, 23);
            vec3 ridge = v(157, y + 8, -65), tip = v(124 + i * 7, y + 76, -length);
            vec3 back = v(96, y + 58, -96);
            const vec3 vane = print(i == 1 ? flare : tape, light, i == 1 ? stripe : black, stripe);
            // Each side has one face up to the spine. Overlapping the same
            // triangle on both sides makes the trim flash as the head turns.
            facet(root, ridge, tip, vane);
            facet(lower, ridge, root, web);
            facet(lower, tip, ridge, i == 1 ? rust : web);
            facet(root, tip, back, print(black, tape, black, stripe));
            facet(back, tip, lower, print(rubber, light, black, stripe));
            facet(root, back, lower, web);
        }
        // Segmented skull plate and a vented ridge along the centreline.
        vec3 brow = v(0, 39, 164), corner = v(108, 83, 98), temple = v(145, 62, 18);
        vec3 crest = v(0, 152, 74), cap = v(80, 146, 54), rim = v(113, 137, -46);
        vec3 nape = v(0, 126, -164), ridge = v(0, 186, -32);
        quad(brow, corner, cap, crest, crown);
        quad(crest, cap, rim, ridge, crown);
        facet(corner, rim, cap, web);
        facet(corner, temple, rim, crown);
        facet(ridge, rim, nape, rimBand);
        quad(nape, rim, temple, v(94, 59, -148), shell);
        quad(v(0, 65, 154), v(16, 87, 144), v(24, 155, 72), v(0, 157, 73), black);
        quad(v(0, 157, 73), v(24, 155, 72), v(18, 184, -32), v(0, 191, -32), print(stripe, light, stripe, light));
        quad(v(0, 191, -32), v(18, 184, -32), v(12, 158, -104), v(0, 158, -104), print(rust, tape, stripe, stripe));
        facet(v(24, 155, 72), v(18, 184, -32), v(0, 172, 26), rust);
        // Amber visor cut into an uninterrupted charcoal socket. The white
        // reflection is inset from the edge to stay visible at title scale.
        vec3 inner = v(0, -29, 160), outer = v(105, -19, 116), ear = v(146, -22, 35);
        quad(brow, inner, outer, corner, black);
        quad(corner, outer, ear, temple, black);
        quad(v(5, 34, 168), v(102, 78, 111), v(123, 85, 79), v(24, 52, 162), rubber);
        quad(v(19, 22, 159), v(109, 61, 111), v(92, 13, 123), v(45, -2, 149), stripe);
        quad(v(34, 21, 155), v(97, 48, 122), v(81, 24, 132), v(48, 10, 150), light);
        quad(v(111, 58, 108), v(143, 56, 52), v(139, 38, 64), v(103, 34, 116), stripe);
        // Ivory cheeks divided by the peregrine's dark malar stripe.
        vec3 jaw = v(48, -129, 116), chin = v(0, -141, 125), cheek = v(122, -93, 72);
        vec3 tear = v(86, -103, 102), hinge = v(150, -2, 16);
        quad(inner, outer, tear, jaw, print(tape, light, tape, stripe));
        // Split from the off-centre jaw to the mouth. The other diagonal
        // puts both halves of the chin in the very same centre plane.
        quad(jaw, chin, v(0, -80, 155), inner, rubber);
        quad(outer, ear, cheek, tear, print(tape, stripe, tape, rubber));
        quad(ear, hinge, v(128, -94, 8), cheek, web);
        quad(v(70, 0, 140), v(105, 12, 119), v(99, -51, 116), v(76, -110, 111), black);
        for (int i = 0; i < 3; i++) {
            float h = -52.f - 16 * i;
            quad(v(35, h, 148 - i * 6), v(65, h + 9, 131 - i * 5), v(60, h, 134 - i * 5),
                 v(33, h - 9, 148 - i * 6), web);
        }
        Frame pivot{v(132, -4, 9), f.z, f.y, f.x * side};
        loft<12>(pivot, {{0, .054f, .054f, rubber},
                         {.018f, .052f, .052f, black},
                         {.023f, .043f, .043f, stripe},
                         {.025f, .034f, .034f, rust},
                         {.027f, .032f, .032f, black},
                         {.028f, 0, 0, rubber}});
        quad(v(161, 9, 23), v(161, 18, 8), v(161, -15, -6), v(161, -19, 5), light);
        // A hollow air scoop curls down to a dark, recurved beak tip.
        vec3 root = v(41, -27, 158), bevel = v(32, -55, 198), point = v(0, -117, 201);
        vec3 top = v(0, -3, 207), hook = v(0, -48, 235);
        facet(brow, root, top, flare);
        facet(brow, inner, root, rust);
        quad(root, bevel, hook, top, stripe);
        facet(bevel, point, hook, black);
        facet(root, v(0, -83, 162), bevel, rust);
        quad(root, v(0, -83, 162), v(0, -80, 125), v(48, -45, 134), rubber);
        facet(v(0, -83, 162), point, bevel, black);
        quad(v(0, 18, 190), v(8, 10, 188), v(7, -10, 214), v(0, -19, 220), light);
        facet(v(37, -25, 176), v(19, -16, 199), v(25, -35, 194), black);
    }
}
