// The first line is shared with older profiles. Additional preferences and
// bindings are committed with it, so a failed write preserves the last file.
void syncSwitches() {
    auto &s = hud.settings;
    s.fullscreen = full;
    s.muted = muted;
    s.musicOff = hud.quiet;
}
void applySwitches() {
    auto &s = hud.settings;
#ifdef __ANDROID__
    s.fullscreen = full = true;
#endif
    if (full != s.fullscreen) {
        if (testing || SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) == 0)
            full = s.fullscreen;
        else {
            s.fullscreen = full;
            std::cerr << "Could not switch fullscreen: " << SDL_GetError() << "\n";
        }
    }
    if (muted != s.muted) {
        muted = s.muted;
        sound.mute(muted);
    }
    hud.quiet = s.musicOff;
    if (!testing && !themePath.empty())
        telemetry.configure(s.sharing, s.playerId, themePath + ".balance");
}
void loadTheme(bool existingCampaign=false) {
    std::ifstream file(savefile::path(themePath));
    std::string name, rgb, sky;
    file >> name >> rgb >> sky;
    // Legacy profiles wrote HALFTONE on every settings save, even when
    // nobody picked a sky. PRINT records an explicit choice in this version.
    world.sky.mode = sky == "SMOOTH" ? Sky::Smooth : sky == "PRINT" ? Sky::Halftone : Sky::Horizon;
    size_t index = 0;
    for (size_t i = 0; i < std::size(themes); ++i)
        if (name == themes[i].name)
            index = i;
    world.setTheme(index);
    if (name == "CUSTOM")
        hud.settings.paste(world, rgb);
    syncSwitches();
    // Only a new profile gets the defaults. Missing preferences on an
    // existing campaign must not opt its owner back in.
    std::error_code fileError;
    bool newProfile = !existingCampaign && !file.is_open() && !std::filesystem::exists(savefile::path(themePath), fileError) && !fileError;
    if (newProfile && !logPath.empty()) {
        const auto bankPath = savefile::path(logPath).parent_path() / "bko-v1.save";
        for (auto path : {savefile::path(logPath), savefile::path(scorePath), bankPath}) {
            if (!path.empty() && (std::filesystem::exists(path, fileError) || fileError))
                newProfile = false;
        }
    }
    if (file.is_open())
        hud.settings.read(file);
    else if (newProfile) {
        hud.settings = Settings{};
        syncSwitches();
        if (hud.settings.sharing)
            hud.settings.playerId = Telemetry::identity();
    } else {
        hud.settings.sharing = false;
        hud.settings.playerId.clear();
    }
    if (const char *score = SDL_getenv("SLIPSTREAM_SCORE"))
        hud.settings.mix.classic = SDL_strcmp(score, "classic") == 0;
    if (inheritedDisplay)
        hud.settings.fullscreen = full;
    // Persist the first ID before a run can finish, even if Settings
    // is never opened. A later choice to unlink is stored as "-".
    if (newProfile && hud.settings.sharing)
        saveTheme();
    applySwitches();
    applyRules();
}
void saveTheme() {
    syncSwitches();
    if (themePath.empty())
        return;
    char rgb[8];
    std::snprintf(rgb, sizeof rgb, "%06X", world.theme().accent);
    std::ostringstream out;
    constexpr const char *skyModes[] = {"HORIZON", "SMOOTH", "PRINT"};
    static_assert(std::size(skyModes) == Sky::ModeCount);
    out << world.theme().name << ' ' << rgb << ' ' << skyModes[world.sky.mode] << '\n';
    hud.settings.write(out);
    if (!out || !savefile::write(themePath, out.str()))
        std::cerr << "Could not save settings\n";
}
void runKey(SDL_Keycode k) {
    if (hud.school.flying) {
        int bind=hud.settings.match(k);
        if (bind==Settings::Restart) { schoolStart(); return; }
        if (bind==Settings::Contracts || bind==Settings::Pulse) return;
    }
    if (hud.stunt.active()) {
        const auto key = hud.settings.match(k);
        if (key == Settings::Restart) {
            playIntro();
            return;
        }
        if (key != Settings::Jump && key != Settings::Board && key != Settings::Camera &&
            key != Settings::Pause && key != Settings::Grab && key != Settings::Dash)
            return;
    }
    switch (hud.settings.match(k)) {
    case Settings::Jump:
        input.jump = true;
        break;
    case Settings::Dash:
        input.dash = true;
        break;
    case Settings::Pulse:
        input.pulse = true;
        input.ignite = hud.settings.held(Settings::TimeSlip) || hud.pad.down(Settings::TimeSlip) || padHeld(Settings::TimeSlip);
        break;
    case Settings::Rocket:
        input.rocket = true;
        break;
    case Settings::Fire:
        input.leftPress = true;
        break;
    case Settings::Grab:
        input.rightPress = true;
        break;
    case Settings::Board:
        interact();
        break;
    case Settings::Contracts:
        if (!hud.room.active() && !hud.stunt.active() && !hud.trial.active &&
            (hud.settings.held(Settings::TimeSlip) || hud.pad.down(Settings::TimeSlip) || padHeld(Settings::TimeSlip)) &&
            rewind.fork(game)) {
            review.tape.cut();
            notes = 0;
            acc = 0;
            input = {};
            hud.contracts = false;
            hud.pad.clear();
        } else if (!game.convoy.active && !hud.trial.active)
            hud.contracts = !hud.contracts;
        break;
    case Settings::Swap:
    case Settings::RightGun:
        if (game.toggleHand(hud.settings.match(k)==Settings::Swap ? 1 : 2)) notes |= Snap;
        break;
    case Settings::Camera:
        world.chase = !world.chase;
        break;
    case Settings::Pause:
        setMode(Mode::Paused);
        break;
    case Settings::Restart:
        if (!hud.room.active()) resetPressed = true;
        break;
    }
}
void sampleBindings() {
    const auto &s = hud.settings;
    input.f = s.held(Settings::Forward) - s.held(Settings::Back);
    input.x = s.held(Settings::Right) - s.held(Settings::Left);
    const auto stick = flightPad.stick(0,s.controller);
    if (stick != vec2(0)) {
        input.x = stick.x;
        input.f = -stick.y;
    }
    input.hold = s.held(Settings::Jump) || padHeld(Settings::Jump);
    input.dive = s.held(Settings::Dive) || padHeld(Settings::Dive);
    game.handInput(input, input.leftPress || s.held(Settings::Fire) || padHeld(Settings::Fire),
                   input.rightPress || s.held(Settings::Grab) || padHeld(Settings::Grab));
    input.board = input.board || s.held(Settings::Board) || padHeld(Settings::Board);
    auto &pad = hud.pad;
    if (pad.enabled) {
        if (pad.down(TouchPad::Move)) {
            input.x = pad.thumb.x;
            input.f = -pad.thumb.y;
        }
        input.hold |= pad.down(Settings::Jump);
        input.dive |= pad.down(Settings::Dive);
        input.grab |= pad.down(Settings::Grab) && game.canClimb();
        input.fire |= pad.down(Settings::Fire);
        if (pad.down(Settings::Fire) && game.run.leftGun() && game.run.rightGun())
            input.altFire = true;
        input.board |= pad.down(Settings::Board);
        pad.sampleRocket(input, game);
    }
}
void cycleTheme(bool reverse) {
    const size_t count = std::size(themes);
    const size_t i =
        world.customActive ? (reverse ? count - 1 : 0) : world.themeIndex + (reverse ? count - 1 : 1);
    world.setTheme(i);
    hud.settings.sync(world);
    saveTheme();
}
void openSettings() {
    if (mode == Mode::Running)
        setMode(Mode::Paused);
    if (mode != Mode::Menu && mode != Mode::Paused)
        return;
    hud.command.clear();
    hud.hot = None;
    hud.settings.sync(world);
    syncSwitches();
    hud.settings.view = Settings::Display;
    hud.settings.cancel();
    hud.settings.open = true;
}
bool settingsKey(SDL_Keycode k) {
    auto &s = hud.settings;
    if (s.open && s.pending()) {
        if (k == SDLK_ESCAPE)
            s.cancel();
        else if (s.resetting || s.conflict >= 0) {
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
                s.confirm();
        } else
            s.assign(k);
        if (!s.pending()) {
            applySwitches();
            saveTheme();
        }
        return true;
    }
    if (k == SDLK_F3) {
        s.graph = !s.graph;
        saveTheme();
        return true;
    }
    if (k == SDLK_F2) {
        world.sky.cycle();
        saveTheme();
        return true;
    }
    if (!s.open) {
        if (k != SDLK_F1)
            return false;
        openSettings();
        return true;
    }
    if (k == SDLK_ESCAPE || k == SDLK_F1 || k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        s.sync(world);
        s.open = false;
        hud.hot = None;
        saveTheme();
    } else if (k == SDLK_TAB) {
        s.sync(world);
        int delta = (SDL_GetModState() & KMOD_SHIFT) ? Settings::Views - 1 : 1;
        s.view = Settings::View((s.view + delta) % Settings::Views);
        saveTheme();
    } else if (k == SDLK_F11) {
        s.fullscreen = !full;
        applySwitches();
        saveTheme();
    } else if (s.view == Settings::Difficulty) {
        // Keep a drag bound to the row where it began.
        if (s.dragging == Settings::Rule)
            return true;
        if (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) {
            s.flipRules();
        } else if (k == SDLK_UP || k == SDLK_DOWN) {
            constexpr int rows = Settings::rulesPerPage + 1;
            s.ruleFocus = (s.ruleFocus + (k == SDLK_UP ? rows - 1 : 1)) % rows;
        } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
            s.adjustRule(k == SDLK_LEFT ? -1 : 1);
            applyRules();
            saveTheme();
        }
    } else if (s.view == Settings::Audio) {
        if (k == SDLK_m)
            act(Mute);
        else if (k == SDLK_b)
            act(ToggleMusic);
        else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
            s.mix.classic = !s.mix.classic;
            saveTheme();
        }
    } else if (s.view != Settings::Display)
        return true;
    else if (!s.editing && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
        s.verticalFov = std::clamp(s.verticalFov + (k == SDLK_LEFT ? -1 : 1),
                                   Settings::minFov, Settings::maxFov);
        saveTheme();
    } else if (k == SDLK_BACKSPACE && s.editing) {
        if (!s.hex.empty())
            s.hex.pop_back();
    } else if (k == SDLK_t) {
        cycleTheme(false);
    } else if (k == SDLK_v && (SDL_GetModState() & KMOD_CTRL)) {
        if (char *text = SDL_GetClipboardText()) {
            if (s.paste(world, text))
                saveTheme();
            SDL_free(text);
        }
    } else if ((k >= SDLK_a && k <= SDLK_f) || (k >= SDLK_0 && k <= SDLK_9)) {
        s.editing = true;
        s.type(world, char(k >= SDLK_a ? 'A' + k - SDLK_a : k));
        if (!s.editing)
            saveTheme();
    }
    return true;
}
bool settingsEvent(const SDL_Event &e) {
    auto &s = hud.settings;
    if (!s.open)
        return false;
    bool press = e.type == SDL_MOUSEBUTTONDOWN;
    bool move = e.type == SDL_MOUSEMOTION && s.dragging != Settings::Idle;
    bool release = e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT;
    bool lost = e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
    if (e.type == SDL_KEYDOWN && !e.key.repeat) {
        settingsKey(e.key.keysym.sym);
    } else if (press || move) {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        if (w > 0 && h > 0) {
            int cw = w, ch = h;
#ifdef SLIPSTREAM_QUEST
            if (vrFlight) vrFlight->canvas(cw, ch);
#endif
            auto canvas = hud.layout(cw, ch, mode);
            auto at = canvas.at(float(press ? e.button.x : e.motion.x) / w,
                                float(press ? e.button.y : e.motion.y) / h);
            const auto previous = s.rules;
            s.pointer(world, canvas.width, at.x, at.y, press, press ? e.button.button : 0);
            if (s.rules != previous)
                applyRules();
            if (press && s.dragging == Settings::Idle) {
                applySwitches();
                saveTheme();
            }
        }
    } else if (release || e.type == SDL_QUIT || lost) {
        if (lost)
            s.cancel();
        if (s.dragging != Settings::Idle) {
            s.dragging = Settings::Idle;
            saveTheme();
        }
    }
    return true;
}
static void verifyControlProfiles() {
    using S = Settings;
    auto require = [](bool ok, int line = __builtin_LINE()) {
        if (!ok)
            throw std::runtime_error("Control migration failed at " + std::to_string(line));
    };
    S fresh;
    require(fresh.limit() == 0 && fresh.playerId.empty());
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(SLIPSTREAM_PLAYTEST)
    require(fresh.sharing);
#endif
    require(fresh.match(SDLK_e) == S::Board && fresh.match(SDLK_q) == S::Pulse &&
            fresh.match(SDLK_c) == S::TimeSlip && fresh.match(SDLK_f) == S::Rocket &&
            fresh.match(SDLK_1) == S::Swap && fresh.match(SDLK_2) == S::RightGun);
    for (int i = 0; i < S::Count; ++i) {
        require(fresh.match(S::defaults[i]) == i);
        fresh.capture = i;
        fresh.assign(S::defaults[i]);
        require(!fresh.pending());
    }
    auto readOld = [&](const S::Map &map, int count) {
        std::stringstream file;
        file << "OPTIONS 135 75 25 50 0 0 1\nKEYS";
        for (int i = 0; i < count; ++i)
            file << ' ' << map[i];
        file << "\nBALANCE 0 -\nRENDER 3 1\nEXPERIMENTAL 1\n";
        S restored;
        restored.read(file);
        require(restored.verticalFov == S::defaultFov && restored.mix.radio==.5f && restored.mix.air==1);
        require(restored.musicOff && restored.music == .25f && restored.sensitivity == 1.35f &&
                restored.graph && restored.limit() == 120 && restored.style && !restored.sharing);
        for (int i = 0; i < S::Count; ++i)
            require(restored.match(restored.keys[i]) == i);
        return restored.keys;
    };
    S::Map old = S::defaults;
    old[S::TimeSlip] = SDLK_x;
    for (int count : {S::TimeSlip, S::Swap}) {
        require(readOld(old, count) == S::defaults);
        auto custom = old;
        custom[S::Camera] = SDLK_1;
        custom[S::Rocket] = SDLK_2;
        custom[S::Jump] = SDLK_c;
        auto restored = readOld(custom, count);
        require(std::equal(custom.begin(), custom.begin() + count, restored.begin()));
    }
    old[S::Board] = SDLK_b;
    old[S::Pulse] = SDLK_g;
    old[S::Swap] = SDLK_q;
    old[S::RightGun] = SDLK_e;
    require(readOld(old, S::Count) == S::defaults);
    auto custom = old;
    custom[S::Jump] = -4;
    require(readOld(custom, S::Count) == custom);
    // Recreating the old layout manually in a new build is intentional.
    fresh.keys = old;
    fresh.verticalFov = 89;
    std::stringstream saved;
    fresh.write(saved);
    S loaded;
    loaded.read(saved);
    require(loaded.verticalFov == 89);
    require(loaded.keys == old && loaded.limit() == 0 && loaded.sharing == fresh.sharing &&
            loaded.playerId.empty());
    loaded.limitIndex = 1;
    loaded.sharing = false;
    std::stringstream explicitChoice;
    loaded.write(explicitChoice);
    fresh.read(explicitChoice);
    require(!fresh.sharing && fresh.playerId.empty() && fresh.limit() == 60);
}

void verifySettings() {
    verifyControlProfiles();
    auto require = [](bool ok, int line=__builtin_LINE()) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Settings check failed at "+std::to_string(line));
    };
    auto &s = hud.settings;
    const auto previousPath = themePath;
    themePath = "work/new-options-" + std::to_string(savefile::processId()) + ".txt";
    loadTheme();
#ifdef SLIPSTREAM_PLAYTEST
    require(!s.sharing && s.playerId.empty() && s.limit() == 0 && !telemetry.enabled());
    saveTheme();
#else
    require(s.sharing && Telemetry::validId(s.playerId) && s.limit() == 0 && !telemetry.enabled());
    const auto firstId = s.playerId;
    s = {};
    loadTheme();
    require(firstId == s.playerId && !telemetry.enabled());
    s.playerId.clear();
    saveTheme();
    loadTheme();
    require(s.sharing && s.playerId.empty());
#endif
    const auto originalLog = logPath;
    logPath = themePath + ".beacon";
    require(savefile::write(logPath, "0 0 0\n", false) && savefile::remove(themePath));
    loadTheme();
    require(!s.sharing && s.playerId.empty() && savefile::remove(logPath));
    logPath = originalLog;
    themePath = previousPath;
    loadTheme();
    keydown(SDLK_F1);
    require(s.open && mode == Mode::Menu && world.sky.mode == Sky::Horizon);
    s.pointer(world, 1440, 537, 224, true);
    require(world.sky.mode == Sky::Halftone);
    s.pointer(world, 1440, 358, 224, true);
    require(world.sky.smooth());
    s.pointer(world, 1440, 179, 224, true);
    require(world.sky.mode == Sky::Horizon);
    keydown(SDLK_F2);
    require(world.sky.smooth());
    s.pointer(world, 1440, 395, 576, true);
    require(s.dragging == Settings::Fov && s.verticalFov == 75);
    s.pointer(world, 1440, 0, 576, false);
    require(s.verticalFov == Settings::minFov);
    s.pointer(world, 1440, 1440, 576, false);
    require(s.verticalFov == Settings::maxFov);
    s.sync(world);
    keydown(SDLK_LEFT);
    require(s.verticalFov == Settings::maxFov - 1);
    s.verticalFov = Settings::defaultFov;
    loadTheme();
    require(s.verticalFov == Settings::maxFov - 1);
    s.verticalFov = Settings::defaultFov;
    s.pointer(world, 1440, 178, 630, true);
    s.pointer(world, 1440, 330, 450, true);
    require(world.customActive && s.dragging == Settings::Shade);
    s.pointer(world, 1440, 520, 316, true);
    require(s.editing);
    for (char c : std::string("db267d"))
        keydown(c);
    require(!s.editing && world.theme().accent == 0xdb267d);
    frame("work/settings.png");
    auto press = [&](int x, int y, int button = SDL_BUTTON_LEFT) {
        SDL_Event e{};
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = button;
        e.button.x = x;
        e.button.y = y;
        require(settingsEvent(e));
        e.type = SDL_MOUSEBUTTONUP;
        require(settingsEvent(e));
    };
    const bool graphBefore = s.graph;
    const int limitBefore = s.limit();
    press(539, 632);
    require(s.style && s.graph == graphBefore && s.limit() == limitBefore);
    s.style = false;
    loadTheme();
    require(s.style);
    frame("work/style-meter.png");
    press(180, 700);
    require(full);
    keydown(SDLK_F11);
    require(!full);
    press(220, 111);
    require(s.view == Settings::Controls);
    press(298, 444);
    require(s.capture == Settings::Grab);
    keydown(SDLK_F1);
    require(s.reserved && s.open);
    keydown(SDLK_h);
    require(!s.pending() && s.label(Settings::Grab) == "H");
    press(298, 444);
    press(320, 509);
    require(s.conflict == Settings::Fire && s.label(Settings::Grab) == "H");
    frame("work/binding-conflict.png");
    keydown(SDLK_ESCAPE);
    require(s.open && !s.pending() && s.label(Settings::Fire) == "LMB");
    press(298, 444);
    press(320, 509);
    keydown(SDLK_RETURN);
    require(s.label(Settings::Fire) == "H" && s.label(Settings::Grab) == "LMB");
    runKey(-SDL_BUTTON_LEFT);
    runKey(SDLK_h);
    sampleBindings();
    require(input.grab && input.fire);
    input = {};
    press(298, 444);
    press(297, 444, SDL_BUTTON_X1);
    press(548, 625);
    require(s.label(Settings::Grab) == "MOUSE 4" && s.mouseScale() > .003f);
    frame("work/controls.png");
    keydown(SDLK_TAB);
    require(s.view == Settings::Audio);
    press(362, 222);
    press(230, 304);
    press(494, 386);
    press(560, 468);
    press(230, 550);
    press(155, 602);
    press(495, 602);
    require(!s.mix.classic);
    press(455, 262);
    require(s.mix.classic && !hud.quiet && s.music == .25f);
    keydown(SDLK_LEFT);
    require(!s.mix.classic);
    keydown(SDLK_RIGHT);
    require(s.mix.classic);
    keydown(SDLK_b);
    require(hud.quiet);
    frame("work/audio-options.png");
    s.keys = Settings::defaults;
    s.mix={};
    s.sensitivity = s.master = s.effects = s.music = 1;
    hud.quiet = false;
    loadTheme();
    require(hud.quiet && s.music == .25f && s.master == .5f && s.effects == .75f);
    require(s.mix==MixOptions{.88f,.25f,true,true,true});
    require(s.label(Settings::Grab) == "MOUSE 4" && s.mouseScale() > .003f);
    press(160, 700);
    require(s.resetting);
    keydown(SDLK_RETURN);
    require(s.master == 1 && s.music == 1 && s.effects == 1 && !hud.quiet && s.mix==MixOptions{});
    keydown(SDLK_TAB);
    require(s.view == Settings::Difficulty && s.rules == FlightRules{});
    press(150, 189);
    require(s.rules == FlightRules::preset(FlightRules::Assist));
    press(362, 275);
    require(s.currentPreset() == FlightRules::Custom && s.rules.coyoteMs == 150);
    press(390, 188);
    require(s.rules == FlightRules::preset(FlightRules::Expert));
    loadTheme();
    press(470, 188);
    require(s.rules.coyoteMs == 150 && s.rules.rewinds == 4);
    keydown(SDLK_DOWN);
    keydown(SDLK_RIGHT);
    require(s.rules.coyoteMs == 155 && game.rules == s.rules);
    frame("work/difficulty.png");
    press(210, 705);
    require(s.rulePage == 1 && s.ruleFocus == 0 && s.rules.coyoteMs == 155);
    press(362, 275);
    press(362, 362);
    press(362, 449);
    press(362, 536);
    press(362, 623);
    press(600, 536);
    require(s.rules.airControlPct == 125 && s.rules.bufferMs == 150 && s.rules.attackPct == 125 &&
            s.rules.immunityMs == 1550 && s.rules.timeSlipPct == 125 && game.rules == s.rules);
    frame("work/difficulty-2.png");
    auto savedRules = s.rules;
    press(572, 188);
    require(s.rules.peaceful && !s.rules.enemiesPct && game.rules.peaceful);
    loadTheme();
    require(s.currentPreset() == FlightRules::Peaceful && s.customRules == savedRules);
    keydown(SDLK_PAGEUP);
    frame("work/difficulty-peaceful.png");
    keydown(SDLK_PAGEDOWN);
    press(470, 188);
    require(s.rules == savedRules);
    press(150, 189);
    loadTheme();
    press(470, 188);
    require(s.rules == savedRules && game.rules == savedRules);
    keydown(SDLK_PAGEUP);
    require(s.rulePage == 0);
    press(300, 188);
    require(s.rules == FlightRules{});
    keydown(SDLK_TAB);
#ifdef SLIPSTREAM_PLAYTEST
    require(s.view == Settings::Display && !s.sharing && !telemetry.enabled());
#else
    require(s.view == Settings::Data && !s.sharing && s.playerId.empty());
    press(590, 448);
    require(!s.sharing && s.playerId.empty());
    frame("work/data-options.png");
    press(590, 193);
    require(s.sharing && s.playerId.empty() && !telemetry.enabled());
    press(590, 448);
    std::string id = s.playerId;
    require(Telemetry::validId(id));
    s.sharing = false;
    s.playerId.clear();
    loadTheme();
    require(s.sharing && s.playerId == id && !telemetry.enabled());
    press(490, 448);
    require(s.sharing && s.playerId.empty());
    press(590, 448);
    require(Telemetry::validId(s.playerId) && s.playerId != id);
    press(490, 193);
    loadTheme();
    require(!s.sharing && s.playerId.empty() && !telemetry.enabled());
#endif
    press(220, 111);
    press(160, 700);
    press(579, 700);
    require(s.keys == Settings::defaults && s.sensitivity == 1);
    keydown(SDLK_ESCAPE);
    require(!s.open && mode == Mode::Menu && running);
    world.setTheme(0);
    world.sky.mode = Sky::Horizon;
    loadTheme();
    require(world.customActive && world.theme().accent == 0xdb267d && world.sky.smooth());
    frame("work/smooth-sky.png");
    require(s.paste(world, "#000000") && world.theme().accent == 0);
    require(s.paste(world, "#FFFFFF") && world.theme().accent == 0xffffff);
    require(!s.paste(world, "XXXXXX"));
    keydown(SDLK_t);
    require(!world.customActive && world.themeIndex == 0 && world.sky.smooth());
    keydown(SDLK_F2);
    loadTheme();
    require(world.sky.mode == Sky::Halftone && world.themeIndex == 0);
    frame("work/print-sky.png");
    keydown(SDLK_F2);
    loadTheme();
    require(world.sky.mode == Sky::Horizon);
    frame("work/horizon-sky.png");
    for (auto legacy : {"HALFTONE", "SMOOTH"}) {
        std::ofstream(savefile::path(themePath)) << world.theme().name << " 000000 " << legacy << '\n';
        loadTheme();
        require(world.sky.mode == (std::string(legacy) == "SMOOTH" ? Sky::Smooth : Sky::Horizon));
    }
    world.sky.mode = Sky::Horizon;
    saveTheme();
}
