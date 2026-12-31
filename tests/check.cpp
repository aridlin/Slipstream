#include "flight.hpp"
#include <cassert>
#include <cstdio>
static void check(bool heli, vec3 start, vec3 finish, bool catchExpected, bool low = false) {
    Game g;
    g.fleet.emplace_back();
    auto &d = g.fleet[0];
    d.style = heli ? -1 : 0;
    d.old = d.at(0);
    d.pose = d.at(timestep);
    g.time = timestep;
    g.floor = -1;
    g.p = d.pose.world(finish);
    g.velocity = {0, -7, -19};
    g.speed = 19;
    g.contacts(d.old.world(start));
    printf("%s strike y=%.1f, %d flags, caught %d\n", heli ? "load" : "jet", start.y, g.flags, g.mantle);
    assert((g.mantle >= 0) == catchExpected);
    if (low)
        assert(g.flags & Bump);
    if (catchExpected) {
        float begin = d.pose.local(g.p).y;
        assert(abs(g.hook.y - finish.y) < .001f);
        if (start.y > -.6f)
            assert(g.gripDuration < .10f);
        for (int k = 0; k < 57 && g.mantle >= 0; k++) {
            g.tick({});
            assert(d.pose.local(g.p).y >= begin - .0001f);
        }
        assert(-g.velocity.z > 14);
        assert(g.floor == 0 && g.mantle == -1 && g.charged);
    }
}
int main() {
    Game idle;
    idle.generate(7, 1);
    for (int j = 0; j < 800; j++) {
        idle.tick({});
        assert(idle.floor == 0);
        assert(!(idle.flags & Touch));
    }
    assert(idle.p.z < -350 && idle.elapsed == 0);
    check(1, {0, -.17f, 3.98f}, {0, -.21f, 3.83f}, true);
    check(1, {0, -1.2f, 3.98f}, {0, -1.26f, 3.83f}, true);
    check(1, {0, -2.62f, 4.0f}, {0, -2.67f, 3.88f}, false, true);
    check(0, {7, -2.4f, 3.67f}, {7, -2.45f, 3.54f}, true);
    check(0, {2, -1.84f, 12.58f}, {2, -1.87f, 12.4f}, true);
    check(0, {2, -2.57f, 12.68f}, {2, -2.59f, 12.52f}, false, true);
    check(0, {5.28f, -4.f, -.29f}, {5.28f, -4.05f, -.45f}, false, true);
    for (int m = 0; m < 3; m++) {
        int skipped = 0;
        float best = 100;
        for (int s = 0; s < 400; s++) {
            Game g;
            g.generate(s, m);
            assert(int(g.fleet.size()) == 10 + 4 * m);
            for (auto &d : g.fleet)
                for (int j = 0; j < 20; j++) {
                    auto t = d.at(j * .31f);
                    assert(t.v.z < -65);
                    vec3 front = t.rot * vec3(0, 0, -1);
                    assert(glm::dot(front, glm::normalize(t.v)) > .998f);
                }
            for (int j = 0; j < int(g.fleet.size()) - 1; j++) {
                auto &a = g.fleet[j];
                auto &b = g.fleet[j + 1];
                float sep =
                    a.base.z - b.base.z - (a.compact() ? 2.45f : 10.45f) - (b.compact() ? 2.4f : 10.4f);
                best = std::min(best, sep);
                if (sep > 29)
                    skipped++;
            }
        }
        printf("mode %d smallest gap %.1f, over 29m %d\n", m, best, skipped);
        assert(!skipped);
    }
    puts("Contact and path tests passed");
}
