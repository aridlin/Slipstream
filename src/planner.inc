// Endless and Ghost Race both accept four decimal digits, including
// leading zeroes. A cancelled edit must leave the selected seed intact.
bool seedAction(auto &ui,int id,int &seed) {
    if (ui.numberPad) {
        if (id == PlanBack || id == PlanAccept) {
            if (id == PlanAccept && ui.digits) seed = ui.entered;
            ui.numberPad = false;
            ui.digits = 0;
        } else if (id == PlanErase && ui.digits) {
            ui.entered /= 10;
            --ui.digits;
        } else if (id >= PlanDigit0 && id <= PlanDigit9 && ui.digits < 4) {
            ui.entered = ui.entered * 10 + id - PlanDigit0;
            ++ui.digits;
        }
        return true;
    }
    return false;
}
bool seedKey(auto &ui,SDL_Keycode &k) {
    if (k == SDLK_KP_0) k = SDLK_0;
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) k = SDLK_1 + k - SDLK_KP_1;
    if (ui.numberPad) {
        if (k == SDLK_ESCAPE) act(PlanBack);
        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) act(PlanAccept);
        else if (k == SDLK_BACKSPACE) act(PlanErase);
        else if (k >= SDLK_0 && k <= SDLK_9) act(PlanDigit0 + k - SDLK_0);
        return true;
    }
    return false;
}
// All setup interactions end here, including the portrait touch targets.
void planAction(int id) {
    auto &ui = hud.planner;
    hud.hot = None;
    const auto &profile = hud.settings.rules;
    if(seedAction(ui,id,ui.draft.values[EndlessPlan::Seed])) return;
    if (id == PlanSeedInput) {
        ui.row = ui.entered = ui.digits = 0;
        ui.numberPad = true;
    } else if (id == EditEndless) {
        ui = {hud.settings.endless};
        ui.open = true;
    } else if (id == PlanBack) {
        ui.open = false;
    } else if (id == PlanFly) {
        hud.settings.endless = ui.draft;
        ui.open = false;
        saveTheme();
        startDistance(false, &hud.settings.endless);
    } else if (id == PlanReset) {
        ui = {};
        ui.open = true;
    } else if (id == PlanCourse || id == PlanPilot) {
        ui.tab = id == PlanPilot;
        ui.row = ui.digits = 0;
    } else if (id >= PlanMinus && id <= PlanLast) {
        ui.row = (id - PlanMinus) / 2;
        if (ui.locked(ui.field(), profile)) return;
        ui.draft.turn(ui.field(), (id - PlanMinus) % 2 ? 1 : -1);
        ui.digits = 0;
    } else if (id == PlanShuffle) {
        ui.draft.turn(EndlessPlan::Seed, 1 + int(seeds() % 9999));
        ui.row = ui.digits = 0;
    }
}
bool planKey(SDL_Keycode k) {
    auto &ui = hud.planner;
    if (!ui.open) {
        if (k != SDLK_u || mode != Mode::Menu || hud.settings.open || hud.room.active() ||
            hud.console.open || !hud.command.empty()) return false;
        act(EditEndless);
        return true;
    }
    if(seedKey(ui,k)) return true;
    if (k == SDLK_ESCAPE) act(PlanBack);
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) act(PlanFly);
    else if (k == SDLK_TAB) act(ui.tab ? PlanCourse : PlanPilot);
    else if (k == SDLK_r) act(PlanReset);
    else if (k == SDLK_n) act(PlanShuffle);
    else if (k == SDLK_UP || k == SDLK_DOWN) ui.focus(k == SDLK_DOWN ? 1 : -1, hud.settings.rules);
    else if (k == SDLK_LEFT || k == SDLK_RIGHT)
        act(PlanMinus + ui.row * 2 + int(k == SDLK_RIGHT));
    else if (k >= SDLK_0 && k <= SDLK_9) {
        if (ui.tab || ui.row || !ui.digits || ui.digits == 4) {
            ui.tab = ui.row = ui.digits = 0;
            ui.draft.values[EndlessPlan::Seed] = 0;
        }
        auto &seed = ui.draft.values[EndlessPlan::Seed];
        seed = 10 * seed + int(k - SDLK_0);
        ++ui.digits;
    }
    return true;
}
