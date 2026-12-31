#include "sound.hpp"
#include "checkpoint.hpp"
#include "bank.hpp"
#include "rewind.hpp"
#include <png.h>
#include "ui.hpp"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>

INCLUDE_ASSET(iconPNG, "Slipstream.png");
static void iconFor(SDL_Window *window) {
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, iconPNG, iconPNG_end - iconPNG))
        throw std::runtime_error("Unable to read game icon");
    img.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> data(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, data.data(), 0, nullptr))
        throw std::runtime_error("Unable to decode game icon");
    auto icon = SDL_CreateRGBSurfaceWithFormatFrom(data.data(), img.width, img.height, 32, img.width * 4,
                                                   SDL_PIXELFORMAT_RGBA32);
    png_image_free(&img);
    if (!icon)
        throw std::runtime_error(SDL_GetError());
    SDL_SetWindowIcon(window, icon);
    SDL_FreeSurface(icon);
}
struct App {
    Rewind rewind;
    SDL_Window *window = nullptr;
    SDL_GLContext gl = nullptr;
    Game game;
    Renderer world;
    HUD hud;
    Sound sound;
    Mode mode = Mode::Menu, resume = Mode::Running;
    Input input;
    std::mt19937 seeds{std::random_device{}()};
    std::map<uint64_t, float> scores;
    std::string scorePath, logPath, themePath;
    Logbook log;
    int notes = 0;
    Avatar selected = Avatar::Sova;
    float commandTimeout = 0;
    bool muted = false, running = true, full = false, testing = false;
    float tm = 0, wait = 0, acc = 0, frameTime = .01f;
    uint64_t key() const { return uint64_t(game.run.root) * 3 + game.difficulty; }
    void init(uint32_t seed, int diff, bool check) {
        testing = check;
        SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
        if (check) {
            SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1);
            SDL_setenv("SDL_VIDEO_DRIVER", "offscreen", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIO_DRIVER", "dummy", 1);
        }
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS) < 0)
            throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_Rect bounds{0, 0, 1680, 1050};
        if (!check)
            SDL_GetDisplayUsableBounds(0, &bounds);
        int w = check ? 1440 : min({1600, int(bounds.w * .86f), int(bounds.h * 1.52f)});
        window = SDL_CreateWindow("Slipstream", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, w * 9 / 16,
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                                      (check ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN));
        if (!window)
            throw std::runtime_error(SDL_GetError());
        iconFor(window);
        SDL_SetWindowMinimumSize(window, 880, 540);
        gl = SDL_GL_CreateContext(window);
        if (!gl)
            throw std::runtime_error(SDL_GetError());
        std::cout << "SDL driver " << SDL_GetCurrentVideoDriver() << ", GL " << glGetString(GL_RENDERER)
                  << "\n";
        SDL_GL_SetSwapInterval(check ? 0 : 1);
        world.init();
        hud.init();

        if (!sound.open()) {
            std::cerr << "Audio unavailable: " << SDL_GetError() << "\n";
            muted = true;
        }
        if (!check) {
            if (char *dir = SDL_GetPrefPath("Aridlin", "Slipstream")) {
                scorePath = std::string(dir) + "times-v2.txt";
                logPath = std::string(dir) + "beacon-v1.txt";
                themePath = std::string(dir) + "theme.txt";
                SDL_free(dir);
                loadTheme();
                readProfile();
                loadCheckpoint();
            }
        }
        begin(seed, diff);
    }
#include "settings.inc"
#include "checkpoint.inc"
#include "bank.inc"
#include "atmtest.inc"
#include "rewindtest.inc"
    void interact() {
        if (game.mantle == 0 && game.atBox && !game.pulling && !(game.run.completed & Run::Power)) {
            hud.wires.begin(game.seed);
            input = {};
            if (!testing) {
                SDL_SetRelativeMouseMode(SDL_FALSE);
                SDL_ShowCursor(SDL_ENABLE);
            }
        } else
            input.board = true;
    }
    void readProfile() {
        Logbook saved;
        if (std::ifstream(logPath) >> saved.parts >> saved.convoys >> saved.bestStage && saved.parts >= 0 &&
            saved.parts <= beaconParts && saved.bestStage >= 0 && saved.bestStage <= stages &&
            saved.convoys >= 0 && saved.convoys < 1000000000)
            log = saved;
        std::ifstream scoresFile(scorePath);
        uint64_t id;
        float v;
        while (scoresFile >> id >> v)
            if (std::isfinite(v) && v > 0)
                scores[id] = v;
    }
    void begin(uint32_t seed, int diff, int attempt = 1) {
        Run r;
        rewind.reset();
        r.begin(seed, log);
        r.perks = account.upgrades;
        game.stage(r, diff);
        game.attempt = attempt;
    }
    void setMode(Mode m) {
        input = {};
        hud.contracts = false;
        hud.atm.close();
        if (hud.wires.open)
            hud.wires.close(game);
        acc = 0;
        if (m == Mode::Paused)
            resume = mode;
        mode = m;
        hud.hot = None;
        hud.command.clear();
        game.shop = m == Mode::Shop || m == Mode::Supplies || m == Mode::Finish;
        if (!testing) {
            SDL_SetRelativeMouseMode(m == Mode::Running ? SDL_TRUE : SDL_FALSE);
            SDL_ShowCursor(m == Mode::Running ? SDL_DISABLE : SDL_ENABLE);
            SDL_GetRelativeMouseState(nullptr, nullptr);
        }
    }
    void finish() {
        auto &run = game.run;
        run.deliver(game.elapsed, game.goal(), game.perfects);
        log = run.book;
        if (!logPath.empty()) {
            std::string tmp = logPath + ".tmp";
            std::ofstream out(tmp);
            out << log.parts << " " << log.convoys << " " << log.bestStage << "\n";
            out.close();
            if (!out || std::rename(tmp.c_str(), logPath.c_str()) != 0)
                std::cerr << "Could not save beacon progress\n";
        }
        if (run.stage < stages) {
            setMode(run.stage % 2 ? Mode::Shop : Mode::Supplies);
            saveCheckpoint();
            return;
        }
        if (scores[key()] == 0 || scores[key()] > run.clock) {
            scores[key()] = run.clock;
            if (!scorePath.empty()) {
                auto tmp = scorePath + ".tmp";
                std::ofstream out(tmp);
                for (auto [id, v] : scores)
                    if (v > 0)
                        out << id << " " << v << "\n";
                out.close();
                if (!out || std::rename(tmp.c_str(), scorePath.c_str()) != 0)
                    std::cerr << "Could not save best time\n";
            }
        }
        clearCheckpoint();
        setMode(Mode::Finish);
    }
    void act(int id) {
        switch (id) {
        case ContinueRun:
            if (mode == Mode::Menu && hud.hasSave)
                resumeCheckpoint();
            break;
        case Play:
            if (mode == Mode::Menu) {
                begin(game.run.root, game.difficulty);
                setMode(Mode::Running);
                saveCheckpoint();
            } else if (mode == Mode::Paused)
                setMode(resume);
            break;
        case Prev:
        case Next:
            begin(game.run.root, (game.difficulty + (id == Prev ? 2 : 1)) % 3);
            break;
        case New:
            begin(seeds(), game.difficulty);
            if (mode != Mode::Menu) {
                setMode(Mode::Running);
                saveCheckpoint();
            }
            break;
        case Retry:
            begin(game.run.root, game.difficulty, game.attempt + 1);
            setMode(Mode::Running);
            saveCheckpoint();
            break;
        case PrevTheme:
        case NextTheme:
            cycleTheme(id == PrevTheme);
            break;
        case ToggleMusic:
            hud.quiet = !hud.quiet;
            saveTheme();
            break;
        case BuyA:
        case BuyB:
        case BuyC:
        case Shuffle:
            if (mode == Mode::Shop && game.run.buy(id - BuyA)) {
                notes |= Purchase;
                saveCheckpoint();
            }
            break;
        case Depart:
        case Heal:
        case Salvage: {
            if (mode != Mode::Shop && mode != Mode::Supplies)
                break;
            Run r = game.run;
            if (mode == Mode::Supplies) {
                r.supply(id == Heal);
            }
            r.stage++;
            int attempt = game.attempt;
            game.stage(r, game.difficulty);
            game.attempt = attempt;
            setMode(Mode::Running);
            saveCheckpoint();
            break;
        }
        case OpenBank:
            if (mode == Mode::Shop || mode == Mode::Supplies) {
                hud.hot = None;
                hud.atm.begin(account);
            }
            break;
        case OpenSettings:
            openSettings();
            break;
        case Full:
            if (!testing && SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) == 0)
                full = !full;
            saveTheme();
            break;
        case Mute:
            muted = !muted;
            sound.mute(muted);
            saveTheme();
            break;
        case Home:
            begin(game.run.root, game.difficulty);
            setMode(Mode::Menu);
            break;
        case Quit:
            running = false;
            break;
        }
    }
    // Slash commands consume their own keystrokes, including the S and N
    // normally bound to movement and the seed picker.
    bool commandKey(SDL_Keycode k) {
        auto &line = hud.command;
        if (k == SDLK_SLASH || k == SDLK_KP_DIVIDE) {
            input = {};
            line = "/";
            commandTimeout = 7;
            return true;
        }
        if (line.empty())
            return false;
        commandTimeout = 7;
        if (k == SDLK_ESCAPE || k == SDLK_RETURN || k == SDLK_KP_ENTER)
            line.clear();
        else if (k == SDLK_BACKSPACE)
            line.pop_back();
        else if (k >= SDLK_a && k <= SDLK_z && line.size() < 18) {
            line += char(k);
            if (line == "/soniic" || line == "/falcon") {
                const auto next = line == "/soniic" ? Avatar::Sonic : Avatar::Peregrine;
                selected = selected == next ? Avatar::Sova : next;
                world.chase = false;
                line.clear();
            }
        }
        return true;
    }
    void keydown(SDL_Keycode k) {
        if (rewind.active && mode == Mode::Running) {
            if (k == SDLK_ESCAPE)
                setMode(Mode::Paused);
            return;
        }
        if (hud.wires.open) {
            if (k == SDLK_ESCAPE) {
                hud.wires.close(game);
                setMode(Mode::Running);
            }
            return;
        }
        if (settingsKey(k))
            return;
        if (commandKey(k))
            return;
        if (k == SDLK_t) {
            act(NextTheme);
            return;
        }
        if (k == SDLK_b) {
            act(ToggleMusic);
            return;
        }
        if (k == SDLK_m) {
            act(Mute);
            return;
        }
        if (k == SDLK_F11 || (k == SDLK_f && mode == Mode::Menu)) {
            act(Full);
            return;
        }
        if (k == SDLK_n && mode != Mode::Running) {
            act(New);
            return;
        }
        if (mode == Mode::Running && k != SDLK_ESCAPE) {
            runKey(k);
            return;
        }
        if (mode != Mode::Menu && mode != Mode::Shop && k == SDLK_r) {
            act(Retry);
            return;
        }
        if (mode == Mode::Shop || mode == Mode::Supplies) {
            if (k == SDLK_ESCAPE) {
                setMode(Mode::Paused);
                return;
            }
            if (k == SDLK_a)
                act(OpenBank);
            else if (k == SDLK_RETURN)
                act(Depart);
            else if (mode == Mode::Shop) {
                if (k >= SDLK_1 && k <= SDLK_3)
                    act(BuyA + int(k - SDLK_1));
                if (k == SDLK_r)
                    act(Shuffle);
            } else if (k == SDLK_1)
                act(Heal);
            else if (k == SDLK_2)
                act(Salvage);
            return;
        }
        if (k == SDLK_ESCAPE) {
            if (mode == Mode::Menu)
                running = false;
            else if (mode == Mode::Running)
                setMode(Mode::Paused);
            else if (mode == Mode::Paused)
                act(Play);
            else
                act(Home);
            return;
        }
        if (mode == Mode::Menu && (k == SDLK_c || k == SDLK_RETURN || k == SDLK_SPACE) && hud.hasSave)
            act(ContinueRun);
        else if (mode == Mode::Menu && k == SDLK_j && hud.hasSave)
            act(Play);
        else if (k == SDLK_RETURN || k == SDLK_SPACE)
            act(mode == Mode::Lost ? Retry : mode == Mode::Finish ? New : Play);
        else if (mode == Mode::Menu && k == SDLK_LEFT)
            act(Prev);
        else if (mode == Mode::Menu && k == SDLK_RIGHT)
            act(Next);
    }
    void events() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                running = false;
            if (hud.atm.open) {
                hud.atm.event(e, window, game, [&](bko::Action action, int value) {
                    bool ok = transact(action, value);
                    if (ok)
                        notes |= Purchase;
                    return ok;
                });
                continue;
            }
            if (hud.wires.open) {
                if (e.type == SDL_KEYDOWN && !e.key.repeat)
                    keydown(e.key.keysym.sym);
                if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
                    setMode(Mode::Paused);
                if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) &&
                    e.button.button == SDL_BUTTON_LEFT) {
                    int w, h;
                    SDL_GetWindowSize(window, &w, &h);
                    if (h > 0) {
                        float scale = 810.f / h;
                        hud.wires.pointer(game, vec2(e.button.x, e.button.y) * scale, w * scale,
                                          e.type == SDL_MOUSEBUTTONDOWN);
                        if (!hud.wires.open) {
                            notes |= Purchase;
                            sound.grab();
                            setMode(Mode::Running);
                        }
                    }
                }
                continue;
            }
            if (settingsEvent(e))
                continue;
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST &&
                mode == Mode::Running)
                setMode(Mode::Paused);
            if (e.type == SDL_KEYDOWN && !e.key.repeat)
                keydown(e.key.keysym.sym);
            if (rewind.active && mode == Mode::Running)
                continue;
            if (!hud.command.empty()) {
                if (e.type == SDL_MOUSEBUTTONDOWN)
                    hud.command.clear();
                continue;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && mode != Mode::Running)
                act(hud.hot);
            else if (e.type == SDL_MOUSEBUTTONDOWN && mode == Mode::Running)
                runKey(-int(e.button.button));
            if (e.type == SDL_MOUSEMOTION && mode == Mode::Running) {
                game.yaw -= e.motion.xrel * hud.settings.mouseScale();
                game.pitch = clamp(game.pitch - e.motion.yrel * hud.settings.mouseScale(), -1.47f, 1.37f);
            }
        }
    }
    void physics() {
        if (game.dead) {
            wait -= timestep;
            if (wait <= 0)
                setMode(Mode::Lost);
            return;
        }
        rewind.record(game);
        game.step(input);
        notes |= game.flags;
        sound.battle(game.flags, game.weapon);
        input.pulse = input.fire = input.board = false;
        input.jump = input.dash = input.rocket = input.grab = false;
        if (game.flags & Foot)
            sound.step();
        if (game.flags & Touch)
            sound.land(game.slam);
        if (game.flags & Bump)
            sound.land(.9f);
        if (game.flags & Burst)
            sound.dash();
        if (game.flags & Catch)
            sound.grab();
        if (game.dead && game.run.lives > 0) {
            if (!spendLife())
                std::cerr << "Could not save life count\n";
            rewind.start(game);
            notes = 0;
            acc = 0;
            input = {};
            return;
        }
        if (game.dead) {
            wait = .4f;
            clearCheckpoint();
        }
        if (game.won)
            finish();
    }
    void advance(float delta) {
        tm += delta;
        // Finish the exit before bringing in another character.
        if (world.form == 0)
            world.avatar = selected;
        bool entering = selected != Avatar::Sova && world.avatar == selected;
        world.form = moveTo(world.form, entering ? 1.f : 0.f, delta * 2.45f);
        if (world.form == 0)
            world.avatar = selected;
        if (!hud.command.empty()) {
            commandTimeout -= delta;
            if (commandTimeout <= 0)
                hud.command.clear();
            return;
        }
        if (hud.wires.open)
            return;
        if (mode == Mode::Shop)
            game.shopTime += delta;
        frameTime = delta;
        if (mode != Mode::Running)
            return;
        if (rewind.active) {
            rewind.advance(game, min(delta, .08f));
            return;
        }
        const auto &keys = hud.settings;
        game.yaw += delta * (keys.held(Settings::LookLeft) - keys.held(Settings::LookRight)) * 2.4f;
        game.pitch =
            clamp(game.pitch + delta * (keys.held(Settings::LookUp) - keys.held(Settings::LookDown)) * 1.9f,
                  -1.47f, 1.37f);
        acc += min(delta, .095f);
        while (acc >= timestep && mode == Mode::Running) {
            acc -= timestep;
            sampleBindings();
            physics();
        }
    }
    void frame(const std::string &path = "") {
        float prox = 0, throttle = 0, turb = 0;
        for (auto &d : game.fleet) {
            float n = sat(1.f - glm::length(game.p - d.pose.p) / 45);
            if (d.heli())
                prox = max(n, prox);
            else if (n > turb) {
                throttle = d.pose.throttle;
                turb = n;
            }
        }
        int state = mode == Mode::Menu || mode == Mode::Supplies ? 0
                    : mode == Mode::Paused || hud.wires.open     ? 2
                    : mode == Mode::Shop                         ? 3
                    : mode == Mode::Finish                       ? 4
                    : game.dead                                  ? 5
                                                                 : 1;
        world.rewindPhase = rewind.active && mode == Mode::Running ? rewind.phase : -1;
        world.rewindSeconds = rewind.seconds;
        float back = world.rewindPhase < 0 ? 0 : sinf(world.rewindPhase * 3.14159265f);
        sound.volumes(hud.settings.master, hud.settings.music * (1 - back * .79f),
                      hud.settings.effects * (1 - back * .22f), back);
        sound.score(game.speed, game.chain, game.last / float(game.fleet.size() - 1), notes, state, hud.quiet,
                    game.seed);
        notes = 0;
        sound.turbine(turb, throttle);
        sound.update(frameTime, game.speed, game.floor < 0, prox, mode == Mode::Running);
        int w, h, x, y, ww, hh;
        SDL_GL_GetDrawableSize(window, &w, &h);
        SDL_GetWindowSize(window, &ww, &hh);
        if (w <= 0 || h <= 0 || ww <= 0 || hh <= 0)
            return;
        SDL_GetMouseState(&x, &y);
        world.render(game, w, h, tm, mode == Mode::Menu);
        hud.draw(game, world, mode, float(x) / ww, float(y) / hh, muted, scores[key()]);
        if (!path.empty())
            world.screenshot(path);
        SDL_GL_SwapWindow(window);
    }
    void verifyThemes() {
        themePath = "work/test-theme.txt";
        auto check = [&](size_t index) {
            if (world.themeIndex != index || glGetError() != GL_NO_ERROR)
                throw std::runtime_error("Theme selection failed");
        };
        auto click = [&](float x, float y, Action expected) {
            hud.draw(game, world, mode, x / hud.width, y / 810.f, muted, 0);
            if (hud.hot != expected)
                throw std::runtime_error("Theme selector hitbox failed");
            act(hud.hot);
        };
        const auto seed = game.seed;
        const auto difficulty = game.difficulty;
        check(0);
        const float right = hud.width * .954f;
        click(right - 327, 53, NextTheme);
        check(1);
        frame("work/menu-blue.png");
        world.setTheme(0);
        loadTheme();
        check(1);
        for (size_t i = 2; i < std::size(themes); i++) {
            keydown(SDLK_t);
            check(i);
            frame("work/menu-" + std::string(world.theme().name) + ".png");
        }
        keydown(SDLK_t);
        check(0);
        click(right - 521, 53, PrevTheme);
        check(std::size(themes) - 1);
        std::ofstream(themePath) << "INVALID\n";
        loadTheme();
        check(0);
        if (game.seed != seed || game.difficulty != difficulty || mode != Mode::Menu)
            throw std::runtime_error("Theme change affected the course");
    }
    void verifyModels() {
        auto type = [&](const std::string &text) {
            for (char k : text)
                keydown(k);
        };
        const auto seed = game.seed;
        const float initialTime = tm;
        keydown(SDLK_SLASH);
        keydown(SDLK_s);
        keydown(SDLK_ESCAPE);
        if (!running || selected != Avatar::Sova || !hud.command.empty())
            throw std::runtime_error("Command cancellation failed");
        type("/falcon");
        advance(.55f);
        if (world.avatar != Avatar::Peregrine || world.form != 1 || game.seed != seed || mode != Mode::Menu)
            throw std::runtime_error("Title transformation failed");
        frame("work/falcon.png");
        keydown(SDLK_t);
        frame("work/falcon-blue.png");
        act(PrevTheme);
        type("/soniic");
        advance(.55f);
        advance(.55f);
        if (world.avatar != Avatar::Sonic || world.form != 1 || game.seed != seed || mode != Mode::Menu)
            throw std::runtime_error("Runner activation failed");
        frame("work/sonic-title.png");
        keydown(SDLK_t);
        frame("work/sonic-blue.png");
        act(PrevTheme);
        act(PrevTheme);
        frame("work/sonic-mono.png");
        act(NextTheme);
        keydown(SDLK_RETURN);
        frame("work/sonic-start.png");
        keydown(SDLK_v);
        frame("work/sonic-view.png");
        if (!world.following)
            throw std::runtime_error("Chase camera failed");
        keydown(SDLK_v);
        game.pitch = -1.31f;
        frame("work/sonic-boots.png");
        game.pitch = -.35f;
        game.gliding = game.started = true;
        game.velocity.y = -3.6f;
        game.floor = -1;
        frame("work/sonic-glide.png");
        game.weapon = 1;
        frame("work/sonic-weapon.png");
        keydown(SDLK_v);
        frame("work/sonic-armed.png");
        keydown(SDLK_SLASH);
        auto before = game.time;
        advance(.5f);
        if (game.time != before)
            throw std::runtime_error("Game moved during command entry");
        type("soniic");
        if (selected != Avatar::Sova || world.chase || mode != Mode::Running || !hud.command.empty())
            throw std::runtime_error("In-flight command failed");
        act(Home);
        advance(.55f);
        tm = initialTime;
        if (world.form != 0 || game.seed != seed || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Suit reset failed");
    }
    void captureRunner(const std::string &first, const std::string &third) {
        world.avatar = Avatar::Sonic;
        world.form = 1;
        if (!first.empty())
            frame("work/sonic-" + first + ".png");
        world.chase = true;
        frame("work/sonic-" + third + ".png");
        world.chase = false;
        world.avatar = Avatar::Sova;
        world.form = 0;
    }
    void verifyEquipment() {
        auto check = [](bool pass, const char *name) {
            if (!pass || glGetError() != GL_NO_ERROR)
                throw std::runtime_error(name);
        };
        const float initial = tm;
        auto seed = game.run.root;
        auto diff = game.difficulty;
        hud.hasSave = true;
        hud.savedStage = 3;
        frame("work/continue.png");
        hud.hasSave = false;
        act(Play);
        auto &g = game;
        g.p = g.fleet[0].pose.world({1.02f, roof(0, 1.02f, g.boxZ), g.boxZ});
        g.started = true;
        for (int i = 0; i < 60; i++) {
            input.grab = true;
            physics();
        }
        check(g.atBox && g.mantle == 0 && !g.pulling, "Missing service rail");
        frame("work/panel.png");
        keydown(SDLK_e);
        float time = g.time;
        advance(.5f);
        auto &w = hud.wires;
        check(w.open && time == g.time, "Service lock failed");
        auto plug = [&](int a, int b) {
            w.pointer(g, {509, 286 + 88.f * a}, 1440, true);
            w.pointer(g, {931, 286 + 88.f * b}, 1440, false);
        };
        plug(0, 0);
        check(!w.connected && !g.run.cash && w.wrong == 0, "Wrong socket accepted");
        for (int j = 0; j < 4; j++) {
            plug(w.order[j], j);
            if (j == 2)
                frame("work/repair.png");
        }
        check(!w.open && g.run.cash == g.run.bounty(Run::Power), "Rewire failed");
        g.run.settle(Run::Power);
        check(g.run.cash == g.run.bounty(Run::Power), "Duplicate repair");
        keydown(SDLK_SPACE);
        for (int i = 0; i < 50; i++)
            physics();
        check(g.mantle < 0 && !g.dead, "Failed to vault");
        begin(seed, diff);
        keydown(SDLK_f);
        physics();
        check(g.rocket.active && !g.run.loaded, "Failed to launch");
        frame("work/rocket.png");
        keydown(SDLK_f);
        physics();
        check(!g.rocket.active && g.blastFX > 0, "Airburst failed");
        g.collect(g.p, 3);
        check(g.run.loaded && !g.run.scrap && !g.run.cash, "Reload failed");

        Run sample;
        sample.begin(1, {});
        sample.stage = 3;
        g.stage(sample, 0);
        g.run.loaded = false;
        input.jump = true;
        physics();
        for (int i = 0; i < 600 && g.foes[0].remaining() > .56f; i++)
            physics();
        input.jump = true;
        for (int i = 0; i < 96 && g.ride < 0; i++) {
            input.grab = true;
            physics();
        }
        check(g.clinging, "Missed FPV");
        for (int i = 0; i < 24; i++) {
            input.grab = true;
            physics();
        }
        frame("work/fpv.png");
        input.grab = input.fire = true;
        physics();
        check(!g.clinging && g.run.loaded && !g.run.cash, "Rip and reload failed");

        sample.stage = 6;
        g.stage(sample, 2);
        auto taxi = std::find_if(g.fleet.begin(), g.fleet.end(), [](auto &d) { return d.style == 6; });
        check(taxi != g.fleet.end(), "No taxi");
        g.p = taxi->pose.world({8, 4, 13});
        g.floor = -1;
        g.last = int(taxi - g.fleet.begin()) - 1;
        g.started = true;
        g.yaw = .55f + taxi->pose.yaw;
        g.pitch = -.37f;
        world.sky.smooth = true;
        frame("work/taxi.png");
        world.sky.smooth = false;
        begin(seed, diff);
        setMode(Mode::Menu);
        notes = 0;
        tm = initial;
    }
    void verify(std::string record) {
        tm = .33f;
        frame("work/menu.png");
        verifyThemes();
        verifySettings();
        verifyModels();
        verifyEquipment();
        keydown(SDLK_RETURN);
        frame("work/start.png");
        float old = game.pitch;
        game.pitch = -1.31f;
        frame("work/lookdown.png");
        game.pitch = old;
        for (int w = 1; w <= 3; w++) {
            game.weapon = w;
            frame("work/gun" + std::to_string(w) + ".png");
        }
        game.shotFX = .145f;
        frame("work/shot.png");
        game.shotFX = 0;
        game.pulseFX = .32f;
        frame("work/pulse.png");
        game.pulseFX = 0;
        game.weapon = 0;
        keydown(SDLK_ESCAPE);
        frame("work/pause.png");
        hud.draw(game, world, mode, .5f + 212.f / hud.width, 244.f / 810.f, muted, 0);
        if (hud.hot != NextTheme)
            throw std::runtime_error("Pause theme selector missing");
        act(hud.hot);
        frame("work/pause-blue.png");
        act(PrevTheme);
        keydown(SDLK_ESCAPE);
        keydown(SDLK_r);
        if (mode != Mode::Running || game.elapsed != 0 || game.attempt != 2)
            throw std::runtime_error("Restart failed");
        bool seen = false, burst = false;
        int count = 0;
        float expected = 0;
        const bool fullReplay = SDL_getenv("SLIPSTREAM_RENDER_ALL") != nullptr;
        frameTime = fullReplay ? timestep : 48 * timestep;
        auto start = std::chrono::steady_clock::now();
        std::ifstream file(record);
        if (!file)
            throw std::runtime_error("Replay missing");
        while (file >> expected >> game.yaw >> game.pitch >> input.x >> input.f >> input.jump >> input.hold >>
               input.dash >> input.dive >> input.grab >> input.fire) {
            physics();
            ++count;
            if (count == 104)
                frame("work/takeoff.png");
            if (count == 225) {
                frame("work/flight.png");
                captureRunner("", "flight");
            }
            if (game.flags & Touch && game.last == int(game.fleet.size()) - 2) {
                frame("work/aboard.png");
                float p = game.pitch, y = game.yaw;
                vec3 dir = game.fleet.back().pose.p - game.p;
                game.pitch = .12f;
                game.yaw = atan2f(-dir.x, -dir.z);
                frame("work/approach.png");
                game.pitch = p;
                game.yaw = y;
            }
            if (count == 407) {
                frame("work/crossing.png");
                captureRunner("jump", "run");
                keydown(SDLK_t);
                frame("work/crossing-blue.png");
                act(PrevTheme);
            }
            if (game.mantle >= 0 && !seen && game.lip.y - game.hook.y > 1.15f &&
                game.grip > .105f * game.gripDuration) {
                frame("work/catch.png");
                captureRunner("catch", "edge");
                seen = true;
            }
            if (game.dashLeft > 0 && !burst) {
                frame("work/burst.png");
                burst = true;
            }
            if (fullReplay || count % 48 == 0)
                frame();
            if (game.dead)
                throw std::runtime_error("Replay missed a surface");
        }
        auto proof = game;
        frame("work/complete.png");
        keydown(SDLK_t);
        frame("work/shop-blue.png");
        act(PrevTheme);
        if (mode != Mode::Shop)
            throw std::runtime_error("Missed the shop");
        auto cargo = game.run;
        keydown(SDLK_1);
        keydown(SDLK_RETURN);
        if (game.run.stage != 2 || mode != Mode::Running)
            throw std::runtime_error("Shop departure failed");
        begin(cargo.root, game.difficulty);
        game.run.stage = 3;
        game.weapon = 1;
        setMode(Mode::Running);
        game.spawn(Kite, 1, 3.8f);
        game.foes[0].pos = game.p + vec3(3, 3, -14);
        game.spawn(Hornet, -1, 2.4f);
        game.foes[1].pos = game.p + vec3(-2, .7f, -7);
        game.spawn(Dart, 1, 2.f);
        game.foes[2].pos = game.p + vec3(6, 1, -11);
        game.pitch = -.04f;
        game.started = true;
        frame("work/threats.png");
        game.foes[0].pos = game.p + vec3(0, 0, -1);
        game.foes[1].hp = game.foes[2].hp = 0;
        game.rideOn(0);
        for (int j = 0; j < 68; ++j) {
            game.tick({});
            game.rideTick({});
        }
        game.pitch = -.94f;
        frame("work/ride.png");
        game.dead = true;
        setMode(Mode::Lost);
        frame("work/lost.png");
        glFinish();
        float duration = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        if (fullReplay)
            std::cout << "Rendered full replay offscreen in " << duration << " s at " << world.w << "x"
                      << world.h << "\n";
        if (!proof.won || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Replay or GL validation failed");
        std::cout << count << " inputs, " << proof.grabs << " catches, " << proof.dashes << " bursts, finish "
                  << proof.elapsed << " s\n";
    }
    // The test pilot writes six tapes from an empty log. Re-enter each
    // transaction through the very same key handlers used by the window.
    void campaignTest(bool runner) {
        auto require = [](bool pass, const char *note) {
            if (!pass)
                throw std::runtime_error(note);
        };
        logPath = "work/test-beacon.txt";
        scorePath = "work/test-times.txt";
        log = {};
        begin(1, 0);
        setMode(Mode::Menu);
        if (runner) {
            for (char k : std::string("/soniic"))
                keydown(k);
            advance(.5f);
            require(world.avatar == Avatar::Sonic && world.form == 1, "Runner campaign setup failed");
        }
        keydown(SDLK_RETURN);
        const bool fullReplay = SDL_getenv("SLIPSTREAM_RENDER_ALL") != nullptr;
        bool seenPulse = false, seenShot = false, seenWave = false;
        int ticks = 0;
        auto start = std::chrono::steady_clock::now();
        for (int s = 1; s <= stages; s++) {
            require(mode == Mode::Running && game.run.stage == s, "Stage transition failed");
            if (runner) {
                keydown(SDLK_v);
                require(world.avatar == Avatar::Sonic && world.chase == bool(s % 2), "Camera switch failed");
            }
            std::ifstream file("work/stage-" + std::to_string(s) + ".txt");
            float expected;
            frame("work/start-" + std::to_string(s) + ".png");
            while (file >> expected >> game.yaw >> game.pitch >> input.x >> input.f >> input.jump >>
                   input.hold >> input.dash >> input.dive >> input.fire >> input.pulse >> input.board >>
                   input.grab) {
                require(game.time == expected && mode == Mode::Running, "Replay desynchronized");
                physics();
                tm += timestep;
                ticks++;
                if (fullReplay || ticks % 72 == 0)
                    frame();
                if (game.flags & Pulse && !seenPulse) {
                    seenPulse = true;
                    frame("work/emp.png");
                }
                if (game.flags & Fire && !seenShot) {
                    seenShot = true;
                    frame("work/volley.png");
                }
                if (s == 6 && game.time > .86f && !seenWave) {
                    seenWave = true;
                    frame("work/swarm.png");
                }
                require(!game.dead, "Campaign pilot died");
            }
            require(game.won && log.bestStage == s, "Failed to board");
            if (mode == Mode::Shop)
                game.shopTime = .625f * s;
            frame("work/hold-" + std::to_string(s) + ".png");
            if (s == stages)
                break;
            if (s % 2 == 1) {
                require(mode == Mode::Shop, "No merchant");
                int cost = game.run.cash;
                keydown(SDLK_ESCAPE);
                keydown(SDLK_ESCAPE);
                require(mode == Mode::Shop && game.run.cash == cost, "Shop pause altered inventory");
                keydown(s == 3 ? SDLK_3 : SDLK_1);
                require(cost > game.run.cash, "Purchase failed");
                frame();
                keydown(SDLK_RETURN);
            } else {
                require(mode == Mode::Supplies, "No supplies");
                keydown(SDLK_1);
            }
        }
        glFinish();
        require(mode == Mode::Finish && log.convoys == 1 && seenPulse && seenShot &&
                    glGetError() == GL_NO_ERROR,
                "End state failed");
        std::cout << "Six stages via SDL, " << ticks << " inputs, " << game.run.kills << " intercepts, "
                  << log.parts << " permanent parts, "
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                  << " s wall time\n";
        int delivered = log.parts;
        log = {};
        scores.clear();
        readProfile();
        require(log.parts == delivered && log.convoys == 1 && scores[key()] > 0 &&
                    abs(scores[key()] - game.run.clock) < .01f,
                "Profile reload failed");
        keydown(SDLK_r);
        require(game.run.stage == 1 && game.run.scrap == 2 && game.run.hearts == 4 && game.run.upgrades == 0,
                "Persistent unlocks failed");
    }
    ~App() {
        if (gl)
            SDL_GL_DeleteContext(gl);
        if (window)
            SDL_DestroyWindow(window);
    }
};
int main(int argc, char **argv) {
    int result = 0;
    try {
        App a;
        uint32_t seed = a.seeds();
        int diff = 1;
        std::string record;
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            if (arg == "--seed" && i + 1 < argc)
                seed = std::stoul(argv[++i], nullptr, 16);
            else if (arg == "--difficulty" && i + 1 < argc)
                diff = std::stoi(argv[++i]);
            else if (arg == "--verify" && i + 1 < argc)
                record = argv[++i];
            else {
                std::cout << "Slipstream [--seed hex] [--difficulty 0|1|2] [--verify input-file]\n";
                return 0;
            }
        }
        a.init(seed, diff, !record.empty());
        if (record == "rewind")
            a.verifyRewind();
        else if (record == "atm")
            a.verifyATM();
        else if (record == "checkpoint")
            a.verifyCheckpoint();
        else if (record == "campaign" || record == "runner")
            a.campaignTest(record == "runner");
        else if (!record.empty())
            a.verify(record);
        else {
            auto last = std::chrono::steady_clock::now();
            while (a.running) {
                auto current = std::chrono::steady_clock::now();
                float dt = std::chrono::duration<float>(current - last).count();
                last = current;
                a.events();
                a.advance(dt);
                a.frame();
                if (SDL_GetWindowFlags(a.window) & SDL_WINDOW_MINIMIZED)
                    SDL_Delay(80);
                else if (a.mode != Mode::Running)
                    SDL_Delay(6);
            }
        }
    } catch (const std::exception &e) {
        std::cerr << "Slipstream: " << e.what() << "\n";
        result = 1;
    }
    SDL_Quit();
    return result;
}
