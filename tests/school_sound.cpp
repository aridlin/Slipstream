// work/school_sound [directory] writes 48 kHz interleaved stereo float
// captures. The two mixes use the same fixed-step stunt and soundtrack.
#include "../src/sound.cpp"
#include "../src/stunt.inc"
#include <cassert>
#include <cstdio>
#include <fstream>

struct AudioTest {
    using Take = std::vector<float>;

    static double energy(const Take &lr, int ms = 0, int end = 1000) {
        double sum = 0;
        for (int i = ms * 96; i < end * 96; ++i) {
            assert(std::isfinite(lr[i]) && abs(lr[i]) <= .8f);
            sum += lr[i] * lr[i];
        }
        return sum;
    }

    static Take isolated(int medal, bool best, float master = 1, float effects = 1,
                         bool mute = false, bool night = false) {
        Sound s;
        s.mixer = new Sound::Mixer;
        s.mute(mute);
        s.volumes(master, 0, effects, 0, {0, 0, night, true});
        s.schoolResult(medal, best);
        Take take(2 * rate);
        s.mixer->render(take.data(), rate);
        assert(!s.mixer->school.count);
        assert(energy(take, 900) == 0);
        return take;
    }

    static void controls() {
        Sound off;
        off.schoolResult(1, true);
        assert(off.openBounce());
        off.schoolResult(2, false);
        assert(!off.mixer->school.count);

        auto plain = isolated(3, true);
        auto quiet = isolated(3, true, .5f);
        assert(energy(plain) > 1);
        assert(quiet == isolated(3, true, 1, .5f));
        assert(abs(energy(quiet) / energy(plain) - .25) < .02);
        assert(!energy(isolated(3, true, 1, 0)));
        assert(!energy(isolated(3, true, 0)));
        assert(!energy(isolated(3, true, 1, 1, true)));
        assert(!energy(isolated(-1, false)) && !energy(isolated(4, true)));
        assert(isolated(0, true) == isolated(0, false));
        for (float v : isolated(3, true, 1, 1, false, true))
            assert(abs(v) <= .306f);

        // Replay and muted callbacks may not leak a delayed award.
        Sound live;
        live.mixer = new Sound::Mixer;
        live.mute(false);
        live.volumes(1, 0, 1);
        live.schoolResult(1, false);
        live.mute(true);
        Take held(2 * rate);
        live.mixer->play(held.data(), rate / 4);
        live.mute(false);
        live.mixer->play(held.data() + rate / 2, rate / 4);
        assert(!energy(held));
        live.schoolResult(3, true);
        live.preview(ReplayTape{}, 0, 1, false, 1, 1);
        live.endPreview();
        assert(!live.mixer->school.count);

        // A fresh hit on the pilot gets the channel first. The logbook
        // does not steal a hit voice or build a queue on duplicate events.
        auto priority = [](bool result, bool lock) {
            Sound s;
            s.mixer = new Sound::Mixer;
            s.mute(false);
            s.volumes(1, 0, 1);
            s.mixer->inGame = true;
            s.mixer->master = .83f;
            if (lock) {
                s.mixer->incoming.signal(Dart, .55f, false);
            } else {
                Game g;
                g.flags = Impact;
                g.hitCue.lost = 1;
                s.battle(g);
            }
            if (result) {
                s.schoolResult(3, true);
                s.schoolResult(0, false);
            }
            Take take(2 * rate);
            s.mixer->render(take.data(), rate);
            return take;
        };
        for (bool lock : {false, true}) {
            auto clean = priority(false, lock), layered = priority(true, lock);
            const int protectedMs = lock ? 180 : 250;
            assert(energy(clean, 0, protectedMs) > 1);
            assert(std::equal(clean.begin(), clean.begin() + protectedMs * 96, layered.begin()));
            assert(energy(layered, 510, 940) > 1);
        }
    }

    static void save(const std::string &dir, const std::string &name, const Take &take) {
        if (dir.empty()) return;
        std::ofstream out(dir + "/" + name + ".f32", std::ios::binary);
        out.write(reinterpret_cast<const char *>(take.data()), take.size() * sizeof(float));
        out.close();
        assert(out);
    }

    // Same controls and mixer routing as the missile lesson. Trigger the
    // requested medal on the first frame of the real landing or miss.
    static Take fly(bool miss, int medal, bool music, bool paused) {
        Sound s;
        s.mixer = new Sound::Mixer;
        s.mute(false);
        s.volumes(1, music ? 1 : 0, 1);
        Game g;
        Stunt lesson;
        lesson.reset(g);
        Take take;
        int finish = -1;
        float acc = 0;
        for (int tick = 0; tick < 1400; ++tick) {
            int flags = 0;
            if (finish < 0) {
                acc += lesson.rate(g);
                if (acc >= 1) {
                    --acc;
                    Input input;
                    input.jump = tick == 0 || lesson.phase == Stunt::Launch;
                    input.board = lesson.phase == Stunt::Catch;
                    if (miss && lesson.phase == Stunt::Launch) g.yaw = 1.57f;
                    lesson.tick(g, input);
                    flags = g.flags;
                    if (flags) s.battle(g);
                    if (flags & Touch) s.land(g.slam);
                    if (flags & Catch) s.grab();
                    if (lesson.phase == Stunt::Landed || lesson.phase == Stunt::Miss) {
                        assert((lesson.phase == Stunt::Miss) == miss);
                        if (!miss) assert(g.floor == 1 && (flags & Touch));
                        finish = tick;
                        if (medal >= 0) s.schoolResult(medal, !miss);
                    }
                }
            }
            const bool stopped = paused && finish >= 0;
            s.enemies(g);
            float rotor = 0, jet = 0, power = 0;
            for (const auto &deck : g.fleet) {
                float near = sat(1 - glm::length(g.p - deck.pose.p) / 45);
                if (deck.heli()) rotor = max(near, rotor);
                else if (near > jet) {
                    jet = near;
                    power = deck.pose.throttle;
                }
            }
            s.turbine(jet, power);
            s.update(timestep, g.speed, g.floor < 0, rotor, !stopped);
            s.score(g.speed, g.chain, g.last / float(g.fleet.size()-1), flags, stopped ? 2 : 1, false, g.seed);
            const int frames = (tick+1)*rate/144 - tick*rate/144;
            const auto at = take.size();
            take.resize(at + 2*frames);
            s.mixer->render(take.data()+at, frames);
            if (finish >= 0 && tick == finish + 143) {
                assert(finish >= 288);
                printf("Stunt %s tick %d, %s, %s, medal %d\n", miss ? "miss" : "land", finish,
                       stopped ? "paused" : "live", music ? "score" : "effects", medal);
                return {take.end() - 6*rate, take.end()};
            }
        }
        assert(false);
        return {};
    }

    static void run(const std::string &dir) {
        controls();
        for (int medal = 0; medal <= 3; ++medal) {
            auto result = isolated(medal, false);
            const auto best = isolated(medal, true);
            save(dir, "stamp-" + std::to_string(medal), result);
            if (medal) {
                for (int i = 0; i < 3; ++i) {
                    int at = 138 + 109*i;
                    auto hit = energy(result, at, at+60);
                    assert(i < medal ? hit > 10 : hit < 5);
                }
                const int end = 413 + 109*(medal-1);
                assert(!energy(result,end));
                assert(energy(best,end) > 1);
                save(dir, "best-" + std::to_string(medal), best);
            }
            printf("Medal %d, energy %.3f, best %.3f\n", medal, energy(result), energy(best));
        }
        for (bool music : {false,true}) {
            for (int pass = 0; pass < 3; ++pass) {
                const bool miss = pass == 0;
                const bool paused = pass == 2;
                std::string name = miss ? "retry" : paused ? "gold" : "deck";
                name += music ? "-score" : "-effects";
                auto before = fly(miss,-1,music,paused);
                auto after = fly(miss, miss ? 0 : paused ? 3 : 2,music,paused);
                assert(std::equal(before.begin(), before.begin()+4*rate, after.begin()));
                auto delta = after;
                for (size_t i = 0; i < delta.size(); ++i) delta[i] -= before[i];
                assert(energy(delta,2000,3000)>1);
                assert(energy(after,0,3000)>0);
                save(dir,name+"-before",before);
                save(dir,name+"-after",after);
            }
        }
    }
};

int main(int argc, char **argv) {
    AudioTest::run(argc > 1 ? argv[1] : "");
}
