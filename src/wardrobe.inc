// The logbook is the only source of unlocks. A suit preference cannot grant
// a finished flight, including after a rollback or a trip to the sandbox.
std::string suitFile;
void readSuit() {
    world.suitDesign = 0;
    if (suitFile.empty()) return;
    std::ifstream in(savefile::path(suitFile));
    std::string version, extra;
    int design;
    if (in >> version >> design && version == "SUIT1" && !(in >> extra) &&
        Wardrobe::earned(design, log.bestStage))
        world.suitDesign = design;
}
void suitAction(int id) {
    auto &view = hud.wardrobe;
    if (!view.open) {
        if (id == SuitOpen && mode == Mode::Menu && !hud.trial.open && !hud.planner.open &&
            !hud.room.active() && !hud.settings.open && !hud.console.open && !hud.console.practice &&
            world.opening < 0 && world.room < 0) {
            view.enter(world.suitDesign, log.bestStage);
            hud.hot = None;
            hud.command.clear();
        }
        return;
    }
    const int old = view.preview;
    if (id >= SuitFirst && id <= SuitLast) view.preview = id - SuitFirst;
    if (id == SuitPrev || id == SuitNext)
        view.preview = (view.preview + Wardrobe::count + (id == SuitPrev ? -1 : 1)) % Wardrobe::count;
    if (old != view.preview) view.saveError = false;
    constexpr float step = 3.14159265f * .25f;
    if (id == SuitLeft || id == SuitRight) view.target += id == SuitLeft ? -step : step;
    if (id == SuitPose) {
        view.airborne = !view.airborne;
        view.target = view.airborne ? .42f : 2.56f;
        view.angle = view.target;
    }
    if (id == SuitEquip && Wardrobe::earned(view.preview, log.bestStage)) {
        const auto text = "SUIT1 " + std::to_string(view.preview) + "\n";
        view.saveError = suitFile.empty() ? !testing : !savefile::write(suitFile, text);
        if (!view.saveError) {
            view.worn = world.suitDesign = view.preview;
            selected = world.avatar = Avatar::Sova;
            world.form = 0;
        }
    }
    if (id == SuitBack) {
        view.open = false;
        hud.hot = None;
    }
}
void suitKey(SDL_Keycode k) {
    switch (k) {
    case SDLK_LEFT:  case SDLK_a: act(SuitPrev); break;
    case SDLK_RIGHT: case SDLK_d: act(SuitNext); break;
    case SDLK_UP:    case SDLK_w: act(SuitLeft); break;
    case SDLK_DOWN:  case SDLK_s: act(SuitRight); break;
    case SDLK_TAB: case SDLK_SPACE: act(SuitPose); break;
    case SDLK_KP_ENTER: case SDLK_RETURN: act(SuitEquip); break;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_i: act(SuitBack); break;
    case SDLK_F9: togglePortrait(); break;
    }
}
