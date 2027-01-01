// SDL touch is routed once. Menus receive one absolute pointer, flight
// uses independent fingers for steering, camera and simultaneous actions.
bool touchEvent(SDL_Event &e) {
    auto &pad = hud.pad;
    // A real mouse can follow a touch on the same display. Never reuse
    // the previous finger location to commit a click in another menu.
    const bool mouse = e.type==SDL_MOUSEMOTION ? e.motion.which!=SDL_TOUCH_MOUSEID &&
                       (e.motion.xrel || e.motion.yrel) :
                       e.type==SDL_MOUSEBUTTONDOWN && e.button.which!=SDL_TOUCH_MOUSEID;
    if (mouse && (mode!=Mode::Running || hud.offer.active()) && !pad.count && !pad.pressing)
        pad.enabled=false;
    if ((e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) ||
        e.type == SDL_APP_WILLENTERBACKGROUND) {
        pad.clear();
        hud.console.pressed = -1;
        cancelReset();
        input = {};
    }
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_AC_BACK)
        e.key.keysym.sym = SDLK_ESCAPE;
    if (e.type != SDL_FINGERDOWN && e.type != SDL_FINGERUP && e.type != SDL_FINGERMOTION)
        return false;
    pad.enabled = true;
    int width = 1, height = 1;
    SDL_GetWindowSize(window, &width, &height);
    auto finger = e.tfinger;
    const bool down = e.type == SDL_FINGERDOWN, up = e.type == SDL_FINGERUP;
    auto canvas = hud.layout(width, height, mode);
    const float w = canvas.width;
    pad.extra = canvas.extra;
    vec2 pos = canvas.at(finger.x, finger.y);
    if (hud.offer.active()) {
        if(down) {
            pad.cursor={finger.x,finger.y};
            offerPointer(finger.x,finger.y);
        }
        return true;
    }
    if (world.opening >= 0 || world.ending >= 0) {
        if (down)
            keydown(SDLK_SPACE);
        return true;
    }
    if (hud.stunt.active() && mode == Mode::Running && down) {
        const float x = w - w * .046f - 150;
        if (Hit{x, 32 - canvas.extra, 150, 56}.has(pos.x, pos.y)) {
            act(IntroExit);
            return true;
        }
    }
    auto &c = hud.console;
    const bool menu = (mode == Mode::Menu || mode == Mode::Paused) &&
                      !hud.settings.open && !hud.atm.open && !hud.wires.open;
    if (menu) {
        // A menu tap commits on release. Until then, a second finger can
        // cancel it and a fourth can open the console even over a button.
        if ((down || up) && !pad.contact(finger.fingerId, down))
            return true;
        if (down && pad.count > 1) {
            pad.pressing = false;
            c.pressed = -1;
            cancelReset();
            if (pad.count == 4 && !hud.slots.open && !hud.wardrobe.open && !hud.school.open && !hud.trial.open && !hud.trial.active && !hud.stunt.active() && !rewind.active && !hud.room.active())
                terminalToggle();
            return true;
        }
    }
    if (c.open) {
        int key = c.at(pos / 3.f);
        if (down && !pad.pressing) {
            pad.pointer = finger.fingerId;
            pad.pressing = true;
            c.pressed = key;
        }
        if (up && pad.pressing && pad.pointer == finger.fingerId) {
            pad.pressing = false;
            if (key == c.pressed && key >= 0)
                consoleKey(key);
            c.pressed = -1;
        }
        return true;
    }
    if (menu) {
        if (!down && (!pad.pressing || pad.pointer != finger.fingerId))
            return true;
        pad.cursor = {finger.x, finger.y};
        if ((down || up) && world.h > 0) {
            hud.draw(game, world, mode, finger.x, finger.y, muted, displayedTime());
            if (down) {
                pad.pointer = finger.fingerId;
                pad.pressing = true;
                pad.pressedAction = hud.hot;
                if (mode == Mode::Paused && hud.hot == Retry)
                    resetPressed = resetPointer = true;
            } else {
                pad.pressing = false;
                cancelReset();
                if (hud.hot == pad.pressedAction && hud.hot != Retry && hud.hot != None)
                    act(hud.hot);
            }
        }
        return true;
    }
    if (mode != Mode::Running || hud.wires.open || hud.atm.open || hud.settings.open) {
        if (!down && (!pad.pressing || pad.pointer != finger.fingerId))
            return true;
        if (down && pad.pressing)
            return true;
        pad.pointer = finger.fingerId;
        pad.pressing = !up;
        pad.cursor = {finger.x, finger.y};
        e = {};
        if (!down && !up) {
            e.type = SDL_MOUSEMOTION;
            e.motion.state = SDL_BUTTON_LMASK;
            e.motion.x = finger.x * width;
            e.motion.y = finger.y * height;
        } else {
            e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
            e.button.button = SDL_BUTTON_LEFT;
            e.button.x = finger.x * width;
            e.button.y = finger.y * height;
        }
        // A tap need not have been preceded by a hover frame.
        if (down && !hud.wires.open && !hud.atm.open && !hud.settings.open && world.h > 0)
            hud.draw(game, world, mode, finger.x, finger.y, muted, displayedTime());
        return false;
    }
    if (rewind.active || game.dead)
        return true;
    if (down && !game.aboard() && game.aimingAlly(24) && !game.team.busy()) {
        for (bool gun : {false,true}) if (hud.passHit(gun).has(pos.x,pos.y)) {
            passItem(gun);
            return true;
        }
    }
    if (down && hud.room.coop && hud.room.peerDown && hud.reviveHit().has(pos.x, pos.y)) {
        roomAction(RoomRevive);
        return true;
    }
    for (auto &point : pad.fingers) {
        if (down ? point.role != TouchPad::Free : point.role == TouchPad::Free || point.id != finger.fingerId)
            continue;
        if (down) {
            int role = pad.roleAt(pos, w, &game);
            if (!hud.school.uses(role)) role = TouchPad::Look;
            if (hud.stunt.active() && role != Settings::Jump && role != Settings::Board && role != TouchPad::Move)
                role = TouchPad::Look;
            if (pad.down(role))
                return true;
            point = {finger.fingerId, role, pos};
            if (role >= 0) {
                const auto &s = hud.settings;
                if (role == Settings::Rocket && input.rocket && game.run.airburst)
                    pad.secondRocketTap = true;
                // Touch buttons name actions, independent of the holster.
                if (role == Settings::Grab) {
                    input.grab |= game.canClimb();
                    return true;
                }
                if (role == Settings::Fire) {
                    input.fire = true;
                    input.altFire |= !game.canClimb();
                    return true;
                }
                runKey(s.keys[role]);
                if (hud.wires.open)
                    pad.clear();
                return true;
            }
        }
        if (up) {
            if (point.role == TouchPad::Move)
                pad.thumb = {};
            point = {};
            return true;
        }
        if (point.role == TouchPad::Move) {
            vec2 d = (pos - pad.stick(w)) / (85.f * TouchPad::scale(w));
            pad.thumb = glm::length(d) < .12f ? vec2(0) : d / max(1.f, glm::length(d));
        } else if (point.role == TouchPad::Look || point.role == Settings::Fire ||
                   point.role == Settings::Grab || point.role == Settings::Rocket) {
            vec2 d = (pos - point.at) * hud.settings.mouseScale() * 1.5f;
            game.yaw -= d.x;
            game.pitch = clamp(game.pitch - d.y, -1.47f, 1.37f);
        }
        point.at = pos;
        return true;
    }
    return true;
}
