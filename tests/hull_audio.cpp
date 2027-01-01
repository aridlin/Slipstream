#include "../src/sound.cpp"
#include <cassert>
#include <cstdio>

struct AudioTest {
    static void eventChecks() {
        Game g;
        g.p = {};
        g.yaw = 0;
        g.fleet.resize(2);
        auto &d = g.fleet[1];
        d.tear = 1;
        d.pose.p = {18, 0, -6};
        HullAudio h;
        float duck = 0;
        g.flags = Snap;
        assert(!h.event(g, duck) && !h.crack.clip && duck == 0);
        d.stressRate = 1 / 1.35f;
        d.stress = .001f + timestep * d.stressRate;
        g.flags = Stress;
        assert(!h.event(g, duck) && h.rivet.clip == &b_rivet && h.rivet.pan > .2f && duck > .1f);
        d.stress = .582f;
        g.flags = Snap;
        assert(h.event(g, duck) && h.crack.clip == &b_crack);
        d.stress += timestep * d.stressRate;
        assert(!h.event(g, duck));
        h.track(g);
        assert(h.strain.target > .08f);
        d.stress = 1;
        d.wreck = 0;
        g.flags = Detonation | Blast;
        h.track(g);
        assert(!h.event(g, duck) && h.shear.clip == &b_shear && h.scatter.clip == &b_scatter);
        assert(h.strain.target == 0);
        d.wreck = 1.45f;
        h.track(g);
        assert(h.hull.target > 0 && !h.fall.target);
        d.wreck = 5;
        auto &s = g.sections[0];
        s.owner = 1;
        s.age = 1.72f;
        s.stall = 1.44f;
        s.pose.p = {-14, 0, -6};
        s.pose.v = wind;
        h.track(g);
        assert(h.fall.target > .1f && h.fall.side < -.1f);
        s.owner = -1;
        h.track(g);
        assert(h.fall.target == 0);
        g.fleet[1].wreck = 0;
        g.fleet[1].pose.p.x = 280;
        h = {};
        d.stress = 0;
        h.event(g, duck);
        assert(!h.shear.clip && !h.scatter.clip);
        g.fleet[1].pose.p.x = -12;
        h.event(g, duck);
        assert(h.shear.clip && h.scatter.clip && !h.crack.clip && !h.rivet.clip);
    }
    static void play(int idx, float offset, bool fight = false, bool mute = false) {
        Game g;
        Sound::Mixer m;
        g.p = {};
        g.yaw = 0;
        g.fleet.resize(2);
        g.fleet[0].pose.p = {0, 0, -200};
        auto &d = g.fleet[1];
        d.pose.p = {offset, 0, -5.f};
        d.pose.v = wind;
        d.tear = offset >= 0 ? 1 : -1;
        d.stressRate = 1 / 1.35f;
        g.run.stage = 5;
        g.run.gun = Shotgun;
        g.syncHands();
        m.enabled = m.inGame = true;
        m.master = .83f;
        if (mute)
            m.effectTarget = m.effectLevel = 0;
        if (fight) {
            m.windGoal = .33f;
            m.jetGoal = .21f;
        }
        double l = 0, r = 0, tail = 0;
        float peak = 0;
        int snap = 0, burst = 0;
        for (int ti = 0; ti < 144 * 6; ++ti) {
            g.flags = 0;
            g.time = ti * timestep;
            auto &s = g.sections[0];
            if (ti == 0)
                d.stress = .001f;
            if (d.wreck < 0) {
                float old = d.stress;
                if (old == .001f)
                    g.flags |= Stress;
                d.stress = min(1.f, d.stress + d.stressRate * timestep);
                if (d.stress >= .58f && old < .58f)
                    g.flags |= Snap;
                if (d.stress >= 1) {
                    d.wreck = 0;
                    g.flags |= Detonation | Blast;
                    g.sparks[0] = {d.pose.p, 0, 2.4f};
                    s.owner = 1;
                    s.kind = Section::Wing;
                    s.stall = 2.25f;
                    s.pose = d.pose;
                }
            } else {
                d.wreck += timestep;
                s.age += timestep;
                d.pose.p.y = -6 * d.wreck * d.wreck;
                s.pose.p.y = -1.6f * s.age - max(0.f, s.age - s.stall) * max(0.f, s.age - s.stall) * 16;
                if (s.age > s.stall + 1.75f)
                    s.owner = -1;
            }
            if (fight) {
                g.spinning = ti < 120;
                g.rotorHeat = clamp(min(ti / 14.f, (156 - ti) / 36.f), 0.f, 1.f);
                if (g.spinning && ti % 8 == 0) {
                    g.shotFX = .071f;
                    g.rotaryClock += 8;
                    m.volley(g);
                }
                if (g.flags & Detonation) {
                    g.shotFX = .16f;
                    m.fire(g);
                }
            }
            if (g.flags & (Stress | Snap | Detonation))
                snap += m.hull.event(g, m.duck);
            if (g.flags & Detonation) {
                m.detonate(g);
                ++burst;
            }
            if (fight)
                m.track(g);
            else
                m.hull.track(g);
            float out[670];
            int frames = ((ti + 1) * rate / 144 - ti * rate / 144);
            m.render(out, frames);
            for (int j = 0; j < frames; ++j) {
                peak = max({peak, abs(out[2 * j]), abs(out[2 * j + 1])});
                if (ti < 180) {
                    l += out[2 * j] * out[2 * j];
                    r += out[2 * j + 1] * out[2 * j + 1];
                }
                if (ti > 480 && ti < 650)
                    tail += out[2 * j] * out[2 * j] + out[2 * j + 1] * out[2 * j + 1];
            }
        }
        printf("mix %d peak %.3f, warning L/R %.4f/%.4f, fall %.4f\n", idx, peak, sqrt(l / 60000),
               sqrt(r / 60000), sqrt(tail / (2 * 169 * rate / 144)));
        assert(snap == 1 && burst == 1);
        assert(mute ? peak == 0 : peak < .98f);
        if (!mute && !fight && abs(offset) < 40) {
            assert(offset >= 0 ? r > 2 * l : l > 2 * r);
            assert(tail > .1);
        }
    }
    static void run() {
        eventChecks();
        play(0, 7);
        play(1, -16);
        play(2, -94);
        play(3, 3, true);
        play(4, 7, true, true);
    }
};
int main() { AudioTest::run(); }
