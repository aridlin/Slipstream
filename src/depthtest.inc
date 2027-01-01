// The same ink surfaces must stay visible as the formation moves away
// from the world origin. Use the actual flight projection, GL buffer and
// shaders, including the hand pass, rather than a CPU depth approximation.
void verifyDepth() {
    constexpr int width = 864, height = 486, frames = 16;
    int bits = 0;
    SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &bits);
    std::cout << "Depth bits " << bits << " on " << glGetString(GL_RENDERER) << "\n";
    game.run.root = 0x71253u;
    act(Play);
    const auto fresh = game;
    std::vector<unsigned char> data(4 * width * height), reference;
    Mesh plate;
    int changed = 0, failures[4]{};
    auto clear = [&] {
        glUseProgram(world.prog);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    };
    auto read = [&] {
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Depth readback failed");
    };
    for (int step = 0; step < frames; ++step) {
        game = fresh;
        float z = step == 0 ? 0.f : -(4000.f + step * 1.125f);
        game.p.z += z;
        for (auto &deck : game.fleet) {
            deck.pose.p.z += z;
            deck.old.p.z += z;
            deck.base.z += z;
        }
        game.yaw = game.pitch = game.roll = 0;
        game.floor = -1;
        world.render(game, width, height, 0, false, 70);
        world.screenshot("work/depth-view-" + std::to_string(step) + ".png");
        clear();
        // Keep the relative pose exactly representable even far from zero.
        const vec3 origin = world.eye;
        glUniform3f(glGetUniformLocation(world.prog, "feet"), 0, 200, 0);
        world.jet(0, T(origin + vec3(0, 0, -23)) * X(.46f) * Y(-.45f), 0, 0, 0, 0);
        read();
        if (!step)
            reference = data;
        else
            for (size_t i = 0; i < data.size(); i += 4)
                if (data[i] != reference[i])
                    ++changed;
        world.screenshot("work/depth-jet-" + std::to_string(step) + ".png");

        // Parallel layers, both draw orders. On a tilted surface a layer 2 mm in
        // front must still cover the backing even with the opposite diagonal.
        const float distance[] = {4, 30, 120, 240};
        for (int test = 0; test < 4; ++test) {
            clear();
            float d = distance[test];
            auto layer = [&](float offset, float ink, int parity) {
                Vertex vertices[6];
                const vec3 corners[] = {
                    {-d, -d, -.28f * d}, {d, -d, .28f * d}, {d, d, .28f * d}, {-d, d, -.28f * d}};
                int i = 0;
                for (int k : {0, 1, 2, 2, 3, 0})
                    vertices[i++] = {corners[(k + parity) % 4] + vec3(0, 0, offset), {0, 0, 1}, {ink, -2, 0}};
                plate.upload(vertices, 6, true);
                world.draw(plate, T(origin + vec3(0, 0, -d)));
            };
            const bool frontFirst = (step & 1) != 0;
            layer(frontFirst ? .002f : 0.f, frontFirst ? 0 : 3, 0);
            layer(frontFirst ? 0.f : .002f, frontFirst ? 3 : 0, 1);
            read();
            for (int y = height / 3; y < 2 * height / 3; ++y)
                for (int x = width / 3; x < 2 * width / 3; ++x)
                    if (data[(y * width + x) * 4] > 150)
                        ++failures[test];
        }
    }
    std::cout << "Jet pixels changed vs origin " << changed << "\n";
    std::cout << "2 mm depth failures at 4/30/120/240 m per " << frames * (width / 3) * (height / 3)
              << " pixels";
    for (int count : failures)
        std::cout << " " << count;
    std::cout << "\n";
    if (changed > frames * 16)
        throw std::runtime_error("Jet changed with common translation");
    if (bits >= 24 && (failures[0] || failures[1] || failures[2] || failures[3]))
        throw std::runtime_error("Rear surface visible through ink");
}
