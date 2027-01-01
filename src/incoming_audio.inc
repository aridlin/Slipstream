// The combat clock decides when an opponent commits. Reserve voices for the
// warning and the passage by the ear, independent of bullet/impact slots.
#define THREAT_TAKE(id) const Clip t_##id{packed::audio_t_##id.samples(), packed::audio_t_##id.frames, 1}
THREAT_TAKE(slew);
THREAT_TAKE(focus);
THREAT_TAKE(zip1);
THREAT_TAKE(zip2);
THREAT_TAKE(zip3);
THREAT_TAKE(pass);
#undef THREAT_TAKE

struct Incoming {
    struct Slot {
        int kind = -1, encounter = -1;
        float age = 0;
        bool active = false, follow = false;
    };
    struct Cue {
        Hit a, b;
        int age = 0;
    };
    std::array<Slot, std::tuple_size_v<decltype(Game::foes)>> slots{};
    std::array<Cue, 4> cues{};
    Hit pass{};
    Mechanism line;
    unsigned count = 0, grazes = 0;
    float last = -1, lastLock = -1, lastGraze = -1;
    float cover = 0, cabin = 0, lowL = 0, lowR = 0;
    bool inside = false, artillery = false, restoring = false;
    float release = 1;

    // During rewind, track() sees historical frames but battle() does not.
    // Fade the previous timeline and prime lock state on the first new tick.
    void clock(const Game &g) {
        if (last >= 0 && g.weatherClock() < last) {
            line.target = 0;
            restoring = true;
        }
    }

    // Two-part signatures. A turret winding up sounds different from the
    // whistling approach of a shell or the hooks biting into a loaded line.
    void signal(int kind, float pan, bool second) {
        const float variation = .982f + .012f * float((count * 3) % 4);
        auto play = [&](const Clip &clip, float gain, float ratio, float delay = 0.f) {
            return Hit{&clip, 0, increment * ratio * variation, gain, pan, int(delay * rate)};
        };
        auto &cue = cues[count++ % cues.size()];
        switch (kind) {
        case Gunship:
            if (inside)
                cue = {play(w_action, .38f, 1.52f), play(t_focus, .16f, 1.3f, .05f)};
            else
                cue = {play(t_slew, .21f, 1.83f), play(w_ratchet, .23f, 1.42f, .105f)};
            break;
        case Mortar:
            if (second) {
                cue = {play(w_metal, .29f, .67f), play(t_pass, .37f, 1.76f, .042f)};
                break;
            }
            [[fallthrough]];
        case Cathedral:
            cue = {play(t_pass, .43f, kind == Cathedral ? 1.55f : 1.29f),
                   play(t_focus, .19f, .79f)};
            break;
        case Harrier:
            cue = second ? Cue{play(w_coil, .26f, 1.34f), play(t_slew, .23f, 1.75f, .033f)}
                         : Cue{play(w_coil, .34f, .85f), play(t_slew, .25f, 1.28f, .073f)};
            break;
        case Scythe:
            cue = {play(t_pass, .38f, second ? .96f : 1.35f),
                   play(w_metal, .23f, second ? .74f : 1.64f)};
            break;
        case Winch:
            cue = {play(w_ratchet, .41f, .85f), play(w_haul, .29f, 1.29f, .061f)};
            break;
        case Relay:
            cue = {play(t_focus, .15f, .66f), play(w_coil, .24f, .67f, .036f)};
            break;
        case Dart:
            cue = {play(t_focus, .25f, 1.49f), play(t_pass, .42f, 2.19f, .025f)};
            break;
        default:
            cue = {play(t_focus, .27f, 1.05f), play(t_slew, .18f, 1.52f, .023f)};
        }
    }

    // One observation per forward physics tick, including rounds between
    // rendered frames. Pausing, death and scrubbing history cannot fire cues.
    void step(const Game &g) {
        const float now = g.weatherClock();
        inside = g.inCabin();
        if (g.dead || g.won || g.rules.peaceful) {
            line.target = 0;
            restoring = true;
            return;
        }
        const bool resumed = restoring || now < last;
        if (now == last && !resumed)
            return;
        if (resumed) {
            *this = {};
            inside = g.inCabin();
        }
        last = now;
        float priority = 0, pan = 0, pull = 0;
        int choice = -1;
        bool second = false;
        line.target = 0;
        for (size_t j = 0; j < g.foes.size(); ++j) {
            const auto &e = g.foes[j];
            Slot &s = slots[j];
            const bool pilot = int(j) == g.ride && inside;
            const bool wave = e.pattern == Enemy::Pressure;
            const bool follow = wave || e.pattern == Enemy::FollowUp;
            bool danger = e.hp > 0 && e.arrival <= 0 && !e.stagger && e.pilot && int(j) != g.harpoonTarget;
            if (pilot)
                danger &= !g.clinging && e.pistol > 0 && e.pistol <= .39f;
            else
                danger &= g.ride < 0 && (e.locked || wave) && !e.boarded && !e.stolen &&
                          (e.kind != Gunship || e.volley <= 0) && e.kind != Splitter;
            if (danger && e.kind == Winch && e.volley > 0) {
                float load = sat(glm::distance(e.pos, g.p) / 30.f);
                if (load > pull) {
                    pull = load;
                    line.follow(.23f * pull, .82f + .53f * pull, bearing(g, e.pos));
                }
            }
            const bool fresh = danger && (!s.active || e.encounter != s.encounter || e.kind != s.kind ||
                                           e.age < s.age || (follow && !s.follow));
            s = {e.kind, e.encounter, e.age, danger, follow};
            if (!fresh)
                continue;
            const float weight = pilot || e.kind == Dart ? 4 : e.kind == Relay ? 1 :
                                 e.kind == Scythe || e.kind == Winch || e.kind == Gunship ? 3 : 2;
            if (weight > priority) {
                choice = e.kind;
                priority = weight;
                pan = bearing(g, follow ? e.aim : e.pos);
                second = e.secondPass || follow;
            }
        }
        const bool shell = g.shellLeft > 0 && g.shellLeft <= 1.1f && g.ride < 0;
        if (shell && !artillery && priority < 2) {
            choice = Mortar;
            pan = bearing(g, g.battery);
        }
        artillery = shell;
        if (resumed)
            return;
        if (choice >= 0 && now - lastLock >= (priority >= 4 ? .12f : .22f)) {
            signal(choice, pan, second);
            lastLock = now;
        }
        if ((g.flags & NearMiss) && !(g.flags & Impact) && now - lastGraze >= .54f && g.ride < 0) {
            constexpr const Clip *zips[]{&t_zip1, &t_zip2, &t_zip3};
            const auto *clip = zips[grazes++ % 3];
            const float side = bearing(g, g.closestPass);
            const float miss = glm::distance(g.closestPass, g.p + vec3(0, .89f, 0));
            const float level = .15f + .20f * sat(1 - miss / 3.f);
            pass = {clip, 0, increment * (1.24f + .08f * (grazes % 4)), level, side, 0};
            lastGraze = now;
        }
    }
    void shelter(float &l, float &r) {
        // Only outside sources cross the gunship skin. Keep hands, weapon,
        // radio and the pilot in the same acoustic space as the listener.
        cabin += ((inside ? 1.f : 0.f) - cabin) * .00068f;
        if (!inside && cabin < .00004f) {
            lowL = lowR = cabin = 0;
            return;
        }
        lowL += (l - lowL) * .135f;
        lowR += (r - lowR) * .135f;
        l += (.72f * lowL - l) * cabin;
        r += (.72f * lowR - r) * cabin;
    }
    float mix(float &l, float &r) {
        float a = 0, b = 0, focus = 0;
        for (auto &cue : cues) {
            if (!cue.a.clip && !cue.b.clip)
                continue;
            cue.a.mix(a, b);
            cue.b.mix(a, b);
            const float age = float(cue.age++) / rate;
            focus = max(focus, ease((.34f - age) / .16f));
        }
        release += ((restoring ? 0.f : 1.f) - release) * .003f;
        if (restoring && release < .00004f)
            release = 0;
        focus *= release;
        cover += (focus - cover) * (focus > cover ? .008f : .00055f);
        if (cover < .00001f)
            cover = 0;
        pass.mix(a, b);
        line.mix(w_winch, a, b, .0011f);
        l = l * (1.f - .39f * cover) + a * release;
        r = r * (1.f - .39f * cover) + b * release;
        return .34f * cover;
    }
};
