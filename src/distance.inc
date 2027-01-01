// One best replay per board. Time and distance use the flight clock and
// convoy frame, so neither the 69 m/s cruise nor a world rebase scores.
struct Distance {
    struct Sample {
        float t, x, y, z, yaw, pitch, wings, speed;
        bool valid() const {
            return t >= 0 && t < 1.e7f && abs(x) < 5000 && abs(y) < 5000 && abs(z) < 1.e8f &&
                   abs(yaw) < 3.15f && abs(pitch) < 1.6f && wings >= 0 && wings <= 1 && speed >= 0 &&
                   speed < 500;
        }
    };
    // Bound the combined size of all route, difficulty, and daily saves.
    // Once a run fills the buffer, halve the sample rate and retain its start.
#ifdef __EMSCRIPTEN__
    static constexpr int limit = 2304;
#else
    static constexpr int limit = 8192;
#endif
    std::vector<Sample> best, recording;
    int stride = 12, ticks = 0;
    Game ghost;
    std::string file;
    FlightHTTP connection;
    int requestDay = 0, requestRoute = 0;
    bool submitting = false, finished = false;
    // Records for every stock ruleset, split again by route.
    static int board(const Game &g) {
        return g.difficulty + (g.rules.mode() == FlightRules::Assist   ? 3
                               : g.rules.mode() == FlightRules::Expert ? 6
                                                                       : 0);
    }
    static int utcDay() {
        return int(std::chrono::duration_cast<std::chrono::hours>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count() /
                   24);
    }
    void query(const Game &g, bool submit) {
        const auto &c = g.convoy;
        if (!c.ranked)
            return;
        // An immediate retry on the same board can consume the pending
        // reply. Keep the final score in flight even on a slow connection.
        if (!submit && submitting && connection.busy())
            return;
        connection.cancel();
        requestDay = c.day;
        requestRoute = board(g);
        submitting = submit;
        connection.post("D1 " + std::to_string(requestDay) + " " + std::to_string(requestRoute) + " " +
                        std::to_string(submit ? c.metres : 0) + " " +
                        std::to_string(submit ? int(g.elapsed * 1000) : 0));
    }
    void poll(Game &g) {
        int status = 0;
        std::string body;
        if (!connection.poll(status, body))
            return;
        auto &c = g.convoy;
        submitting = false;
        if (!c.active || !c.ranked)
            return;
        if (c.day != requestDay || board(g) != requestRoute) {
            query(g, false);
            return;
        }
        std::istringstream read(body);
        std::string tag;
        int n;
        if (status == 200 && read >> tag >> n && tag == "D1" && n >= 0 && n <= 99999999)
            c.world = n;
        else
            c.world = -2;
    }
    // Keep one last custom course, distinct from every preset and the older
    // custom difficulty boards. Only an exact match may replay its ghost.
    static std::string course(const Game &g) {
        if (!g.convoy.custom) return {};
        auto options = g.convoy.plan;
        options.values[EndlessPlan::View] = 0; // camera does not alter physics
        const auto &r = g.rules;
        std::ostringstream line;
        line << "COURSE1 " << g.difficulty;
        options.write(line);
        line << ' ' << r.coyoteMs << ' ' << r.reachPct << ' ' << r.enemiesPct << ' ' << r.damagePct
             << ' ' << r.airControlPct << ' ' << r.bufferMs << ' ' << r.attackPct << ' ' << r.immunityMs
             << ' ' << r.timeSlipPct << '\n';
        return line.str();
    }
    void start(Game &g, const std::string &folder, bool offline) {
        auto &c = g.convoy;
        finished = false;
        best.clear();
        recording.clear();
        ghost = Game{};
        ghost.floor = -1;
        ticks = 0;
        stride = 12;
        file.clear();
        // Filming runs do not read or replace a player's competitive ghost.
        if (g.rules.peaceful) {
            finished = true;
            return;
        }
        if (!offline)
            query(g, false);
        if (folder.empty())
            return;
        file = c.custom ? folder + "distance-planner.txt" : folder + "distance-" + (c.day ? "daily-" : "open-") + std::to_string(board(g)) +
               (c.ranked ? "-preset.txt" : "-custom.txt");
#ifdef __EMSCRIPTEN__
        browserRestore(file.c_str());
#endif
        std::ifstream in(savefile::path(file));
        std::string tag;
        if (c.custom && (!std::getline(in, tag) || tag + '\n' != course(g))) return;
        uint32_t root;
        int mark, n;
        if (!(in >> tag >> root >> mark >> n) || tag != "G2" || root != g.run.root || mark <= 0 ||
            mark > 99999999 || n < 1 || n > limit)
            return;
        std::vector<Sample> previous;
        for (int i = 0; i < n; ++i) {
            int64_t t, x, y, z, yaw, pitch, wings, speed;
            if (!(in >> t >> x >> y >> z >> yaw >> pitch >> wings >> speed))
                return;
            Sample s{float(t) / 1000,   float(x) / 100,      float(y) / 100,     float(z) / 100,
                     float(yaw) / 1000, float(pitch) / 1000, float(wings) / 100, float(speed) / 100};
            if (!s.valid() || (i && previous.back().t >= s.t))
                return;
            previous.push_back(s);
        }
        best.swap(previous);
        c.personal = mark;
    }
    void tick(Game &g, bool offline) {
        if (finished || !g.started)
            return;
        // An assisted run only records the final timeline. Do not write the
        // dead branch as a result while the rewind is still about to play.
        if (g.convoy.custom) {
            if (g.dead && (g.run.lives || g.convoy.infinite())) return;
            while (!recording.empty() && recording.back().t >= g.elapsed)
                recording.pop_back();
        }
        if (ticks++ % stride == 0) {
            if (recording.size() == limit) {
                for (int j = 1; j < limit / 2; ++j)
                    recording[j] = recording[2 * j];
                recording.resize(limit / 2);
                stride *= 2;
            }
            recording.push_back({g.elapsed, g.p.x, g.p.y, g.progressZ(), std::remainder(g.yaw, 6.2831853f),
                                 g.pitch, g.wingPose, g.speed});
        }
        if (!g.dead)
            return;
        finished = true;
        auto &c = g.convoy;
        if (!offline && c.metres > 0)
            query(g, true);
        if (c.metres <= c.personal)
            return;
        c.personal = c.metres;
        std::ostringstream out;
        out << course(g) << "G2 " << g.run.root << ' ' << c.metres << ' ' << recording.size() << '\n';
        for (const auto &s : recording)
            out << std::llround(s.t * 1000.) << ' ' << std::llround(s.x * 100.) << ' '
                << std::llround(s.y * 100.) << ' ' << std::llround(s.z * 100.) << ' '
                << std::llround(s.yaw * 1000.) << ' ' << std::llround(s.pitch * 1000.) << ' '
                << std::llround(s.wings * 100.) << ' ' << std::llround(s.speed * 100.) << '\n';
        if (file.empty() || !out || !savefile::write(file, out.str()))
            c.writeFailed = true;
    }
    const Game *play(const Game &g) {
        float t = g.elapsed;
        if (!g.started || g.dead || best.size() < 2 || best.back().t < t)
            return nullptr;
        auto it = std::lower_bound(best.begin() + 1, best.end(), t,
                                   [](const Sample &s, float n) { return s.t < n; });
        const auto &a = it[-1], &b = *it;
        float f = sat((t - a.t) / (b.t - a.t));
        ghost.p = {std::lerp(a.x, b.x, f), std::lerp(a.y, b.y, f),
                   g.convoy.offset - cruise * g.time - std::lerp(a.z, b.z, f)};
        ghost.yaw = a.yaw + f * std::remainder(b.yaw - a.yaw, 6.2831853f);
        ghost.pitch = std::lerp(a.pitch, b.pitch, f);
        ghost.wingPose = std::lerp(a.wings, b.wings, f);
        ghost.gliding = ghost.wingPose > .2f;
        ghost.speed = std::lerp(a.speed, b.speed, f);
        ghost.gait = t * 10;
        ghost.time = g.time;
        ghost.velocity = mat3(Y(ghost.yaw)) * vec3(0, (b.y - a.y) / (b.t - a.t), -ghost.speed);
        return &ghost;
    }
} distanceRun;
bool cameraBeforePlan = false;
void startDistance(bool daily, const EndlessPlan *setup = nullptr) {
    review.clear(hud.reel);
    rewind.reset();
    telemetry.leave();
    int day = daily ? Distance::utcDay() : 0;
    const bool retry = game.convoy.custom;
    if (setup && !retry) cameraBeforePlan = world.chase;
    auto rules = retry ? game.rules : hud.settings.rules;
    game.endless(day, game.difficulty, rules, setup);
    if (game.convoy.custom && !retry && game.convoy.plan[EndlessPlan::View]) {
        hud.cleanFlight = true;
        world.chase = game.convoy.plan[EndlessPlan::View] == 2;
    }
#ifdef SLIPSTREAM_PLAYTEST
    game.convoy.ranked = false;
#endif
    distanceRun.start(game,
                      logPath.empty() ? "" : savefile::utf8(savefile::path(logPath).parent_path()) + "/",
                      testing || hud.console.practice);
    setMode(Mode::Running);
}
