#include "flight.hpp"
#include "formation.hpp"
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
    Input hands;
    hands.grab = true;
    g.contacts(d.old.world(start), hands);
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
            hands.fire = true;
            g.tick(hands);
            assert(d.pose.local(g.p).y >= begin - .0001f);
        }
        assert(-g.velocity.z > 14);
        assert(g.floor == 0 && g.mantle == -1 && g.charged);
    }
}
// Banked fuselage, tail shoulder and wing-to-body transitions. A body
// staying in contact for several ticks must never gain horizontal energy.
static Game banked(float bank) {
    Game g;
    g.fleet.resize(2);
    auto &d = g.fleet.front();
    d.side = bank * 10.f;
    d.phase = 1.57079633f;
    d.old = d.pose = d.at(0);
    g.fleet[1].base = {0, 0, -200};
    g.fleet[1].old = g.fleet[1].pose = g.fleet[1].at(0);
    return g;
}
static void curvedContact() {
    int touches = 0;
    for (float bank : {-.44f, 0.f, .44f})
        for (float side : {-1.f, 1.f})
            for (float z : {-12.5f, -11.f, -5.f, 0.f, 6.9f, 7.85f, 10.f})
                for (bool on : {false, true}) {
                    Game g = banked(bank);
                    auto &plane = g.fleet.front();
                    float x = side * (on ? .1f : 1.14f);
                    float y = on ? roof(0, x, z) : -.2f;
                    g.p = plane.pose.world({x, y, z});
                    g.floor = on ? 0 : -1;
                    g.velocity = on ? vec3(side * 15.f, 0, 15.f) : vec3(side * -3.f, -5.f, 0);
                    for (int j = 0; j < 104 && !g.dead; j++) {
                        vec3 prev = plane.pose.local(g.p);
                        float speed = glm::length(vec2(g.velocity.x, g.velocity.z));
                        g.tick({});
                        vec3 q = plane.pose.local(g.p);
                        assert(g.mantle < 0 && g.velocity.y <= 0);
                        assert(glm::length(vec2(g.velocity.x, g.velocity.z)) <= speed + .001f);
                        assert(q.y <= prev.y + .146f);
                        if (g.floor == 0)
                            assert(abs(roof(0, q.x, q.z) - q.y) < .005f);
                        touches += (g.flags & Bump) != 0;
                    }
                }
    assert(touches > 0);
}

// Replays of ungripped contacts. The head and boots must stay outside
// every solid interval, even where an engine sits underneath a wing.
static void sweptContacts() {
    struct Path {
        int style;
        float bank;
        vec3 foot, velocity;
    };
    const Path paths[] = {
        {0, -.383f, {-.411f, -.039f, 9.494f}, {12.861f, -19.823f, -7.04f}},  // fin base
        {0, .159f, {5.504f, -1.581f, -3.464f}, {-21.52f, -25.622f, .1f}},    // exposed engine
        {0, -.359f, {4.744f, -3.362f, .763f}, {25.541f, 9.545f, 2.727f}},    // rising under wing
        {0, -.247f, {4.961f, -2.562f, 11.998f}, {14.331f, 6.671f, -3.006f}}, // underside of tail
        {3, .364f, {-4.914f, -.788f, 7.394f}, {5.779f, -9.717f, -5.015f}},   // nacelle to wing seam
        {3, -.428f, {-1.25f, -3.558f, 6.992f}, {23.903f, 3.286f, -15.859f}},
        {-1, -.144f, {3.055f, -3.479f, 3.749f}, {7.643f, -4.823f, -14.965f}},
        {4, .06f, {-4.125f, -.662f, 2.832f}, {19.745f, -8.536f, 2.889f}},
        {6, .08f, {.4f, -.89f, 5.f}, {0, -14, 0}}};
    for (auto path : paths)
        for (float side : {-1.f, 1.f}) {
            auto g = banked(side * path.bank);
            auto &d = g.fleet.front();
            d.style = path.style;
            d.old = d.pose = d.at(0);
            vec3 mirror{side, 1, 1};
            g.p = d.pose.world(path.foot * mirror);
            g.velocity = path.velocity * mirror;
            g.floor = -1;
            bool contact = false;
            for (int j = 0; j < 40 && !g.dead; ++j) {
                g.tick({});
                assert(g.mantle < 0 && !g.grabs);
                contact |= (g.flags & (Touch | Bump)) != 0;
                vec3 q = d.pose.local(g.p);
                auto c = profile(d.hull(), q.x, q.z);
                for (int k = 0; k < c.n; ++k)
                    assert(q.y >= c.parts[k].hi - .004f || q.y + 1.79f <= c.parts[k].lo + .004f);
            }
            assert(contact);
        }
    // A sustained drop onto the engine must settle, not merely slow down.
    for (int style : {0, 3}) {
        auto g = banked(0);
        auto &d = g.fleet.front();
        d.style = style;
        vec3 foot = style == 0 ? vec3(5.28f, -1.5f, -4.1f) : vec3(4.85f, -.45f, 8.2f);
        g.p = d.pose.world(foot);
        g.floor = -1;
        g.velocity.y = -25;
        for (int j = 0; j < 100; j++)
            g.tick({});
        assert(g.floor == 0 && !g.grabs && !g.dead);
        auto q = d.pose.local(g.p);
        auto c = profile(d.hull(), q.x, q.z);
        assert(c.n == 1 && abs(c.parts[0].hi - q.y) < .003f);
    }
}

static void movingTakeoff() {
    Game g = banked(.33f);
    auto &plane = g.fleet.front();
    vec3 foot{.44f, roof(0, .44f, -.2f), -.2f};
    g.p = plane.pose.world(foot);
    Input i;
    i.jump = true;
    g.tick(i);
    vec3 travel = g.p - plane.pose.world(foot);
    assert(g.floor < 0 && (g.flags & Leap));
    assert(abs(travel.x) < .001f && abs(travel.z) < .001f);
    assert(abs(travel.y - (10.4f - 23.f * timestep) * timestep) < .001f);
}
static void panelHold() {
    Game g = banked(.13f);
    g.boxCraft = 0;
    g.boxBase = {0, 0, -6.6f};
    auto &plane = g.fleet.front();
    g.p = plane.pose.world({1.02f, roof(0, 1.02f, (-6.6f)), (-6.6f)});
    g.tick({});
    assert(g.nearBox() && g.mantle < 0);
    Input hand;
    hand.grab = true;
    for (int j = 0; j < 90; j++)
        g.tick(hand);
    assert(g.mantle == 0 && g.atBox && !g.pulling && g.floor < 0);
    vec3 q = plane.pose.local(g.p);
    assert(q.x > 2.32f && abs(q.z - (-6.6f)) < .01f);
    assert(profile(0, q.x, q.z).n == 0);
    hand.fire = true;
    for (int j = 0; j < 70; j++)
        g.tick(hand);
    assert(g.mantle < 0 && g.floor == 0 && g.nearBox() && g.grabs == 1);
    g.tick({});
    hand.fire = false;
    for (int j = 0; j < 80; j++)
        g.tick(hand);
    assert(g.grabs == 2 && g.atBox);
    g.tick({});
    assert(g.mantle < 0 && g.floor < 0 && !g.atBox && g.velocity.x > 0);

    // Grab a neighbouring section and traverse to the hatch one-handed.
    Game h = banked(0);
    h.boxCraft = 0;
    h.boxBase = {0, 0, -6.6f};
    auto &d = h.fleet.front();
    d.update(timestep);
    h.time = timestep;
    h.floor = -1;
    h.yaw = 1.57079633f;
    h.velocity = {-12, -6, 0};
    h.p = d.pose.world({2.05f, -1.52f, (-6.6f) + 1.45f});
    h.contacts(d.old.world({2.18f, -1.48f, (-6.6f) + 1.45f}), hand);
    assert(h.mantle == 0 && !h.atBox);
    hand.x = 1;
    for (int j = 0; j < 95; j++)
        h.tick(hand);
    assert(h.atBox && h.mantle == 0 && !h.pulling);
    assert(abs(d.pose.local(h.p).z - (-6.6f)) < .02f);
}

static Game cargo(vec3 q, bool aboard = false) {
    Game g;
    g.fleet.emplace_back();
    auto &plane = g.fleet.back();
    plane.style = 5;
    plane.old = plane.pose = plane.at(0);
    g.p = plane.pose.world(q);
    g.floor = aboard ? 0 : -1;
    return g;
}

static void extraction() {
    // A real running jump over the painted stripe must be enough. An air
    // dash can cross the same line without touching the ramp at all.
    for (bool jump : {true, false}) {
        auto g = cargo({0, jump ? 0.f : 2.4f, 6.f}, jump);
        g.velocity.z = -15.5f;
        Input i;
        i.jump = jump;
        i.dash = !jump;
        i.f = 1;
        for (int j = 0; j < 90 && !g.won; j++) {
            g.tick(i);
            i.jump = i.dash = false;
        }
        vec3 q = g.fleet.back().pose.local(g.p);
        assert(g.won && !g.dead && g.floor < 0 && q.y > 1.f && q.z > 1.2f && q.z <= 1.5f);
    }

    auto outside = cargo({6, 2.4f, 4});
    auto below = cargo({0, -2.62f, 4});
    auto roofRun = cargo({0, 9.f, 4});
    Input forward;
    forward.f = 1;
    for (Game *test : {&outside, &below, &roofRun}) {
        auto &g = *test;
        g.velocity.z = -15.5f;
        g.velocity.y = -4;
        for (int j = 0; j < 60; j++)
            g.tick(forward);
        vec3 q = g.fleet.back().pose.local(g.p);
        assert(!g.won && q.z < 1.5f);
    }
    assert(roofRun.floor == 0 && roofRun.fleet[0].pose.local(roofRun.p).y > 7);
    for (int j = 0; j < 175; j++)
        roofRun.tick(forward);
    assert(!roofRun.won && !roofRun.dead && roofRun.floor == 0 &&
           roofRun.fleet[0].pose.local(roofRun.p).z < -18.f);
    // Stop against the cabin walls, closed bulkhead and curved overhead.
    auto side = cargo({3.62f, 0, 3.f}, true);
    Input strafe;
    strafe.x = 1;
    bool stopped = false;
    for (int j = 0; j < 90; ++j) {
        side.tick(strafe);
        stopped |= side.flags & Bump;
        assert(side.floor == 0 && !side.won && side.fleet[0].pose.local(side.p).x <= 3.85f);
    }
    assert(stopped);
    auto wall = cargo({0, 1.8f, -6.7f});
    wall.velocity = {0, 0, -31};
    auto &plane = wall.fleet.front();
    plane.update(timestep);
    wall.p = plane.pose.world({0, 1.8f, -6.7f});
    wall.contacts(plane.old.world({0, 1.8f, -6.49f}));
    assert((wall.flags & Bump) && wall.velocity.z >= -.01f && wall.fleet[0].pose.local(wall.p).z > -6.7f);
    auto high = cargo({0, 4.27f, 3.f});
    high.velocity.y = 14;
    high.tick({});
    assert((high.flags & Bump) && !high.won && high.velocity.y < 0);
}

// Cover every campaign station including the link into and out of each fork.
// campaign.cpp separately plays the physical routes with and without SLIP_UPPER.
static void formations() {
    for (int difficulty = 0; difficulty < 3; ++difficulty)
        for (unsigned seed = 0; seed < 80; ++seed) {
            Run run;
            run.begin(seed, {});
            int forks = 0;
            float top = 0, bottom = 0, drift = 0;
            for (run.stage = 1; run.stage <= stages; ++run.stage) {
                Game g;
                g.stage(run, difficulty);
                auto &fleet = g.fleet;
                assert(fleet.back().style == 5 && g.dist == -fleet.back().base.z);
                top = max(top, fleet.back().base.y);
                bottom = min(bottom, fleet.back().base.y);
                drift = max(drift, abs(fleet.back().base.x));
                int climbs = 0, wings = 0;
                for (int first = 0; first + 1 < int(fleet.size());) {
                    int end = formation::rowEnd(fleet, first);
                    int next = end + 1;
                    if (first != end) {
                        ++forks;
                        auto &high = fleet[first], &low = fleet[end];
                        assert(high.climb && low.compact() && !low.climb);
                        assert(high.base.y - low.base.y >= 5);
                        for (float t : {0.f, 2.f, 5.f, 13.f})
                            assert(abs(high.at(t).p.x - low.at(t).p.x) > 12);
                    }
                    climbs += fleet[end].climb > 0;
                    wings += fleet[end].style == 3;
                    for (int a = first; a <= end; ++a)
                        for (int b = next; b <= formation::rowEnd(fleet, next); ++b) {
                            auto &from = fleet[a], &to = fleet[b];
                            float gap = from.base.z - to.base.z - (from.compact() ? 2.45f : 10.45f)
                                        - (to.compact() ? 2.4f : 10.4f);
                            assert(gap > 9.f && gap <= 29.f);
                            assert(to.base.y - from.base.y < (to.climb ? 6.5f : 2.2f));
                            assert(from.base.y - to.base.y < 7.6f);
                        }
                    first = next;
                }
                assert(climbs >= 2 && wings >= 1);
            }
            assert(top > 12 && bottom < -10 && drift > 34 && forks >= 20);
        }
}
int main() {
    formations();
    extraction();
    curvedContact();
    sweptContacts();
    movingTakeoff();
    panelHold();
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
