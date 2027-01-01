// Multiplayer uses the same 810-unit grid as the solo HUD. Keep the touch target
// below the camera and pause controls, clear of the route and boss bars.
Hit HUD::reviveHit() const {
    const float left = contracts ? 484.f : 325.f;
    const bool crowded = width < left + 532;
    const float span = min(320.f, width * .37f);
    const float x = crowded ? (width - span) * .5f : max(left, (width - span) * .5f);
    return {x, crowded ? 295.f : 182.f, span, 64};
}

void HUD::roomFlight(const Game &g, const Theme &t) {
    const auto ink = t.ink, paper = t.paper, mark = legibleAccent(t);
    const int me = room.seat, peer = 1 - me;
    const bool revive = room.coop && room.peerDown && !room.reconnecting;
    const bool canPay = g.run.scrap >= 5;
    const auto b = reviveHit();
    if (revive) {
        const bool available = canPay && !room.pending;
        const bool over = pad.enabled && available && button(RoomRevive, b);
        rect(b.x, b.y, b.w, b.h, ink);
        if (available)
            rect(b.x + 3, b.y + 3, b.w - 6, b.h - 6, over ? paper : t.accent);
        const auto color = available ? (over ? ink : accentText(t)) : paper;
        const std::string prompt = room.pending ? "REVIVING..."
                                   : !canPay ? "REVIVE   /   " + std::to_string(g.run.scrap) + " OF 5 SCRAP"
                                   : pad.enabled ? "REVIVE   /   5 SCRAP"
                                                 : "[V] REVIVE   /   5 SCRAP";
        const bool stop = room.stage < stages && !room.pending;
        const float cx = b.x + b.w * .5f;
        center(cx, b.y + (stop ? 28 : 39), prompt, min(19.f, (b.w - 20) / (.61f * prompt.size())), color);
        if (stop) {
            const std::string warning = g.run.floormart() ? "Finish alone for pickup only."
                                        : room.stage % 2  ? "Finish alone and skip the shop."
                                                          : "Finish alone and skip supplies.";
            center(cx, b.y + 50, warning, min(15.f, (b.w - 16) / (.61f * warning.size())), color);
        }
    }
    const std::string status = room.peerDown       ? "DOWN"
                               : room.peerDeck > 0 ? "DECK " + two(room.peerDeck)
                                                   : "IN AIR";
    // Use the gap between the timer and wallet on narrow layouts, where
    // the route strip is already omitted.
    const bool compact = width <= 1030;
    const float left = contracts && !compact ? 484.f : 325.f;
    const float right = width - (compact ? 350.f : pad.enabled ? 470.f : 262.f);
    const float span = min(308.f, max(135.f, right - left));
    const bool crowded = right - left < 135;
    if (revive && crowded)
        return; // The larger revive prompt already signals a downed ally.
    const std::string label =
        room.reconnecting ? "RECONNECTING..."
        : room.coop ? "ALLY   " + status + (span < 240 ? "" : "   /   " + two(room.peerScrap) + " SCRAP")
                    : "YOU " + two(room.score[me]) + " / RIVAL " + two(room.score[peer]) +
                          (span < 240 ? "" : "   " + status);
    const float y = compact ? 34.f : crowded ? 182.f : g.flagship ? 125.f : 74.f;
    const float x = max(left, min((width - span) * .5f, right - span));
    rect(x, y, span, 33, ink);
    rect(x, y, 4, 33, t.accent);
    center(x + span * .5f, y + 22, label, min(16.f, (span - 16) / (.61f * label.size())),
           room.peerDown || room.reconnecting ? mark : paper);
}

void HUD::roomUI(const Renderer &r, Mode mode) {
    using R = RoomView;
    const auto &[name, ink, shadow, accent, paper, disabled] = r.theme();
    const auto mark = legibleAccent(r.theme()), reverse = accentText(r.theme());
    const bool touch = pad.enabled;
    const auto state = room.state;
    const float cx = width / 2;
    const int me = room.seat, peer = 1 - me;
    const std::string kind = room.coop ? "CO-OP" : "RACE";
    const std::string score = "YOU  " + two(room.score[me]) + "     /     RIVAL  " + two(room.score[peer]);
    const std::string stage = "STAGE " + two(room.stage) + " / " + two(stages);

    auto caption = [&](float x, float y, float span, const std::string &line, unsigned col, float size = 18) {
        center(x, y, line, min(size, span / (.61f * max(size_t(1), line.size()))), col);
    };
    auto title = [&](float left, float y, float span, const std::string &line, unsigned col, float size) {
        float advance = 0;
        for (auto ch : line)
            advance += glyphs[0][int(ch)].adv / displaySize - .023f;
        const float h = min(size, span / max(1.f, advance));
        text(left + (span - advance * h) * .5f, y, line, h, col, true);
    };
    auto key = [&](Action action, Hit b, const std::string &s, bool primary = false, bool enabled = true,
                   float size = 20) {
        bool over = enabled && button(action, b);
        bool color = primary != over;
        rect(b.x, b.y, b.w, b.h, ink);
        rect(b.x + 3, b.y + 3, b.w - 6, b.h - 6, !enabled ? disabled : color ? accent : paper);
        caption(b.x + b.w * .5f, b.y + b.h * .5f + size * .33f, b.w - 16, s, enabled && color ? reverse : ink,
                size);
    };
    if (state == R::Countdown) {
        // Keep the first jump visible while both pilots line up.
        const float left = cx - 149;
        rect(left, 74, 298, 173, ink);
        caption(cx, 107, 270, kind + "   /   " + stage, paper);
        title(left, 219, 298, std::to_string(std::clamp(int(ceilf(room.countdown)), 1, 3)), mark, 136);
        rect(left, 239, 298 * sat(room.countdown / 3), 8, accent);
        return;
    }
    if (state == R::Down) {
        const std::string watching = room.coop ? "ALLY" : "RIVAL";
        rect(cx - 170, 35, 340, 45, ink);
        caption(cx, 64, 320,
                watching + (room.peerDeck ? "   /   DECK " + two(room.peerDeck) : "   /   IN AIR"), paper);
        const float w = min(690.f, width - 52), x = cx - w / 2;
        rect(x, 642, w, 114, ink);
        rect(x, 642, 6, 114, accent);
        text(x + 23, 695, room.reconnecting ? "RECONNECTING..." : "YOU'RE DOWN", 47, mark, true);
        auto status = room.coop ? "Revive costs 5 scrap.   /   Ally has " + two(room.peerScrap)
                                : "Waiting for your rival.   /   " + score;
        text(x + 24, 733, status, min(17.f, (w - 233) / (.61f * status.size())), paper);
        key(RoomLeave, {x + w - 188, 663, 166, 72}, touch ? "LEAVE" : "[ESC] LEAVE");
        return;
    }

    rect(0, 0, width, 810, ink, .40f);
    const bool lobby = state == R::Lobby, join = state == R::Join, waiting = state == R::Waiting;
    const bool paused = state == R::Flying && mode == Mode::Paused;
    const bool result = state == R::Result, end = state == R::End;
    const bool playing = paused || result || end;
    const float w = min(width - 50, lobby ? 680.f : join ? 512.f : 596.f);
    const float h = lobby ? 556 : join ? 704 : waiting ? 394 : result || paused ? 435 : 342;
    const float x = cx - w / 2, y = 405 - h / 2, left = x + 24, span = w - 48;
    rect(x + 8, y + 8, w, h, ink);
    rect(x, y, w, h, ink);
    rect(x + 3, y + 50, w - 6, h - 53, paper);
    for (int j = 0; j < 3; ++j) {
        float a = x + 18 + 7 * j, b = y + 14 + j * 8;
        quad({a, b}, {a + 45 - 12 * j, b}, {a + 40 - 12 * j, b + 5}, {a + 5, b + 5}, accent);
    }
    text(x + 79, y + 32,
         join                                                   ? "JOIN ROOM"
         : lobby || state == R::Error || state == R::Connecting ? "MULTIPLAYER"
                                                                : kind,
         19, paper);
    if (playing)
        text(x + w - 171, y + 32, stage, 17, mark);
    else if (lobby)
        text(x + w - 119, y + 32, "2 PLAYERS", 17, mark);

    const float base = y + h - 82;
    if (lobby) {
        text(left, y + 119, "HOST A ROOM", 54, ink, true);
        const float cw = (span - 14) / 2;
        for (int j = 0; j < 2; ++j) {
            const float a = left + (cw + 14) * j, b = y + 145;
            const bool over = button(j ? HostCoop : HostRace, {a, b, cw, 205});
            rect(a, b, cw, 205, ink);
            rect(a + 3, b + 78, cw - 6, 124, over ? accent : paper);
            const auto fg = over ? reverse : ink;
            // A pair of contrails and two dart silhouettes. In co-op they
            // fly in formation, in race one is crossing the chequered line.
            float flag = a + cw - 67;
            if (!j) {
                for (int u = 0; u < 4; ++u)
                    for (int v = 0; v < 6; ++v)
                        if ((u + v) % 2 == 0)
                            rect(flag + 10 * u, b + 9 + 10 * v, 10, 10, paper);
            } else {
                rect(flag + 14, b + 18, 12, 42, accent);
                rect(flag - 1, b + 33, 42, 12, accent);
            }
            for (int n = 0; n < 2; ++n) {
                const float endX = flag - (j ? 24 : n ? 74 : 7), py = b + 24 + 30 * n;
                auto color = n ? paper : accent;
                rect(a + 20, py - 2, endX - a - 61, 4, color, .72f);
                quad({endX - 38, py - 11}, {endX, py}, {endX - 38, py + 11}, {endX - 31, py}, color);
            }
            text(a + 16, b + 131, j ? "CO-OP" : "RACE", 50, fg, true);
            text(a + 17, b + 161, j ? "Either pilot can finish." : "First across gets a point.", 16, fg);
            text(a + 17, b + 185, j ? "Revive for 5 scrap." : "Highest score wins.", 16, fg);
        }
        key(JoinRoom, {left, y + 376, span, 77}, "JOIN WITH CODE", true, true, 24);
    } else if (join || waiting) {
        const auto digits = join ? room.digits : std::to_string(1000000 + room.code).substr(1);
        if (waiting)
            title(left, y + 118, span, "ROOM CODE", ink, 56);
        const float top = y + (join ? 77 : 139), unit = (span + 8) / 6;
        for (size_t j = 0; j < 6; ++j) {
            float a = left + j * unit;
            rect(a, top, unit - 8, 86, ink);
            if (j < digits.size())
                caption(a + (unit - 8) * .5f, top + 63, unit - 14, digits.substr(j, 1), paper, 54);
            else if (j == digits.size())
                rect(a + 8, top + 68, unit - 24, 6, accent);
        }
        if (waiting)
            caption(cx, y + 276, span, "Waiting for a second pilot...", ink, 20);
        else {
            const float keyW = (span - 18) / 3;
            for (int i = 0; i < 12; ++i) {
                const int num = i == 10 ? 0 : i + 1;
                const Hit b{left + (keyW + 9) * (i % 3), y + 187 + 102 * (i / 3), keyW, 93};
                if (i == 9)
                    key(RoomErase, b, "ERASE", false, !digits.empty());
                else if (i == 11)
                    key(RoomConfirm, b, "JOIN", true, digits.size() == 6);
                else
                    key(Action(RoomDigit0 + num), b, std::to_string(num), false, digits.size() < 6, 32);
            }
        }
    } else {
        const bool retry = room.winner < 0;
        const bool mine = room.winner == me;
        std::string head, detail;
        if (paused) {
            head = "IN FLIGHT";
            detail = "The room stays live while you pause.";
        } else if (end) {
            head = room.coop                            ? "BORDER REACHED"
                   : room.score[me] == room.score[peer] ? "DRAW"
                   : room.score[me] > room.score[peer]  ? "YOU WIN"
                                                        : "RIVAL WINS";
            detail = room.coop ? "Team flight complete" : score;
        } else if (result) {
            head = retry ? "BOTH DOWN" : room.coop ? "STAGE CLEAR" : mine ? "YOUR POINT" : "RIVAL'S POINT";
            detail = room.coop ? (retry  ? "Retry stage " + two(room.stage)
                                  : mine ? "You made the crossing."
                                         : "Your ally made the crossing.")
                               : score;
        } else {
            head = state == R::Error ? "ROOM UNAVAILABLE" : "CONNECTING...";
        }
        title(left, y + 137, span, head, ink, 76);
        if (!detail.empty())
            caption(cx, y + 186, span, detail, ink, 21);
        if (!room.message.empty() && !paused)
            caption(cx, y + (detail.empty() ? 200 : 224), span, room.message, ink);
        if (paused || result) {
            Hit ready{left, y + 254, span, 80};
            if (paused)
                key(Play, ready, touch ? "RESUME" : "[ESC] RESUME", true);
            else if (room.ready || room.pending || room.reconnecting) {
                rect(left, ready.y, span, ready.h, ink);
                caption(cx, ready.y + 47, span - 16,
                        room.reconnecting ? "RECONNECTING..."
                        : room.ready      ? "WAITING FOR OTHER PILOT..."
                                          : "READY...",
                        mark);
            } else {
                std::string prompt = touch ? "" : "[ENTER] ";
                prompt += retry ? "RETRY" : "READY";
                if (room.peerReady)
                    prompt += "   /   OTHER PILOT READY";
                key(RoomReady, ready, prompt, true);
            }
        }
    }
    const bool escape = !touch && !paused;
    key(playing ? RoomLeave : RoomBack, {left, base, span, 58},
        std::string(escape ? "[ESC] " : "") + (playing                             ? "LEAVE ROOM"
                                               : waiting || state == R::Connecting ? "CANCEL"
                                                                                   : "BACK"));
}
