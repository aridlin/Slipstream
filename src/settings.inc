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
void loadTheme() {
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
    hud.settings.read(file);
    if (inheritedDisplay)
        hud.settings.fullscreen = full;
    applySwitches();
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
    switch (hud.settings.match(k)) {
    case Settings::Jump:
        input.jump = true;
        break;
    case Settings::Dash:
        input.dash = true;
        break;
    case Settings::Pulse:
        input.pulse = true;
        break;
    case Settings::Rocket:
        input.rocket = true;
        break;
    case Settings::Fire:
        input.fire = true;
        break;
    case Settings::Grab:
        input.grab = true;
        break;
    case Settings::Board:
        interact();
        break;
    case Settings::Contracts:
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
        resetPressed = true;
        break;
    }
}
void sampleBindings() {
    const auto &s = hud.settings;
    input.f = s.held(Settings::Forward) - s.held(Settings::Back);
    input.x = s.held(Settings::Right) - s.held(Settings::Left);
    input.hold = s.held(Settings::Jump);
    input.dive = s.held(Settings::Dive);
    input.fire = input.fire || s.held(Settings::Fire);
    input.grab = input.grab || s.held(Settings::Grab);
    if(!game.canClimb()) {
        input.altFire |= input.grab;
        input.grab = false;
    }
    input.board = input.board || s.held(Settings::Board);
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
    } else if (s.view == Settings::Audio) {
        if (k == SDLK_m)
            act(Mute);
        else if (k == SDLK_b)
            act(ToggleMusic);
    } else if (s.view != Settings::Display)
        return true;
    else if (k == SDLK_BACKSPACE && s.editing) {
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
        if (h > 0) {
            float scale = 810.f / h;
            s.pointer(world, w * scale, (press ? e.button.x : e.motion.x) * scale,
                      (press ? e.button.y : e.motion.y) * scale, press, press ? e.button.button : 0);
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
void verifySettings() {
    auto require = [](bool ok, int line=__builtin_LINE()) {
        if (!ok || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Settings check failed at "+std::to_string(line));
    };
    auto &s = hud.settings;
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
    s.pointer(world, 1440, 320, 630, true);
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
    press(180, 700);
    require(full);
    keydown(SDLK_F11);
    require(!full);
    press(387, 103);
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
    require(input.grab && input.fire);
    input = {};
    press(298, 444);
    press(297, 444, SDL_BUTTON_X1);
    press(548, 625);
    require(s.label(Settings::Grab) == "MOUSE 4" && s.mouseScale() > .003f);
    frame("work/controls.png");
    keydown(SDLK_TAB);
    require(s.view == Settings::Audio);
    press(362, 265);
    press(230, 418);
    press(494, 571);
    keydown(SDLK_b);
    require(hud.quiet);
    frame("work/audio-options.png");
    s.keys = Settings::defaults;
    s.sensitivity = s.master = s.effects = s.music = 1;
    hud.quiet = false;
    loadTheme();
    require(hud.quiet && s.music == .25f && s.master == .5f && s.effects == .75f);
    require(s.label(Settings::Grab) == "MOUSE 4" && s.mouseScale() > .003f);
    press(160, 700);
    require(s.resetting);
    keydown(SDLK_RETURN);
    require(s.master == 1 && s.music == 1 && s.effects == 1 && !hud.quiet);
    keydown(SDLK_TAB);
    if(s.view==Settings::Experimental) {
        press(300,250);
        require(s.style);
        frame("work/experimental.png");
        keydown(SDLK_TAB);
    }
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
    press(387, 103);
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
