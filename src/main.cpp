#include "sound.hpp"
#include "telemetry.hpp"
#include "checkpoint.hpp"
#include "campaign.hpp"
#include "savefile.hpp"
#include "bank.hpp"
#include "rewind.hpp"
#include "siegetest.inc"
#include <png.h>
#include "ui.hpp"
#include "gamepad.hpp"
#include "runner.hpp"
#include "online.hpp"
#include "room_http.hpp"
#include <SDL.h>
#include "reel.hpp"
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include "replay_export.hpp"
#define SLIPSTREAM_LOCAL_MOVIE
#endif
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>

#if !defined(SLIPSTREAM_PLAYTEST) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && (defined(_WIN32) || defined(__linux__))
#include "update.hpp"
#define SLIPSTREAM_DESKTOP_UPDATER
#endif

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
// Shared with Rookfall's story_launch.hpp. A window close still returns 0.
static constexpr int rookfallMenu = 30;
#ifdef SLIPSTREAM_VR
#ifdef SLIPSTREAM_QUEST
#include "questflight.hpp"
using SteamFlight=QuestFlight;
#else
#include "steamflight.hpp"
#endif
#endif
struct App {
#ifdef SLIPSTREAM_VR
    SteamFlight *vrFlight=nullptr;
#endif

    // Cap presentation only. Physics and scrap consumption stay at 144 Hz.
    int frameLimit() const {
        int limit = hud.settings.limit();
        if (hud.reel.exporting) return 0;
        if (hud.reel.open) return limit;
        if (world.opening < 0 && world.room < 0 && world.ending < 0 && mode != Mode::Running)
            return 30;
        return limit;
    }
    Rewind rewind;
    Telemetry telemetry;
    float entryWipe = 0;
    bool resetPressed = false, resetPointer = false;
    void cancelReset() {
        resetPressed = resetPointer = false;
        hud.resetProgress = 0;
    }
    bool advanceReset(float delta, bool held) {
        if (hud.room.active() || !held || !resetPressed || hud.atm.open || hud.wires.open || hud.settings.open ||
            !hud.command.empty() || (mode == Mode::Running && (rewind.active || game.dead))) {
            cancelReset();
            return false;
        }
        // One positive edge per attempt. A stalled frame cannot complete a hold.
        hud.resetProgress += clamp(delta, 0.f, .1f) / .8f;
        if (hud.resetProgress < 1)
            return false;
        cancelReset();
        restartRun();
        return true;
    }
    bool portraitCheck = false;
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
    bool preview = false;
    bool muted = false, running = true, full = false, testing = false;
    float tm = 0, wait = 0, acc = 0, frameTime = .01f;
    float displayedTime() const {
        if (hud.stunt.active() || hud.school.open) return 0.f;
        auto found=scores.find(key());
        return found==scores.end()?0.f:found->second;
    }
    uint64_t key() const {
        // Preserve the existing Standard time table. Compare other runs
        // only with the same route, course difficulty and tuning.
        uint64_t route = uint64_t(game.run.root) * 3 + game.difficulty;
        const auto &r = game.rules;
        if (r == FlightRules{}) return route;
        uint64_t id = route;
        for (int x : {r.coyoteMs, r.reachPct, r.enemiesPct, r.damagePct, r.rewinds, r.airControlPct,
                      r.bufferMs, r.attackPct, r.immunityMs, r.timeSlipPct})
            id = (id ^ uint64_t(x)) * 1099511628211ULL;
        if (r.peaceful)
            id = (id ^ 1ULL) * 1099511628211ULL;
        return id | (1ULL << 63);
    }
    bool inheritedDisplay = false, storyMenu = false, returning = false;
    // The host keeps its GL context between visits. Reuse its flight meshes,
    // font atlas and shader programs, but start with fresh game and UI state.
    struct FlightGraphics {
        Renderer world;
        HUD hud;
        FlightGraphics() {
            world.init();
            world.effects.upload(nullptr, 0, true);
            hud.init();
        }
    };
    FlightGraphics *shared = nullptr;
    const char *profileName(bool story) const {
#ifdef SLIPSTREAM_PLAYTEST
        return preview ? "Slipstream-095-test-preview" : story ? "Slipstream-095-test-story" : "Slipstream-095-test";
#else
        return preview ? "Slipstream-preview" : story ? "Slipstream-story" : "Slipstream";
#endif
    }
    void init(uint32_t seed, int diff, bool check, bool story = false, SDL_Window *host = nullptr) {
        testing = check;
#ifdef SLIPSTREAM_QUEST
        SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE,"0");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        hud.pad.enabled=false;
#endif
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
        storyMenu = story;
#endif
#ifdef __ANDROID__
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
        full = true;
        constexpr auto windowMode = SDL_WINDOW_FULLSCREEN_DESKTOP;
#else
        constexpr auto windowMode = SDL_WINDOW_RESIZABLE;
#endif
#ifdef __EMSCRIPTEN__
        hud.pad.enabled = EM_ASM_INT({ return matchMedia('(pointer:coarse)').matches; });
#endif
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
        SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
        if (host) {
            if (SDL_GL_GetCurrentWindow() != host || !SDL_GL_GetCurrentContext())
                throw std::runtime_error("Missing Rookfall graphics context");
            window = host;
            gl = SDL_GL_GetCurrentContext();
            inheritedDisplay = storyMenu = true;
            full = (SDL_GetWindowFlags(host) & SDL_WINDOW_FULLSCREEN) != 0;
            if (SDL_InitSubSystem(SDL_INIT_TIMER) < 0)
                throw std::runtime_error(SDL_GetError());
        } else {
            if (check) {
#ifndef _WIN32
                SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1);
                SDL_setenv("SDL_VIDEO_DRIVER", "offscreen", 1);
#else
                // A hidden WGL context exercises the same driver as normal play.
                SDL_setenv("SDL_VIDEODRIVER", "windows", 1);
#endif
                SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
                SDL_setenv("SDL_AUDIO_DRIVER", "dummy", 1);
            }
            if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS) < 0)
                throw std::runtime_error(SDL_GetError());
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
#ifdef SLIP_GLES
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
            SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
            SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
            SDL_Rect bounds{0, 0, 1680, 1050};
            if (!check)
                SDL_GetDisplayUsableBounds(0, &bounds);
            int w = check ? 1440 : min({1600, int(bounds.w * .86f), int(bounds.h * 1.52f)});
            window =
                SDL_CreateWindow("Slipstream", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, portraitCheck ? 1440 : w * 9 / 16,
                                 SDL_WINDOW_OPENGL | windowMode | SDL_WINDOW_ALLOW_HIGHDPI |
                                     (check ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN));
            if (!window)
                throw std::runtime_error(SDL_GetError());
            iconFor(window);
#ifndef __ANDROID__
            hud.canResize = true;
#ifdef __EMSCRIPTEN__
            hud.portraitLock = EM_ASM_INT({return Module['canvas'].classList.contains('portrait');});
#else
            SDL_SetWindowMinimumSize(window, 288, 400);
#endif
#endif
            gl = SDL_GL_CreateContext(window);
            // The offscreen SDL driver keeps the initial pbuffer even after
            // SDL_SetWindowSize. Allocate enough for both test orientations.
            if (portraitCheck)
                SDL_SetWindowSize(window, w, w * 9 / 16);
            if (!gl)
                throw std::runtime_error(SDL_GetError());
        }
        loadOpenGL();
        if (host) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glUseProgram(0);
            glBindVertexArray(0);
            glActiveTexture(GL_TEXTURE0);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_CULL_FACE);
            glDisable(GL_BLEND);
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        }
        std::cout << "SDL driver " << SDL_GetCurrentVideoDriver() << ", GL " << glGetString(GL_RENDERER)
                  << "\n";
        SDL_GL_SetSwapInterval(check ? 0 : 1);
        if (host) {
            static FlightGraphics graphics;
            shared = &graphics;
            world = graphics.world;
            hud = graphics.hud;
            world.applyTheme();
        } else {
            world.init();
            hud.init();
        }

#ifdef SLIPSTREAM_PLAYTEST
        if (!host)
            SDL_SetWindowTitle(window, "Slipstream 0.95 playtest");
#endif
        hud.fromRookfall = storyMenu;
        hud.offerIntro = !preview && !inheritedDisplay && !storyMenu && !story;
        if (!sound.open())
            std::cerr << "Audio unavailable, will retry: " << SDL_GetError() << "\n";
        if (!check) {
            // The ending shortcut can lead into a full run. Give that run
            // its own durable profile without touching either campaign.
            if (char *dir = SDL_GetPrefPath("Aridlin", profileName(story))) {
                // SDL supplies UTF-8 with a trailing directory separator on every platform.
                std::string prefs(dir);
                SDL_free(dir);
                themePath = prefs + "theme.txt";
                schoolFile = prefs + "school-v1.txt";
                campaignSave::refresh(themePath);
                campaignSave::refresh(schoolFile);
                loadCampaigns(prefs);
                readSchool();
            } else {
                hud.saveFailed = true;
                std::cerr << "Profile folder unavailable: " << SDL_GetError() << "\n";
            }
        }
        if (!check) startPad();
        begin(seed, diff);
    }
    void updateLoadout(Run &run) const {
        run.peaceful = hud.settings.rules.peaceful;
        if (!run.peaceful)
            run.setRewinds(hud.settings.rules.rewinds);
        run.quietFlight = hud.settings.rules.enemiesPct < 50;
    }
    void applyRules() {
        // A board always uses the settings selected at launch.
        if (game.convoy.active || hud.room.active() || game.team.drill)
            return;
        const bool changed = game.rules.peaceful != hud.settings.rules.peaceful;
        if (changed && rewind.active)
            rewind.advance(game, 2.f);
        game.rules = hud.settings.rules;
        updateLoadout(game.run);
        if (!changed)
            return;
        rewind.reset();
        review.tape.cut();
        game.echo = {};
        game.syncHands();
        game.scrapTicks = 0;
        if (game.rules.peaceful) {
            // A pilot can enter this mode on a live enemy or mid-pull.
            game.ride = game.rocket.target = -1;
            game.panelPose = game.panelProgress = game.rideBuffer = 0;
            game.foes = {};
            game.flagship = false;
            game.shellLeft = game.flakFX = game.pulseFX = game.harpoonFX = 0;
            game.releaseHarpoon();
        }
        if (mode == Mode::Shop)
            game.run.restock();
    }
#include "wardrobe.inc"
#include "briefing.inc"
#include "school.inc"
#include "settings.inc"
#include "online.inc"
#include "distance.inc"
#include "planner.inc"
#include "trial.inc"
#include "reel_export.inc"
#include "reel.inc"
#include "reeltest.inc"
#include "plannertest.inc"
#include "checkpoint.inc"
#include "slots.inc"
#include "bank.inc"
#include "atmtest.inc"
#include "rewindtest.inc"
#include "damagetest.inc"
#include "supplytest.inc"
#include "console.inc"
#include "crewtest.inc"
#include "touch.inc"
#include "gamepad.inc"
#include "crossingtest.inc"
#include "journeytest.inc"
#include "portraittest.inc"
#include "firstreadtest.inc"
#include "echotest.inc"
#include "thermaltest.inc"
#include "acetest.inc"
#include "rigtest.inc"
#include "depthtest.inc"
#include "stunttest.inc"
#include "refuelflight.inc"
    void interact() {
        if (!hud.school.open && !hud.trial.active && game.mantle == game.boxCraft && game.atBox && !game.pulling &&
            !(game.run.completed & Run::Power)) {
            hud.wires.begin(game.seed);
            input = {};
            if (!testing) {
                SDL_SetRelativeMouseMode(SDL_FALSE);
                SDL_ShowCursor(hud.controller.active ? SDL_DISABLE : SDL_ENABLE);
            }
        } else
            input.board = true;
    }
    void readProfile() {
        campaignSave::readBook(logPath,log);
        readScores();
    }
    void readScores() {
        std::ifstream scoresFile(savefile::path(scorePath));
        uint64_t id;
        float v;
        while (scoresFile >> id >> v)
            if (std::isfinite(v) && v > 0)
                scores[id] = v;
    }
    Run rollRun(uint32_t seed, const Logbook &book, const bko::Bank &funds) {
        Run r;
        r.begin(seed, book);
        // Currency is drawn once per fresh attempt, independent of the route.
        auto &draw = testing ? replayCurrencies : seeds;
        do {
            r.tender = draw();
        } while (bank::currencyIndex(r.tender) == bank::currencyIndex(game.run.tender));
        r.startGear(funds.upgrades);
        updateLoadout(r);
        return r;
    }
    void begin(uint32_t seed, int diff, int attempt = 1) {
        rewind.reset();
        auto r=rollRun(seed,log,account);
        game.rules = hud.settings.rules;
        review.clear(hud.reel);
        game.stage(r, diff);
        game.attempt = attempt;
    }
    void setMode(Mode m) {
        if (m == Mode::Menu || (m == Mode::Running && !game.started))
            hud.flightRadio.clearFlight();
        if (hud.reel.open) reviewAction(ReelClose);
        if (m == Mode::Menu || hud.room.active() || (m == Mode::Running && !game.started))
            review.clear(hud.reel);
        if (m == Mode::Menu) {
            hud.cleanFlight = false;
            hud.wardrobe.award = 0;
        }
        cancelReset();
        input = {};
        hud.pad.clear();
        hud.contracts = false;
        hud.atm.close();
        if (hud.wires.open)
            hud.wires.close(game);
        acc = 0;
        if (m != Mode::Finish)
            world.ending = -1;
        if (m == Mode::Paused)
            resume = mode;
        mode = m;
        hud.hot = None;
        hud.command.clear();
        game.shop = m == Mode::Shop || m == Mode::Supplies || m == Mode::Finish;
        if (!testing) {
            const bool captured=m==Mode::Running && !hud.offer.active();
            SDL_SetRelativeMouseMode(captured && !hud.pad.enabled ? SDL_TRUE : SDL_FALSE);
            SDL_ShowCursor(captured || hud.controller.active ? SDL_DISABLE : SDL_ENABLE);
            SDL_GetRelativeMouseState(nullptr, nullptr);
        }
    }
    void finish() {
        auto &run = game.run;
        run.deliver(game.elapsed, game.goal(), game.perfects);
        telemetry.delivered(game);
        hud.wardrobe.award = 0;
        for (int i = 1; i < Wardrobe::count; ++i)
            if (log.bestStage < Wardrobe::patterns[i].flight && run.stage == Wardrobe::patterns[i].flight)
                hud.wardrobe.award = i;
        log = run.book;
        // The small progress mirror must never get ahead of the authoritative save.
        bookDirty = !logPath.empty();
        if (testing && checkpointFile.empty())
            persistBook();
        if (run.stage < stages) {
            setMode(run.stage % 2 ? Mode::Shop : Mode::Supplies);
            saveCheckpoint();
            return;
        }
        if (scores[key()] == 0 || scores[key()] > run.clock) {
            scores[key()] = run.clock;
            if (!scorePath.empty()) {
                std::ostringstream out;
                for (auto [id, v] : scores)
                    if (v > 0)
                        out << id << " " << v << "\n";
                if (!out || !savefile::write(scorePath, out.str()))
                    std::cerr << "Could not save best time\n";
            }
        }
        clearCheckpoint();
        setMode(Mode::Finish);
        game.shopTime = 0;
        entryWipe = 0;
        world.ending = 0;
    }
    uint32_t freshRoute() {
        uint32_t route;
        do {
            route = seeds();
        } while (route == game.run.root || (hud.hasSave && route == savedRun.run.root));
        return route;
    }
    void restartRun() {
        if (game.team.drill) {
            crewDrill(game.team.drill);
            return;
        }
        if(hud.trial.active) {trialStart();return;}
        if (game.convoy.active) {
            startDistance(game.convoy.day != 0, game.convoy.custom ? &game.convoy.plan : nullptr);
            return;
        }
        begin(freshRoute(), game.difficulty, game.attempt + 1);
        if (!hud.console.practice)
            telemetry.start(game);
        setMode(Mode::Running);
        saveCheckpoint();
    }
    // Practice never uses begin(), which consumes the next shop seed and
    // starts a real attempted run. Keep the exact pre-rolled title route.
    std::unique_ptr<Game> beforeIntro;
    bool oldChase = false;
    void playIntro() {
        if (!hud.stunt.active()) {
            if (mode != Mode::Menu || storyMenu || inheritedDisplay || preview ||
                hud.room.active() || hud.settings.rules.peaceful || hud.console.practice)
                return;
            oldChase = world.chase;
            beforeIntro = std::make_unique<Game>(std::move(game));
        }
        hud.stunt.reset(game);
        notes = 0;
        world.chase = true;
        setMode(Mode::Running);
    }
    void endIntro(bool start) {
        if (!beforeIntro)
            return;
        game = std::move(*beforeIntro);
        beforeIntro.reset();
        world.chase = oldChase;
        hud.stunt = {};
        notes = 0;
        setMode(Mode::Menu);
        // Existing saves are only resumed explicitly from the title.
        if (start && !hud.hasSave) {
            skipWarmUp=true;
            act(Play);
            skipWarmUp=false;
        }
    }
    void introTick() {
        auto &lesson = hud.stunt;
        lesson.tick(game, input);
        input = {};
        if (game.flags) {
            notes |= game.flags;
            sound.battle(game);
            if (game.flags & Touch)
                sound.land(game.slam);
            if (game.flags & Catch)
                sound.grab();
        }
        if (lesson.phase == Stunt::Landed)
            setMode(Mode::Paused);
    }
    void act(int id) {
        if(hud.offer.active() && id!=Mute) { offerAction(id); return; }
        if(hud.slots.open || id==SlotOpen) { slotAction(id); return; }
        if(hud.school.open || id==SchoolOpen) { schoolAction(id); return; }
        if (hud.wardrobe.open || id == SuitOpen) { suitAction(id); return; }
        if (hud.reel.open || id == ReelOpen) { reviewAction(id); return; }
        if (hud.trial.open || hud.trial.active || id == TrialOpen) {
            trialAction(id);
            return;
        }
        if (hud.planner.open || id == EditEndless) {
            if (mode == Mode::Menu && !hud.room.active() && !hud.settings.open && !hud.console.open)
                planAction(id);
            return;
        }
        if (id == Intro) {
            playIntro();
            return;
        }
        if (hud.stunt.active()) {
            if (id == IntroExit || id == IntroDone)
                endIntro(id == IntroDone && hud.stunt.phase == Stunt::Landed);
            else if (id == Play && mode == Mode::Paused && hud.stunt.phase != Stunt::Landed)
                setMode(Mode::Running);
            return;
        }
        if (id >= OpenMultiplayer) {
            roomAction(id);
            return;
        }
        if (hud.room.active() && (hud.room.overlay() ||
            !(id == Mute || id == Full || (id == Play && mode == Mode::Paused) ||
              (id >= BuyA && id <= Requisition) || id == SellLeft || id == SellRight)))
            return;
        switch (id) {
        case ToggleFlightHUD:
            if (mode == Mode::Paused && !hud.room.active() && !hud.stunt.active())
                hud.cleanFlight = !hud.cleanFlight;
            break;
        case BuyAirburst:
        case BuyMinigun:
            if (mode == Mode::Paused && game.rules.peaceful && resume == Mode::Running && !rewind.active &&
                game.run.buyModule(id == BuyMinigun ? Run::Minigun : Run::Airburst))
                notes |= Purchase;
            break;
        case Endless:
        case Daily:
            if (mode == Mode::Menu)
                startDistance(id == Daily);
            break;
        case ContinueRun:
            if (mode == Mode::Menu && hud.hasSave) {
                resumeCheckpoint();
                if (mode != Mode::Menu)
                    telemetry.start(game, true);
            }
            break;
        case Play:
            if (mode == Mode::Menu) {
                if(hud.console.practice || (testing && campaigns.empty())) {
                    begin(game.run.root, game.difficulty);
                    startSelectedFlight();
                    saveCheckpoint();
                } else if(hud.hasSave || invalidMarker || hud.saveFailed) {
                    openSlots(true);
                } else {
                    chooseSlot(hud.slots.current,true,false);
                }
            } else if (mode == Mode::Paused)
                setMode(resume);
            break;
        case Prev:
        case Next:
            begin(game.run.root, (game.difficulty + (id == Prev ? 2 : 1)) % 3);
            break;
        case New:
            if (mode==Mode::Lost && hud.hasSave && !game.convoy.active && !hud.console.practice) {
                begin(freshRoute(), game.difficulty);
                setMode(Mode::Menu);
                openSlots(true);
                break;
            }
            if (game.convoy.active) {
                restartRun();
                break;
            }
            begin(freshRoute(), game.difficulty);
            if (mode != Mode::Menu) {
                if (!hud.console.practice)
                    telemetry.start(game);
                setMode(Mode::Running);
                saveCheckpoint();
            }
            break;
        case Retry:
            if (game.convoy.active)
                restartRun();
            else if (mode == Mode::Lost && hud.hasSave && (savedRun.anchored || savedRun.run.beacon())) {
                setMode(Mode::Menu);
                act(ContinueRun);
            } else
                restartRun();
            break;
        case PrevTheme:
        case NextTheme:
            cycleTheme(id == PrevTheme);
            break;
        case ToggleMusic:
            hud.quiet = !hud.quiet;
            saveTheme();
            break;
        case SellLeft:
        case SellRight:
            if(mode==Mode::Shop && game.run.sell(id==SellLeft?1:2)) {
                notes |= Purchase;
                saveCheckpoint();
            }
            break;
        case BuyA:
        case BuyB:
        case BuyC:
        case Shuffle:
            if (mode == Mode::Shop && game.run.buy(id - BuyA)) {
                if (id != Shuffle && !hud.room.active())
                    telemetry.purchase();
                notes |= Purchase;
                saveCheckpoint();
            }
            break;
        case Depart:
        case Heal:
        case Salvage:
        case Requisition: {
            if (mode != Mode::Shop && mode != Mode::Supplies)
                break;
            Run r = game.run;
            if (mode == Mode::Supplies) {
                if (!r.takeSupply(id == Depart ? r.suggestSupply() : id - Heal))
                    break;
                notes |= Purchase;
            }
            if (hud.room.active()) {
                game.run = r;
                readyRoom();
                return;
            }
            r.stage++;
            int attempt = game.attempt;
            game.rules = hud.settings.rules;
            updateLoadout(r);
            review.clear(hud.reel);
            game.stage(r, game.difficulty);
            telemetry.next(game);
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
        case Portrait:
            togglePortrait();
            break;
        case Full:
#ifdef __ANDROID__
            break;
#endif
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
            if (game.convoy.custom) world.chase = cameraBeforePlan;
            leaveSandbox();
            telemetry.leave();
            if (storyMenu) {
                returning = true;
                running = false;
                break;
            }
            // Pre-roll the next run so the menu shows the route it will launch.
            begin(freshRoute(), game.difficulty);
            setMode(Mode::Menu);
            break;
        case Quit:
            returning = storyMenu;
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
            if (auto next = alternatePilot(std::string_view(line).substr(1)); next != Avatar::Sova) {
                selected = selected == next ? Avatar::Sova : next;
                world.chase = false;
                line.clear();
            }
        }
        return true;
    }
    void blackSun() {
        // Keep a returning player's current flight or shop intact.
        // The movie borrows the camera without advancing the simulation.
        world.room = 0;
        world.opening = 0;
        entryWipe = 0;
        input = {};
        acc = 0;
    }
    void verifyBlackSun() {
        if (!testing)
            throw std::runtime_error("Run the reveal check offscreen");
        if (mode == Mode::Menu)
            act(Play);
        blackSun();
        const auto start = game.time;
        for (int j = 0; j < 516; ++j) {
            if (j % 15 == 0 || j == 109 || j == 143 || j == 166 || j == 194)
                frame("work/room-" + std::to_string(j) + ".png");
            advance(1.f / 30.f);
        }
        if (world.room >= 0 || !hud.offer.active() || game.time != start)
            throw std::runtime_error("Missing training offer after Aurelia");
        keydown(SDLK_ESCAPE);
        keydown(SDLK_y);
        keydown(SDLK_ESCAPE);
        for (int j = 0; j < 188; ++j)
            advance(1.f / 60.f);
        if (!hud.school.flying || !hud.school.mission || !beforeSchool || beforeSchool->time != start)
            throw std::runtime_error("Training did not suspend the mission");
        keydown(SDLK_ESCAPE);
        keydown(SDLK_ESCAPE);
        if (beforeSchool || world.opening != 0 || game.time != start)
            throw std::runtime_error("Training to departure failed");
        for (int j = 0; j < 392; ++j) {
            if (j % 30 == 0)
                frame();
            advance(1.f / 30.f);
        }
        if (world.opening >= 0 || game.time <= start || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Departure to flight failed");
        blackSun();
        keydown(SDLK_SPACE);
        if (world.room >= 0 || !hud.offer.active())
            throw std::runtime_error("Room skip bypassed training");
        keydown(SDLK_ESCAPE);
        keydown(SDLK_n);
        keydown(SDLK_ESCAPE);
        if (hud.offer.active() || world.opening != 0)
            throw std::runtime_error("Refusal did not start departure");
        keydown(SDLK_ESCAPE);
        if (input.jump || world.opening >= 0)
            throw std::runtime_error("Skipped into a jump");
        std::cout << "Aurelia, training, refusal, theft and first flight passed\n";
    }
    void skipOpening() {
        if (world.room >= 0) {
            world.room = -1;
            // The meeting owns this choice, even with an existing checkpoint or medals.
            startOffer(true, true);
            return;
        }
        world.opening = -1;
        entryWipe = .32f;
        input = {};
        acc = 0;
        sound.land(.65f);
        SDL_GetRelativeMouseState(nullptr, nullptr);
    }
    void advanceOpening(float dt) {
        if(hud.offer.active()) { advanceOffer(min(dt,.095f)); return; }
        if (world.room >= 0) {
            float was = world.room;
            world.room += min(dt, .095f);
            if (was < 3.60f && world.room >= 3.60f)
                sound.floorCreak();
            if (world.room >= 17)
                skipOpening();
            return;
        }
        float a = world.opening, b = a + min(dt, .095f);
        auto cue = [&](float at) { return a < at && b >= at; };
        if (cue(1.47f) || cue(9.25f))
            sound.dash();
        if (cue(3.9f) || cue(5.5f))
            sound.grab();
        for (float t : {6.60f, 6.93f, 7.12f, 7.46f, 7.76f, 8.05f, 8.32f, 8.58f, 8.84f, 9.10f})
            if (cue(t))
                sound.step();
        if (cue(11.55f))
            sound.land(1.f);
        world.opening = b;
        if (b >= 12.82f)
            skipOpening();
    }
    void verifyOpening() {
        if (!testing)
            throw std::runtime_error("Only available offscreen");
        act(Play);
        world.opening = 0;
        bool full = SDL_getenv("SLIPSTREAM_INTRO_FRAMES");
        if (full)
            std::filesystem::create_directories("work/intro");
        for (int j = 0; j < 390; ++j) {
            if (full || j % 6 == 0)
                frame(std::string(full ? "work/intro/" : "work/opening-") + std::to_string(j) + ".png");
            advance(1.f / 30);
        }
        if (world.opening >= 0 || !game.time || game.started || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Opening transition failed");
        world.opening = 2;
        keydown(SDLK_SPACE);
        if (world.opening >= 0 || input.jump)
            throw std::runtime_error("Opening skip leaked a jump");
        std::cout << "Departure, clean handoff and skip input passed\n";
    }
    SDL_Rect previousWindow{};
    bool wasFull = false, wasMaximized = false;
    void togglePortrait() {
        if (!hud.canResize || inheritedDisplay)
            return;
#ifdef __EMSCRIPTEN__
        hud.portraitLock = EM_ASM_INT({return Module['canvas'].classList.toggle('portrait');});
#elif !defined(__ANDROID__)
        if (!hud.portraitLock) {
            wasFull = full;
            wasMaximized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
        }
        if (full && SDL_SetWindowFullscreen(window, 0) != 0)
            return;
        full = hud.settings.fullscreen = false;
        SDL_RestoreWindow(window);
        SDL_Rect target = previousWindow;
        if (!hud.portraitLock) {
            SDL_GetWindowPosition(window, &previousWindow.x, &previousWindow.y);
            SDL_GetWindowSize(window, &previousWindow.w, &previousWindow.h);
            SDL_Rect screen{0, 0, 1440, 1344};
            if (!testing)
                SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(window), &screen);
            const int unit = std::clamp(std::min((screen.h - 64) / 16, (screen.w - 24) / 9), 32, 120);
            target = {screen.x + (screen.w - unit * 9) / 2, screen.y + (screen.h - unit * 16) / 2,
                      unit * 9, unit * 16};
        }
        SDL_SetWindowSize(window, target.w, target.h);
        SDL_SetWindowPosition(window, target.x, target.y);
        hud.portraitLock = !hud.portraitLock;
        if (!hud.portraitLock) {
            if (wasMaximized)
                SDL_MaximizeWindow(window);
            if (wasFull && SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP) == 0)
                full = hud.settings.fullscreen = true;
        }
#endif
    }
    void keydown(SDL_Keycode k) {
        if(hud.offer.active()) { offerKey(k); return; }
        if(hud.slots.open) { slotKey(k); return; }
        if(hud.school.open) { schoolKey(k); return; }
        if (hud.wardrobe.open) { suitKey(k); return; }
        if (hud.reel.open) {reviewKey(k);return;}
        if (k == SDLK_F8 && reviewAllowed()) {reviewAction(ReelOpen);return;}
        if (hud.stunt.active()) {
            if (k == SDLK_ESCAPE)
                act(IntroExit);
            else if (mode == Mode::Paused) {
                if (k == SDLK_g)
                    act(Intro);
                if (k == SDLK_RETURN)
                    act(hud.stunt.phase == Stunt::Landed ? IntroDone : Play);
            } else
                runKey(k);
            return;
        }
        if (world.ending >= 0) {
            if (k == SDLK_SPACE || k == SDLK_ESCAPE || k == SDLK_RETURN) {
                world.ending = -1;
                entryWipe = .32f;
            }
            if (k == SDLK_m)
                act(Mute);
            return;
        }
        if (world.opening >= 0) {
            if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_ESCAPE ||
                hud.settings.match(k) == Settings::Jump)
                skipOpening();
            if (k == SDLK_m)
                act(Mute);
            return;
        }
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
        if (trialKey(k)) return;
        if (planKey(k))
            return;
        if (roomKey(k))
            return;
        if (!hud.room.active() && !hud.settings.open && consoleKey(k))
            return;
        if (!hud.room.active() && settingsKey(k))
            return;
        if (!hud.room.active() && commandKey(k))
            return;
        if (mode == Mode::Paused && !hud.room.active() &&
            (k == SDLK_h || (game.rules.peaceful && (k == SDLK_1 || k == SDLK_2)))) {
            act(k == SDLK_1 ? BuyAirburst : k == SDLK_2 ? BuyMinigun : ToggleFlightHUD);
            return;
        }
        if (mode == Mode::Menu && k == SDLK_l) { act(SlotOpen); return; }
        if (mode == Mode::Menu && k == SDLK_k) { act(SchoolOpen); return; }
        if (mode == Mode::Menu && k == SDLK_i) {
            act(SuitOpen);
            return;
        }
        if (mode == Mode::Menu && k == SDLK_g) {
            act(Intro);
            return;
        }
        if (mode == Mode::Menu && (k == SDLK_e || k == SDLK_d)) {
            act(k == SDLK_e ? Endless : Daily);
            return;
        }
        if (k == SDLK_t) {
            act(NextTheme);
            return;
        }
        if (k == SDLK_b && mode != Mode::Running) {
            act(ToggleMusic);
            return;
        }
        if (k == SDLK_m) {
            act(Mute);
            return;
        }
        if (k == SDLK_F9 && hud.settings.match(k) < 0) {
            act(Portrait);
            return;
        }
        if (k == SDLK_F11 || (k == SDLK_f && mode == Mode::Menu)) {
            act(Full);
            return;
        }
        if (k == SDLK_n && (mode == Mode::Menu || mode == Mode::Lost || mode == Mode::Finish)) {
            act(New);
            return;
        }
        if (mode == Mode::Running && k != SDLK_ESCAPE) {
            runKey(k);
            return;
        }
        if (!hud.room.active() && mode != Mode::Menu && mode != Mode::Shop && hud.settings.match(k) == Settings::Restart) {
            resetPressed = true;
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
                else if (k==SDLK_4 || k==SDLK_5) act(k==SDLK_4 ? SellLeft : SellRight);
            } else if (k == SDLK_1)
                act(Heal);
            else if (k == SDLK_2)
                act(Salvage);
            else if (k == SDLK_3)
                act(Requisition);
            return;
        }
        if (k == SDLK_ESCAPE) {
            if (mode == Mode::Menu)
                act(Quit);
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
        while (running && SDL_PollEvent(&e)) {
            if (padEvent(e)) continue;
            if (e.type == SDL_AUDIODEVICEADDED || e.type == SDL_AUDIODEVICEREMOVED) {
                sound.deviceEvent(e.adevice);
                continue;
            }
            if(e.type==SDL_DROPFILE || e.type==SDL_DROPTEXT) {
                if(!hud.offer.active() && !hud.slots.open && !hud.school.open && e.type==SDL_DROPFILE && e.drop.file) trialDrop(e.drop.file);
                SDL_free(e.drop.file);
                continue;
            }
            if (hud.reel.open) {reviewEvent(e);continue;}
            if (touchEvent(e))
                continue;
            if ((e.type == SDL_KEYUP && hud.settings.match(e.key.keysym.sym) == Settings::Restart) ||
                (e.type == SDL_MOUSEBUTTONUP &&
                 ((resetPointer && e.button.button == SDL_BUTTON_LEFT) ||
                  hud.settings.match(-int(e.button.button)) == Settings::Restart)) ||
                (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST))
                cancelReset();
            if (e.type == SDL_QUIT)
                running = false;
            if (world.opening >= 0 || world.ending >= 0) {
                if (hud.offer.active() && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT) {
                    int w,h;
                    SDL_GetWindowSize(window,&w,&h);
                    if(w>0 && h>0) offerPointer(float(e.button.x)/w,float(e.button.y)/h);
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat)
                    keydown(e.key.keysym.sym);
                continue;
            }
            if (hud.console.open) {
                if (e.type == SDL_KEYDOWN && !e.key.repeat)
                    consoleKey(e.key.keysym.sym);
                continue;
            }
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
                        auto canvas = hud.layout(w, h, mode);
                        hud.wires.pointer(game, canvas.at(float(e.button.x) / w, float(e.button.y) / h), canvas.width,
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
            if (e.type == SDL_MOUSEBUTTONDOWN) {
                // A browser can deliver pointer movement and the press in
                // one animation frame. Resolve the new position first.
                if (mode != Mode::Running && world.h > 0) {
                    int w, h;
                    SDL_GetWindowSize(window, &w, &h);
                    if (w > 0 && h > 0)
                        hud.draw(game, world, mode, float(e.button.x) / w, float(e.button.y) / h, muted,
                                 displayedTime());
                }
                if (mode == Mode::Running)
                    runKey(-int(e.button.button));
                else if (mode == Mode::Paused && hud.hot == Retry && e.button.button == SDL_BUTTON_LEFT)
                    resetPressed = resetPointer = true;
                else if (e.button.button == SDL_BUTTON_LEFT && hud.hot != None)
                    act(hud.hot);
                else if (!hud.school.open && !hud.room.active() && mode != Mode::Menu && mode != Mode::Shop &&
                         hud.settings.match(-int(e.button.button)) == Settings::Restart)
                    resetPressed = true;
            }
            if (e.type == SDL_MOUSEMOTION && mode == Mode::Running) {
                game.yaw -= e.motion.xrel * hud.settings.mouseScale();
                game.pitch = clamp(game.pitch - e.motion.yrel * hud.settings.mouseScale(), -1.47f, 1.37f);
            }
        }
        if (running)
            sound.serviceDevice();
    }
    void physics() {
        if (hud.stunt.active()) {
            introTick();
            return;
        }
        if (hud.room.active() && (game.dead || game.won)) return;
        if (game.team.drill && !game.time &&
            !(game.inCabin() ? input.fire || input.altFire : input.board)) {
            input = {};
            return;
        }
        if (game.dead) {
            game.hitCue.remaining = max(0.f, game.hitCue.remaining - timestep);
            wait -= timestep;
            if (wait <= 0)
                setMode(Mode::Lost);
            return;
        }
        if (hud.school.flying) {
            auto &lesson=hud.school.drill;
            if (hud.school.graded() || !lesson.ready(input)) { input={}; return; }
            game.step(input);
            lesson.observe(game,input);
        } else {
            if(hud.trial.active && !trialCapture()) return;
            stepJourney();
        }
        flightSounds();
        if (hud.school.flying) { gradeSchool(); return; }
        afterFlightStep();
    }
    void stepJourney() {
        if (!hud.trial.active && !hud.room.active() && (!game.convoy.active || game.rules.peaceful || game.convoy.custom))
            rewind.record(game);
        rewind.play(game);
        if (hud.room.active()) game.step(input);
        else review.record(game,input,hud.reel);
        hud.flightRadio.observe(game);
        if (game.convoy.active)
            distanceRun.tick(game, testing || hud.console.practice);
        else if (!hud.room.active() && !hud.trial.active)
            telemetry.step(game);
    }
    void flightSounds() {
        notes |= game.flags;
        sound.battle(game);
        input.leftPress = input.rightPress = false;
        input.pulse = input.fire = input.board = false;
        input.jump = input.dash = input.rocket = input.grab = input.altFire = false;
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
    }
    void afterFlightStep() {
        if(hud.trial.active) {trialProgress();return;}
        if (hud.room.active()) {
            if (game.dead || game.won) {
                online.after = 0;
                acc = 0;
                if (game.dead) {
                    hud.room.state = RoomView::Down;
                    setMode(Mode::Paused);
                }
                pollRoom(0);
            }
            return;
        }
        if (game.convoy.active && !game.rules.peaceful && !game.convoy.infinite() && !game.run.lives) {
            if (game.dead)
                wait = .4f;
            return;
        }
        if (game.dead && (game.rules.peaceful || game.convoy.infinite() || game.run.lives > 0)) {
            if (!game.convoy.active && !game.rules.peaceful && !hud.console.practice && !spendLife())
                std::cerr << "Could not save life count\n";
            hud.pad.clear();
            review.tape.cut();
            rewind.start(game);
            notes = 0;
            acc = 0;
            input = {};
            return;
        }
        if (game.convoy.active)
            return;
        if (game.dead) {
            wait = .4f;
            if (!restoreBeacon() && !hud.saveFailed)
                clearCheckpoint();
        }
        if (game.won)
            finish();
    }
    void advance(float delta) {
        padTick(delta);

        if (hud.reel.open) {
            if (hud.reel.exporting) return;
            if (!testing) review.move(hud.reel,delta);
            if (hud.reel.playing) {
                review.play(hud.reel,delta);
                // Let the final block drain even when play reaches the last tick.
                reviewAudio(!hud.reel.playing);
            }
            return;
        }
        tm += delta;
        hud.flightRadio.advance(delta);
        hud.wardrobe.advance(delta, world.sky.smooth());
        if (hud.trial.checking) { trialValidate(); return; }
        distanceRun.poll(game);
        if (hud.room.active()) {
            pollRoom(delta);
            if (hud.room.overlay() || (mode == Mode::Running && game.won)) return;
        }
        if (hud.console.open)
            return;
        if (resetPressed) {
            bool held = resetPointer ? (hud.pad.pressing || flightPad.dragging ||
                                        (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) &&
                                           hud.hot == Retry
                                     : hud.settings.held(Settings::Restart) || padHeld(Settings::Restart);
            if (advanceReset(delta, held))
                return;
        }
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
        if (world.ending >= 0) {
            if (testing || (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
                const float was = world.ending;
                world.ending += min(delta, .095f);
                game.shopTime = world.ending;
                if (was < 8.5f && world.ending >= 8.5f)
                    sound.grab();
                if (was < 13.4f && world.ending >= 13.4f)
                    sound.floorCreak();
                if (world.ending >= 16.52f)
                    keydown(SDLK_SPACE);
            }
            return;
        }
        entryWipe = max(0.f, entryWipe - delta);
        if (!hud.room.active() && (mode == Mode::Shop || mode == Mode::Supplies) &&
            (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
            telemetry.shop(delta);
        if (mode == Mode::Shop || mode == Mode::Supplies)
            game.shopTime += delta;
        frameTime = delta;
        if (world.opening >= 0) {
            if (testing || (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
                advanceOpening(delta);
            return;
        }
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
#ifdef SLIPSTREAM_VR
        if(vrFlight && padFlight()) vrFlight->aim(game);
#endif
        if (hud.school.flying)
            acc += min(delta,.095f);
        else if (hud.stunt.active())
            acc += min(delta, .095f) * hud.stunt.rate(game);
        else
            acc += game.timeStep(min(delta, .095f),
                             keys.held(Settings::TimeSlip) || hud.pad.down(Settings::TimeSlip) || padHeld(Settings::TimeSlip));
        while (acc >= timestep && mode == Mode::Running) {
            acc -= timestep;
            sampleBindings();
            physics();
        }
    }
    void frame(const std::string &path = "") {
        if (hud.reel.open) {reviewFrame(path);return;}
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
        const bool quietRoom = hud.offer.active() || world.room >= 0 || world.ending >= 11.4f;
        const int state = quietRoom || mode == Mode::Paused || hud.wires.open ? 2
                        : mode == Mode::Menu || mode == Mode::Supplies       ? 0
                        : mode == Mode::Shop                                 ? 3
                        : mode == Mode::Finish                               ? 4
                        : game.dead                                          ? 5
                                                                             : 1;
        float back = 0;
        if (quietRoom) {
            sound.quietRoom();
        } else {
            sound.enemies(game);
            world.rewindPhase = rewind.active && mode == Mode::Running ? rewind.phase : -1;
            world.rewindSeconds = rewind.seconds;
            back = world.rewindPhase < 0 ? 0 : sinf(world.rewindPhase * 3.14159265f);
            if (world.opening >= 0) {
                float t = world.opening;
                back = ease((t - 3.98f) / .33f) * (1 - ease((t - 4.58f) / .5f));
                turb = .22f + .71f * (1 - ease((t - 1.6f) / .84f)) + .67f * ease((t - 8.52f) / 1.f);
                throttle = .55f + .4f * sinf(t * 1.72f);
                prox = .08f;
            } else if (game.slowed)
                back = max(.44f, back);
            if (world.ending >= 0)
                back = ease((world.ending - 8.55f) / 1.9f);
        }
        sound.volumes(hud.settings.master, hud.settings.music,
                      hud.settings.effects * (1 - back * .22f), back, hud.settings.mix);
        sound.score(game.speed, game.chain, game.last / float(game.fleet.size() - 1), notes, state,
                    hud.quiet, game.seed);
        notes = 0;
        if (!quietRoom) {
            sound.turbine(turb, throttle);
            sound.update(frameTime, game.speed, game.floor < 0, prox,
                         mode == Mode::Running || world.ending >= 0);
        }
        int w, h, x, y, ww, hh;
        SDL_GL_GetDrawableSize(window, &w, &h);
        SDL_GetWindowSize(window, &ww, &hh);
#ifdef SLIPSTREAM_QUEST
        if(vrFlight) vrFlight->canvas(w,h);
#endif
        if (w <= 0 || h <= 0 || ww <= 0 || hh <= 0)
            return;
        SDL_GetMouseState(&x, &y);
        if (hud.pad.enabled) {
            x = ww * hud.pad.cursor.x;
            y = hh * hud.pad.cursor.y;
        }
        hud.history.begin(hud.settings.graph);
        if (game.team.drill) drillPartner();
        bool peerVisible = game.peerLive && (!game.team.drill || game.team.other.role);
        bool watch = peerVisible && hud.room.state == RoomView::Down;
        world.partner = peerVisible && !watch ? &online.peer.model : nullptr;
        world.trialGhost=hud.trial.active && hud.trial.ticks>0 && hud.trial.ticks<=hud.trial.rivalTicks;
        if(world.trialGhost) world.partner=&race.rival;
        if (game.convoy.active)
            world.partner = hud.cleanFlight ? nullptr : distanceRun.play(game);
        bool chase = world.chase;
        world.partnerDesign = hud.room.active() ? max(0,online.peerSuit) : 0;
        const int pilotDesign = world.suitDesign;
        if (watch) {
            world.chase = true;
            world.suitDesign = world.partnerDesign;
        }
#ifdef SLIPSTREAM_VR
        const bool stereo=vrFlight && padFlight() && !watch && !hud.stunt.active() && !game.shop;
        if(stereo) vrFlight->flightPanel(*this,w,h);
        else
#endif
        world.render(watch ? online.peer.model : game, w, h, tm, mode == Mode::Menu, hud.settings.verticalFov,
                     hud.offer.active() ? &hud.offer : nullptr);
        world.suitDesign = pilotDesign;
        world.chase = chase;
        hud.echoReturn = rewind.active && !rewind.take.empty();
        hud.echoBranch = hud.echoReturn && rewind.intentional;
        hud.echoPrimed = !hud.school.open && !hud.trial.active && !hud.stunt.active() && !hud.room.active() && rewind.canFork(game);
        hud.draw(game, world, mode, float(x) / ww, float(y) / hh, muted,
                 displayedTime());
        sound.speak(hud.speech);
#ifdef SLIPSTREAM_VR
        // The desktop shutter is screen-space and would float across the visor.
        if(!stereo)
#endif
        if (entryWipe > 0) {
            glEnable(GL_SCISSOR_TEST);
            glClearColor(.055f, .055f, .055f, 1);
            for (int i = 0; i < 32; ++i) {
                float t = ease(entryWipe * 3.f - .35f * ((i * 13) % 32) / 31.f);
                int covered = int(w * t + .5f);
                glScissor(i % 2 ? 0 : w - covered, i * h / 32, covered, (i + 1) * h / 32 - i * h / 32);
                glClear(GL_COLOR_BUFFER_BIT);
            }
            glDisable(GL_SCISSOR_TEST);
        }
        hud.history.end();
        if (!path.empty())
            world.screenshot(path);
#ifdef SLIPSTREAM_VR
        if(vrFlight) vrFlight->present(*this,w,h,stereo);
#endif
#ifdef SLIPSTREAM_QUEST
        if(!vrFlight)
#endif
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
        std::ofstream(savefile::path(themePath)) << "INVALID\n";
        loadTheme();
        check(0);
        if (game.seed != seed || game.difficulty != difficulty || mode != Mode::Menu)
            throw std::runtime_error("Theme change affected the course");
    }
    // Keep the command, in-flight camera and campaign checks on a real
    // selectable pilot even when the optional standalone model is absent.
#if SLIPSTREAM_HAS_RUNNER
    static constexpr auto testPilot = Avatar::Sonic;
    static constexpr auto pilotCommand = "soniic";
    static constexpr auto pilotFrames = "work/sonic-";
#else
    static constexpr auto testPilot = Avatar::Peregrine;
    static constexpr auto pilotCommand = "falcon";
    static constexpr auto pilotFrames = "work/peregrine-";
#endif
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
        if (testPilot != Avatar::Peregrine) {
            type(std::string("/") + pilotCommand);
            advance(.55f);
            advance(.55f);
        }
        if (world.avatar != testPilot || world.form != 1 || game.seed != seed || mode != Mode::Menu)
            throw std::runtime_error("Pilot activation failed");
        frame(std::string(pilotFrames) + "title.png");
        keydown(SDLK_t);
        frame(std::string(pilotFrames) + "blue.png");
        act(PrevTheme);
        act(PrevTheme);
        frame(std::string(pilotFrames) + "mono.png");
        act(NextTheme);
        keydown(SDLK_RETURN);
        frame(std::string(pilotFrames) + "start.png");
        keydown(SDLK_v);
        frame(std::string(pilotFrames) + "view.png");
        if (!world.following)
            throw std::runtime_error("Chase camera failed");
        keydown(SDLK_v);
        game.pitch = -1.31f;
        frame(std::string(pilotFrames) + "boots.png");
        game.pitch = -.35f;
        game.gliding = game.started = true;
        game.velocity.y = -3.6f;
        game.floor = -1;
        frame(std::string(pilotFrames) + "glide.png");
        game.weapon = 1;
        frame(std::string(pilotFrames) + "weapon.png");
        keydown(SDLK_v);
        frame(std::string(pilotFrames) + "armed.png");
        keydown(SDLK_SLASH);
        auto before = game.time;
        advance(.5f);
        if (game.time != before)
            throw std::runtime_error("Game moved during command entry");
        type(pilotCommand);
        if (selected != Avatar::Sova || world.chase || mode != Mode::Running || !hud.command.empty())
            throw std::runtime_error("In-flight command failed");
        act(Home);
        advance(.55f);
        tm = initialTime;
        if (world.form != 0 || game.seed == seed || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Suit reset or fresh menu route failed");
        begin(seed, game.difficulty); // Restore the fixed route used by the recorded pilot.
    }
    void captureRunner(const std::string &first, const std::string &third) {
        world.avatar = testPilot;
        world.form = 1;
        if (!first.empty())
            frame(pilotFrames + first + ".png");
        world.chase = true;
        frame(pilotFrames + third + ".png");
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
        begin(1, diff);
        act(Play);
        auto &g = game;
        const int id = g.boxCraft;
        check(id > 0, "Missing en route repair");
        const auto &d = g.fleet[id];
        vec3 stand = g.boxBase + vec3(1.13f, 0, 0);
        stand.y = roof(d.hull(), stand.x, stand.z);
        g.floor = g.last = id;
        g.p = d.pose.world(stand);
        g.started = true;
        for (int i = 0; i < 60; i++) {
            input.grab = true;
            physics();
        }
        check(g.atBox && g.mantle == id && !g.pulling, "Missing service rail");
        frame("work/panel.png");
        // Exercise the long mouse label without writing the temporary binding.
        auto &board = hud.settings.keys[Settings::Board];
        const auto oldBoard = board;
        board = -SDL_BUTTON_X2;
        check(hud.key(Settings::Board) == HUD::cap("MOUSE 5"), "Stale use prompt");
        frame("work/panel-mouse.png");
        board = oldBoard;
        keydown(board);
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
        Input sprint;
        sprint.f = 1;
        for (int j = 0; j < 26; ++j)
            g.step(sprint);
        sprint.dive = true;
        for (int j = 0; j < 22; ++j)
            g.step(sprint);
        check(g.sliding() && g.slidePose > .8f, "Failed to slide");
        frame("work/slide.png");
        begin(seed, diff);
        g.pitch = .12f;
        g.run.airburst = true;
        keydown(SDLK_f);
        physics();
        check(g.summon > 0 && !g.rocket.active && g.run.loaded, "Skipped launcher catch");
        for (int tick = 1; tick < 70 && g.summon > 0; ++tick) {
            physics();
            if (tick == 13)
                frame("work/reach.png");
            if (tick == 19)
                frame("work/portal.png");
            if (tick == 38)
                frame("work/rpg-catch.png");
            if (tick == 47)
                frame("work/aim.png");
        }
        check(g.rocket.active && !g.run.loaded, "Failed to launch");
        frame("work/rocket.png");
        for (int tick = 0; tick < 30; ++tick)
            physics();
        keydown(SDLK_f);
        physics();
        check(!g.rocket.active && g.blastFX > 0, "Airburst failed");
        for (int tick = 0; tick < 25; ++tick)
            physics();
        frame("work/explosion.png");
        g.collect(g.p, 3);
        check(g.run.loaded && !g.run.scrap && !g.run.cash, "Reload failed");

        Run sample;
        sample.begin(1, {});
        sample.stage = 3;
        g.stage(sample, 0);
        g.run.loaded = false;
        input.jump = true;
        physics();
        for (int i = 0; i < 1080 && g.foes[0].remaining() > .56f; i++)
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
        world.sky.mode = Sky::Smooth;
        frame("work/taxi.png");
        world.sky.mode = Sky::Horizon;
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
        game.weapon = 1;
        game.shotFX = .14f;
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
        const auto replayRoute = game.run.root;
        keydown(SDLK_r);
        advanceReset(.08f, true);
        advanceReset(.01f, false);
        if (game.attempt != 1 || hud.resetProgress || resetPressed)
            throw std::runtime_error("Restart tap failed to cancel");
        keydown(SDLK_r);
        for (int j = 0; j < 7; j++)
            advanceReset(.1f, true);
        frame("work/restart-hold.png");
        if (game.attempt != 1 || !resetPressed)
            throw std::runtime_error("Premature restart");
        for (int j = 0; j < 19; j++)
            advanceReset(.1f, true);
        if (mode != Mode::Running || game.elapsed != 0 || game.attempt != 2 || game.run.root == replayRoute)
            throw std::runtime_error("Restart failed");
        // The recorded pilot below was authored for the requested seed.
        begin(replayRoute, game.difficulty, 2);
        bool seen = false, burst = false, seenRails = false, seenHand = false;
        int count = 0;
        float expected = 0;
        const bool fullReplay = SDL_getenv("SLIPSTREAM_RENDER_ALL") != nullptr;
        frameTime = fullReplay ? timestep : 48 * timestep;
        auto start = std::chrono::steady_clock::now();
        std::ifstream file(savefile::path(record));
        if (!file)
            throw std::runtime_error("Replay missing");
        while (file >> expected >> game.yaw >> game.pitch >> input.x >> input.f >> input.jump >> input.hold >>
               input.dash >> input.dive >> input.grab >> input.fire) {
            physics();
            ++count;
            if (!seenRails && game.nextHold().craft == 3 &&
                glm::distance(game.p, game.fleet[3].pose.p) < 21.f) {
                frame("work/rails.png");
                seenRails = true;
            }
            if (game.mantle >= 0 && game.rung && !game.pulling && !seenHand && game.shiftTime < .035f) {
                auto pitch = game.pitch;
                game.pitch = .4f;
                frame("work/climbing.png");
                game.pitch = pitch;
                seenHand = true;
            }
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
        auto before = game;
        game.foes = {};
        game.trigger = 100;
        game.run.stage = 4;
        game.spawn(Dart, 1, 4.f, true);
        game.pitch = .09f;
        for (int j = 0; j < 202; ++j) {
            game.step({});
            if (j == 150)
                frame("work/release.png");
            if (j == 182)
                frame("work/flyby.png");
        }
        game = before;
        game.foes = {};
        game.trigger = 100;
        game.run.stage = 4;
        game.spawn(Gunship, 1, 4.f);
        for (int j = 0; j < 281; ++j)
            game.step({});
        game.yaw = -.48f;
        game.pitch = .16f;
        frame("work/gunship.png");
        game = before;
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
    // The test pilot writes thirty tapes from an empty log. Re-enter each
    // transaction through the very same key handlers used by the window.
    void campaignTest(bool runner, int route = 0, bool testCargo = false) {
        auto require = [](bool pass, const char *note) {
            if (!pass)
                throw std::runtime_error(note);
        };
        logPath = "work/test-beacon.txt";
        scorePath = "work/test-times.txt";
        log = {};
        begin(1, route);
        setMode(Mode::Menu);
        if (runner) {
            for (char k : std::string("/") + pilotCommand)
                keydown(k);
            advance(.5f);
            require(world.avatar == testPilot && world.form == 1, "Pilot campaign setup failed");
        }
        keydown(SDLK_RETURN);
        const bool fullReplay = SDL_getenv("SLIPSTREAM_RENDER_ALL") != nullptr;
        bool seenPulse = false, seenShot = false, seenWave = false, landedCargo = false;
        int ticks = 0;
        auto start = std::chrono::steady_clock::now();
        std::ifstream choices("work/stage-choices.txt");
        for (int s = 1; s <= stages; s++) {
            int slot = -1;
            require(bool(choices >> slot), "Missing purchase tape");
            require(mode == Mode::Running && game.run.stage == s, "Stage transition failed");
            if (runner) {
                keydown(SDLK_v);
                require(world.avatar == testPilot && world.chase == bool(s % 2), "Camera switch failed");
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
                if (s == 10 && !runner && game.fleet.size() > 5 && game.fleet[5].breakaway) {
                    const auto &d = game.fleet[5];
                    auto crossed = [](float t, float cut, float rate = 1.f) {
                        return t >= cut && t - timestep * rate < cut;
                    };
                    if (d.wreck < 0 && crossed(d.stress,.83f,d.stressRate))
                        frame("work/split-1-warning.png");
                    if (crossed(d.wreck,.11f))
                        frame("work/split-2-failure.png");
                    if (crossed(d.wreck,.57f))
                        frame("work/split-3-spill.png");
                    if (crossed(d.wreck,1.05f))
                        frame("work/split-4-approach.png");
                    if (game.section >= 0 && (game.flags & Touch)) {
                        landedCargo = true;
                        frame("work/split-5-landing.png");
                        std::cout << "Cargo shortcut at " << game.time << " s, section " << game.section << "\n";
                    }
                }
                if (s == 6 && game.time > .86f && !seenWave) {
                    seenWave = true;
                    frame("work/swarm.png");
                }
                require(!game.dead, "Campaign pilot died");
            }
            require(game.won && log.bestStage == s, "Failed to board");
            if (testCargo && s == 10)
                require(landedCargo, "Missed falling cargo");
            if (mode == Mode::Shop || mode == Mode::Supplies)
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
                if (slot >= 0) {
                    keydown(SDLK_1 + slot);
                    require(cost > game.run.cash, "Purchase failed");
                }
                frame();
                keydown(SDLK_RETURN);
            } else {
                require(mode == Mode::Supplies, "No supplies");
                keydown(SDLK_RETURN);
            }
        }
        glFinish();
        require(mode == Mode::Finish && log.convoys == 1 && seenPulse && seenShot &&
                    glGetError() == GL_NO_ERROR,
                "End state failed");
        std::cout << stages << " stages via SDL, " << ticks << " inputs, " << game.run.kills
                  << " intercepts, " << log.parts << " permanent parts, "
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                  << " s wall time\n";
        int delivered = log.parts;
        log = {};
        scores.clear();
        readProfile();
        require(log.parts == delivered && log.convoys == 1 && scores[key()] > 0 &&
                    abs(scores[key()] - game.run.clock) < .01f,
                "Profile reload failed");
        require(world.ending >= 0, "Missing final transmission");
        keydown(SDLK_RETURN);
        require(mode == Mode::Finish && world.ending < 0, "Skipping started a new campaign");
        keydown(SDLK_r);
        for (int j = 0; j < 10; j++)
            advanceReset(.1f, true);
        require(game.run.stage == 1 && game.run.scrap == 2 && game.run.hearts == 4 && game.run.upgrades == 0,
                "Persistent unlocks failed");
    }
    void verifyMenuReturn() {
        keydown(SDLK_ESCAPE);
        if (mode != Mode::Paused)
            throw std::runtime_error("Flight did not pause");
        frame();
        SDL_Event tap{};
        tap.tfinger.fingerId = 1;
        tap.tfinger.x = .5f - 115.f / hud.width;
        tap.tfinger.y = 613.f / 810;
        tap.type = SDL_FINGERDOWN;
        touchEvent(tap);
        if (!running || hud.hot != Home)
            throw std::runtime_error("Main Menu press did not select Home");
        tap.type = SDL_FINGERUP;
        touchEvent(tap);
        if (running || !returning || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Main Menu did not return control to Rookfall");
    }
    ~App() {
        if (inheritedDisplay && !testing && hud.controller.active) SDL_ShowCursor(SDL_ENABLE);
        flightPad.stop();
        if (inheritedDisplay) {
            if (shared) {
                // Timer queries belong to the same context as the mesh cache.
                hud.history.begin(false);
                shared->hud.history = hud.history;
            }
            SDL_QuitSubSystem(SDL_INIT_TIMER);
            return;
        }
        if (gl)
            SDL_GL_DeleteContext(gl);
        if (window)
            SDL_DestroyWindow(window);
    }
};
#ifdef __EMSCRIPTEN__
#include "browser_main.inc"
#else
#ifdef __ANDROID__
extern "C" int slipstream_main(int argc, char **argv) {
    SDL_Window *host = nullptr;
#else
int slipstreamIntoWindow(SDL_Window *host, int argc, char **argv) {
#endif
    if (!host && argc == 2 && std::string(argv[1]) == "--audio-credits") {
        std::cout << slipstreamAudioCredits();
        return 0;
    }
#ifdef SLIPSTREAM_PLAYTEST
    if (!host && argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << (playtest::relay().empty() ? "Slipstream 0.95 playtest (offline)"
                                              : "Slipstream 0.95 playtest (LAN)") << "\n";
        return 0;
    }
#elif defined(SLIPSTREAM_DESKTOP_UPDATER)
    std::filesystem::path notices;
    if (!host) {
        if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
            std::cout << "Slipstream " << slipUpdate::version << "\n";
            return 0;
        }
        if (int update = slipUpdate::handle(argc, argv, notices); update >= 0)
            return update;
    }
#endif
    int result = 0;
#ifdef _WIN32
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    try {
        App a;
#ifdef SLIPSTREAM_VR
        SteamFlight steam; bool useVR=true;
#endif
        uint32_t seed = a.seeds();
        int diff = 1;
        bool story = false, reveal = false, menu = false, portrait = false;
        std::string record,challengeFile,drill;
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
#ifdef SLIPSTREAM_VR
            if(arg=="--desktop" || arg=="--vr") { useVR=arg=="--vr"; continue; }
#endif
            if (arg == "--from-rookfall")
                a.storyMenu = story = true;
            else if (arg == "--menu")
                menu = true;
            else if (arg == "--story")
                story = true;
            else if (arg == "--black-sun")
                reveal = story = true;
            else if (arg == "--portrait")
                portrait = true;
            else if (arg == "--preview")
                a.preview = true;
            else if (arg == "--seed" && i + 1 < argc)
                seed = std::stoul(argv[++i], nullptr, 16);
            else if (arg == "--difficulty" && i + 1 < argc)
                diff = std::stoi(argv[++i]);
            else if (arg == "--drill" && i + 1 < argc)
                drill = argv[++i];
            else if (arg == "--ghost" && i + 1 < argc)
                challengeFile = argv[++i];
            else if (arg.ends_with(".slip"))
                challengeFile = arg;
            else if (arg == "--verify" && i + 1 < argc)
                record = argv[++i];
            else {
                std::cout << "Slipstream [--portrait] [--seed hex] [--difficulty 0|1|2] [--drill pilot|gunner] [--ghost race.slip] [--verify input-file]\n";
                return 0;
            }
        }
        const Uint32 originalID = host ? SDL_GetWindowID(host) : 0;
        const auto originalGL = host ? SDL_GL_GetCurrentContext() : nullptr;
        const Uint32 originalFlags = host ? SDL_GetWindowFlags(host) : 0;
        int originalW = 0, originalH = 0;
        if (host)
            SDL_GetWindowSize(host, &originalW, &originalH);
        a.portraitCheck = record == "reel" || record == "planner" || record == "tempest" || record == "thermal" || record == "ace" || record == "rigs" || record == "echo" || record == "firstread" || record == "portrait" || record == "intro" || (portrait && !record.empty());
        a.init(seed, diff, !record.empty(), story, host);
#ifdef SLIPSTREAM_VR
        if(useVR && record.empty()) {
            steam.init();
            SDL_GL_SetSwapInterval(0);
            a.vrFlight=&steam;
        }
#endif
        if (portrait)
            a.togglePortrait();
        if (!story && !host && record.empty() && !challengeFile.empty()) a.trialDrop(challengeFile);
        else if (!story && !host && record.empty() && !drill.empty()) {
            if (drill != "pilot" && drill != "gunner")
                throw std::runtime_error("Choose --drill pilot or --drill gunner");
            a.crewDrill(drill == "pilot" ? Game::Team::Pilot : Game::Team::Gunner);
        }
        // The unlocked Rookfall title shortcut uses the same profile as the ending.
        if ((story && (!menu || reveal)) || record == "story") {
            a.act(a.hud.hasSave ? ContinueRun : Play);
            a.entryWipe = .45f;
        }
        if (reveal && a.mode!=Mode::Menu)
            a.blackSun();
        if (record == "cathedral") {
            a.setMode(Mode::Running);
            auto shot = [&](const char *id) {
                a.tm = a.game.time;
                a.frame(std::string("work/core-")+id+".png");
            };
            if (!sabotageRun(a.game,1,1,false,shot) || glGetError()!=GL_NO_ERROR)
                throw std::runtime_error("Boarding route failed");
            std::cout << "Boarded Cathedral, cut the power and escaped to deck " << a.game.floor << "\n";
        } else if (record == "crew")
            a.verifyCrew();
        else if (record == "intro")
            a.introSmoke();
        else if (record == "tanker")
            a.previewTanker();
        else if (record == "depth")
            a.verifyDepth();
        else if (record == "firstread")
            a.verifyFirstRead();
        else if (record == "portrait")
            a.verifyPortrait();
        else if (record == "journey")
            a.verifyJourney();
        else if (record == "crossing")
            a.verifyCrossing();
        else if (record == "black-sun" || (host && record == "return-menu")) {
            if (record == "black-sun")
                a.verifyBlackSun();
            else {
                if (!menu || !story || !a.hud.fromRookfall || a.mode != Mode::Menu || a.world.opening >= 0)
                    throw std::runtime_error("Rookfall shortcut bypassed the Slipstream title");
                a.frame();
                a.act(Play);
                a.blackSun();
                a.frame();
                a.keydown(SDLK_SPACE);
                a.keydown(SDLK_ESCAPE);
                a.keydown(SDLK_n);
                a.keydown(SDLK_ESCAPE);
                a.keydown(SDLK_SPACE);
            }
            if (host) {
                a.verifyMenuReturn();
                int w, h;
                SDL_GetWindowSize(host, &w, &h);
                const Uint32 mask =
                    SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_BORDERLESS;
                if (SDL_GL_GetCurrentWindow() != host || SDL_GL_GetCurrentContext() != originalGL ||
                    SDL_GetWindowID(host) != originalID || w != originalW || h != originalH ||
                    ((SDL_GetWindowFlags(host) ^ originalFlags) & mask))
                    throw std::runtime_error("Window changed during handoff");
                std::cout << "Retained SDL window " << originalID << ", GL context and " << w << " x " << h
                          << " bounds\n";
            }
        } else if (record == "story") {
            for (int j = 0; j < 35; j++) {
                a.advance(1.f / 60);
                a.frame();
            }
            if (a.mode != Mode::Running || a.entryWipe > 0 || glGetError() != GL_NO_ERROR)
                throw std::runtime_error("Story transition failed");
            std::cout << "Rookfall ending reached Slipstream flight\n";
        } else if (record == "opening")
            a.verifyOpening();
        else if (record == "supplies")
            a.verifySupplies();
        else if (record == "damage")
            a.verifyDamage();
        else if (record == "rigs")
            a.verifyRigs();
        else if (record == "reel")
            a.verifyReel();
        else if (record == "planner")
            a.verifyPlanner();
        else if (record == "tempest")
            a.verifyStorm();
        else if (record == "thermal")
            a.verifyThermal();
        else if (record == "ace")
            a.verifyAce();
        else if (record == "echo")
            a.verifyEcho();
        else if (record == "rewind")
            a.verifyRewind();
        else if (record == "atm")
            a.verifyATM();
        else if (record == "checkpoint")
            a.verifyCheckpoint();
        else if (record == "cargo")
            a.campaignTest(false, diff, true);
        else if (record == "campaign" || record == "runner")
            a.campaignTest(record == "runner");
        else if (!record.empty())
            a.verify(record);
        else {
            auto last = std::chrono::steady_clock::now();
#ifdef SLIPSTREAM_DESKTOP_UPDATER
            auto pollUpdates = last;
#endif
            double next = 0;
            while (a.running) {
#ifdef SLIPSTREAM_VR
                if(a.vrFlight && !steam.poll(a)) {
                    if(a.running) a.events();
                    last=std::chrono::steady_clock::now();
                    continue;
                }
#endif
                auto current = std::chrono::steady_clock::now();
                float dt = std::chrono::duration<float>(current - last).count();
                last = current;
                a.events();
                if (!a.running)
                    break;
#ifdef SLIPSTREAM_VR
                const bool allowSleep=!a.vrFlight;
#else
                const bool allowSleep=true;
#endif
                if (allowSleep && (SDL_GetWindowFlags(a.window) & SDL_WINDOW_MINIMIZED)) {
                    SDL_Delay(100);
                    next = 0;
                    continue;
                }
#ifdef SLIPSTREAM_DESKTOP_UPDATER
                if (!notices.empty() && !a.hud.slots.open && !a.hud.wardrobe.open && !a.hud.school.open && !a.hud.trial.open && a.mode == Mode::Menu && current >= pollUpdates) {
                    slipUpdate::refresh(notices, a.hud.updateNotice);
                    pollUpdates = current + std::chrono::seconds(3);
                }
#endif
                a.advance(dt);
                a.frame();
#ifdef SLIPSTREAM_VR
                if(a.vrFlight) continue;
#endif
                // Sleep against a cumulative clock so a blocking vsync or
                // an over-budget frame never costs an extra refresh.
                if (int cap = a.frameLimit()) {
                    auto seconds = [] {
                        return double(SDL_GetPerformanceCounter()) / SDL_GetPerformanceFrequency();
                    };
                    double now = seconds(), period = 1. / cap;
                    if (next == 0 || next < now - period || next > now + period)
                        next = now - dt;
                    next += period;
                    double slack = next - now;
                    if (slack > .001)
                        SDL_Delay(Uint32(slack * 1000.));
                } else
                    next = 0;
            }
        }
        if (a.returning)
            result = rookfallMenu;
    } catch (const std::exception &e) {
#ifdef SLIPSTREAM_QUEST
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"Slipstream XR: %s",e.what());
#endif
        std::cerr << "Slipstream: " << e.what() << "\n";
#ifdef _WIN32
        if (argc == 1)
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Slipstream", e.what(), nullptr);
#endif
        result = 1;
    }
    if (!host)
        SDL_Quit();
    return result;
}
#ifndef __ANDROID__
int main(int argc, char **argv) {
    return slipstreamIntoWindow(nullptr, argc, argv);
}
#endif
#endif
