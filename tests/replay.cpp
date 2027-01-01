// Reuse the production-speed pilot as a source of inputs only. No planned
// poses are installed in the flight or the replay.
#define main unusedCampaignCommand
#include "campaign.cpp"
#undef main
#include "replay.hpp"
#include <cassert>
#include <limits>

namespace {
struct Proof {
    vec3 p, velocity, deck, tail, foe, shadow, shadowEnd;
    mat3 attitude;
    float time, elapsed, yaw, pitch, yb, flow, shot, pulse, age, origin, distance;
    int floor, last, flags, gun, hands, hearts, scrap, lives, kills, waves, passed, personal, world;
    bool dead, won, slowed, echo, fired, stepped;
    explicit Proof(const Game &g)
        : p(g.p), velocity(g.velocity), deck(g.fleet[g.last].pose.p), tail(g.fleet.back().pose.p),
          foe(g.foes.front().pos), shadow(g.echo.p), shadowEnd(g.echo.end),
          attitude(g.fleet[g.last].pose.rot), time(g.time), elapsed(g.elapsed), yaw(g.yaw), pitch(g.pitch),
          yb(g.yb), flow(g.flow), shot(g.shotFX), pulse(g.pulseFX), age(g.echo.age), origin(g.originZ()),
          distance(g.progressZ()), floor(g.floor), last(g.last), flags(g.flags), gun(g.weapon), hands(g.run.handsOut),
          hearts(g.run.hearts), scrap(g.run.scrap), lives(g.run.lives), kills(g.run.kills), waves(g.wave),
          passed(g.convoy.passed), personal(g.convoy.personal), world(g.convoy.world), dead(g.dead), won(g.won),
          slowed(g.slowed), echo(g.echo.active), fired(g.echo.fired), stepped(g.echo.stepped) {}
    bool operator==(const Proof &) const = default;
};

void endlessTape() {
    Game plan, live, detached;
    Leg leg;
    auto rules = FlightRules::preset(FlightRules::Standard);
    plan.endless(20819, 0, rules);
    assert(planStage(plan, leg));
    assert(plan.convoy.metres >= 3000 && !plan.dead);
    live.endless(20819, 0, rules);
    ReplayTape t;
    ReplayTape::Cursor view;
    std::deque<Proof> expected;
    assert(t.empty() && !t.seek(0, view) && !t.seekBack(0, detached));
    int shifts = 0, wraps = 0, shots = 0, slips = 0;
    for (const auto &f : leg.tape) {
        assert(live.time == f.time);
        float offset = live.convoy.offset;
        live.yaw = f.yaw;
        live.pitch = f.pitch;
        live.convoy.personal = live.convoy.metres;
        if (live.convoy.metres >= 99)
            live.convoy.world = 9000;
        if (f.slip || live.slowed)
            live.timeStep(f.slip ? timestep / .35f : timestep, f.slip);
        t.step(live, f.input);
        expected.emplace_back(live);
        if (expected.size() > t.capacity)
            expected.pop_front();
        assert(expected.size() == t.size());
        assert(t.seek(t.size() - 1, view) && Proof(view.game()) == expected.back());
        assert(!t.cutBefore(t.size() - 1));
        shots += bool(live.flags & Fire);
        slips += live.slowed;
        if (live.time < f.time || live.convoy.offset != offset) {
            wraps += live.time < f.time;
            shifts += live.convoy.offset != offset;
            for (auto k : {t.size() - 2, t.size() - 1})
                assert(t.seek(k, detached) && Proof(detached) == expected[k]);
        }
        // Every possible partial-keyframe window at the oldest edge.
        if (t.size() == t.capacity && expected.back().passed % 8 == 0)
            assert(t.seek(0, detached) && Proof(detached) == expected.front());
    }
    assert(shifts >= 2 && wraps >= 1 && shots && live.p == plan.p);
    assert(t.size() == 4320 && t.seconds() == 30.f && t.bytes() < 4 * 1024 * 1024);
    assert(!t.seek(0, live) && !t.seek(t.size(), detached) && !t.seek(t.size(), view));
    assert(!t.seekBack(-1, detached) && !t.seekBack(std::numeric_limits<float>::quiet_NaN(), detached));
    assert(t.seekBack(30, detached) && Proof(detached) == expected.front());
    assert(t.seekBack(0, detached) && Proof(detached) == expected.back());
    assert(t.seekBack(1, detached) && Proof(detached) == expected[expected.size() - t.hz - 1]);
    for (std::size_t j = 0; j < t.size(); ++j) {
        std::size_t k = j * 157 % t.size();
        assert(t.seek(k, detached) && Proof(detached) == expected[k]);
        assert(t.seek(j, view) && Proof(view.game()) == expected[j]);
    }
    assert(Proof(live) == expected.back());
    std::printf("PASS Endless %d m, %zu ticks, %d shots, %d Time Slip ticks, %d origin and %d clock shifts. "
                "All %zu retained ticks in scrambled and forward order, %zu bytes.\n",
                live.convoy.metres, leg.tape.size(), shots, slips, shifts, wraps, t.size(), t.bytes());
}

Game flight() {
    Run run;
    run.begin(1, {});
    run.stage = 6;
    Game g;
    g.stage(run, 0);
    return g;
}

void echoTape() {
    auto g = flight();
    Game out;
    Rewind r;
    ReplayTape t;
    std::vector<Proof> expected;
    auto tick = [&](Input in = {}) {
        r.record(g);
        r.play(g);
        t.step(g, in);
        expected.emplace_back(g);
    };
    for (int j = 0; j < 550; ++j) {
        Input in;
        in.fire = in.leftPress = j == 380 || j == 481;
        if (j == 25 || j == 56)
            assert(g.toggleHand(1));
        tick(in);
    }
    assert(r.fork(g));
    while (r.active)
        r.advance(g, .04f);
    assert(t.size() == 550 && g.echo.active && g.echoUsed);
    const auto count = r.take.size();
    int shots = 0, slips = 0;
    bool spring = false;
    for (std::size_t j = 0; j < count; ++j) {
        Input in;
        in.jump = j == 17;
        in.hold = j >= 17;
        g.timeStep(timestep, j > 30 && j < 68);
        tick(in);
        shots += g.echo.fired;
        slips += g.slowed;
        spring |= g.echo.stepped;
    }
    tick();
    assert(!g.echo.active && !g.dead && shots == 2 && spring && slips > 0);
    assert(t.cutBetween(548, 551) && t.cutBetween(555, 545));
    assert(!t.cutBetween(0, 549) && !t.cutBetween(550, t.size() - 1));
    auto before = Proof(g);
    int head = r.head, cursor = r.cursor;
    ReplayTape::Cursor view;
    for (std::size_t k = 0; k < expected.size(); ++k) {
        assert(t.cutBefore(k) == (k == 550));
        assert(t.seek(k, view) && Proof(view.game()) == expected[k]);
        std::size_t back = expected.size() - k - 1;
        assert(t.seek(back, out) && Proof(out) == expected[back]);
    }
    assert(r.head == head && r.cursor == cursor && !r.active && Proof(g) == before && !r.fork(g));
    std::printf("PASS live fork, %zu ticks, 1 cut, %d echo shots, spring, %d Time Slip ticks. "
                "Live game and rewind unchanged.\n", t.size(), shots, slips);
}

void cargoTape() {
    Run run;
    run.begin(1, {});
    run.stage = 10;
    Leg leg;
    Game plan, live, detached;
    plan.stage(run, 0);
    assert(planStage(plan, leg) && plan.won);
    live.stage(run, 0);
    ReplayTape t;
    ReplayTape::Cursor view;
    int moving = 0;
    for (const auto &f : leg.tape) {
        live.yaw = f.yaw;
        live.pitch = f.pitch;
        if (f.slip || live.slowed)
            live.timeStep(f.slip ? timestep / .35f : timestep, f.slip);
        t.step(live, f.input);
        assert(t.seek(t.size() - 1, view) && Proof(view.game()) == Proof(live));
        for (std::size_t k = 0; k < live.sections.size(); ++k) {
            const auto &s = live.sections[k], &v = view.game().sections[k];
            assert(s.owner == v.owner && s.age == v.age && s.pose.p == v.pose.p && s.pose.rot == v.pose.rot);
            moving += s.live() && s.pose.p != s.old.p;
        }
    }
    assert(moving && live.won && !live.dead && Proof(live) == Proof(plan));
    assert(t.seekBack(0, detached) && detached.won && Proof(detached) == Proof(live));
    t.step(live, {});
    assert(t.size() == leg.tape.size() && Proof(live) == Proof(plan));
    std::printf("PASS Flight 10, %zu ticks, %d moving section poses, winning landing retained.\n",
                t.size(), moving);
}

void boundaries() {
    ReplayTape t;
    ReplayTape::Cursor view;
    auto g = flight();
    Game loose;
    for (int j = 0; j < 600; ++j) {
        if (j == 4) {
            t.cut();
            g.run.rotary = true;
        }
        if (j == 5)
            assert(t.cutBefore(4) && t.seek(4, loose) && loose.run.rotary);
        if (j == 7) g.rules = FlightRules::preset(FlightRules::Assist);
        if (j == 8) assert(t.cutBefore(7));
        Input in;
        in.f = 1;
        t.step(g, in);
        if (g.dead) break;
    }
    assert(g.dead && t.seekBack(0, loose) && loose.dead && Proof(loose) == Proof(g));
    const auto terminal = t.size();
    t.step(g, {});
    assert(t.size() == terminal && t.seek(0, view));
    t.clear();
    assert(t.empty() && !t.seek(0, view));
    g = flight();
    for (int j = 0; j < 500; ++j) {
        t.cut();
        g.yaw = j * .001f;
        t.step(g, {});
        assert(t.seek(t.size() - 1, view) && Proof(view.game()) == Proof(g));
    }
    assert(t.size() <= 100 && t.size() > 1 && t.bytes() < 4 * 1024 * 1024);
    assert(t.seek(0, loose) && loose.yaw == (500 - int(t.size())) * .001f);
    std::printf("PASS death held at tick %zu, clear, stale cursor, 500 forced cuts bounded at "
                "%zu ticks, %zu bytes.\n", terminal, t.size(), t.bytes());
    for (int mode : {0, 1}) {
        g = flight();
        g.racing = mode == 0;
        g.linked = mode == 1;
        auto reference = g;
        reference.step({});
        t.step(g, {});
        assert(t.empty() && Proof(g) == Proof(reference));
    }
}
} // namespace

int main() {
    echoTape();
    boundaries();
    cargoTape();
    endlessTape();
}
