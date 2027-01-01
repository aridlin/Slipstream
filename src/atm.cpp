#include "atm.hpp"
#include "ui.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace {
constexpr float width = 1220.f;
constexpr unsigned lifetime = 120000;
constexpr Hit backKey{665, 83, 171, 49}, enterKey{648, 548, 190, 64};
constexpr Hit confirm{86, 527, 498, 73}, phoneKey{86, 391, 498, 52};
Hit menu(int i) {
    return {86, 298.f + i * 87, 498, 74};
}
constexpr int perPage = 3, total = int(bko::perks.size());
static_assert(total % perPage == 0 && total <= 9);
constexpr Hit previous{86, 549, 161, 55}, following{423, 549, 161, 55};
Hit perk(int i) {
    return {86, 255.f + i * 97, 498, 87};
}
Hit quick(int i) {
    return {86.f + i * 169, 391, 160, 52};
}
Hit pad(int i) {
    return {648.f + i % 3 * 66, 247.f + i / 3 * 72, 58, 60};
}
constexpr SDL_Keycode keys[] = {SDLK_1, SDLK_2, SDLK_3, SDLK_4,      SDLK_5, SDLK_6,
                                SDLK_7, SDLK_8, SDLK_9, SDLK_PERIOD, SDLK_0, SDLK_BACKSPACE};

// HUD units use an 810-point canvas. Fit the entire device, including
// the separate phone, on narrow displays without shifting the hit boxes.
struct Layout {
    float s, x, y;
    explicit Layout(float w)
        : s(std::min(1.f, (w - 16.f) / width)), x((w - width * s) * .5f), y(810.f * (1 - s)) {}
    vec2 local(float a, float b) const { return {(a - x) / s, (b - y) / s}; }
};

std::string plain(int value) {
    return std::to_string(value / 100) + "." + std::to_string(100 + value % 100).substr(1);
}
int parse(const std::string &text) {
    int value = 0, digits = -1;
    for (char c : text) {
        if (c == '.') {
            digits = 0;
            continue;
        }
        value = value * 10 + c - '0';
        if (digits >= 0)
            ++digits;
    }
    return value * (digits <= 0 ? 100 : digits == 1 ? 10 : 1);
}
} // namespace

void ATM::begin(const bko::Bank &bank) {
    *this = ATM{};
    account = &bank;
    open = true;
    start = 501;
}
void ATM::close() {
    *this = ATM{};
}
void ATM::change(Page next) {
    input.clear();
    message.clear();
    page = next;
}
float ATM::phoneY() const {
    float t = std::min(1.f, (SDL_GetTicks() - motion) / 305.f);
    float end = raised ? 0.f : 501.f;
    return end + (start - end) * (1 - t) * (1 - t) * (1 - t);
}
bool ATM::valid() const {
    return code && SDL_GetTicks() - issued < lifetime;
}
void ATM::issue() {
    // A one-use in-game prop. Keep the route generator independent of PLIK.
    static std::mt19937 rng(SDL_GetTicks());
    int previous = code;
    do {
        code = std::uniform_int_distribution<int>(100000, 999999)(rng);
    } while (code == previous);
    issued = SDL_GetTicks();
    if (page == Pin) {
        input.clear();
        message.clear();
    }
}
int ATM::available(const Game &g) const {
    return page == CashIn ? g.run.walletPLN() : std::min(account->balance, bko::limit - g.run.withdrawn);
}
void ATM::submit(Game &g, const Transaction &commit) {
    if (page == Receipt) {
        change(Home);
        return;
    }
    bko::Action action;
    if (page == Review) {
        action = bko::Buy;
        amount = bko::perks[selected].price;
        if (account->has(selected)) {
            message = "Already installed.";
            return;
        }
        if (account->balance < amount) {
            message = "Deposit more money to unlock this upgrade.";
            return;
        }
    } else if (page == Pin) {
        if (!valid()) {
            message =
                code ? "Code expired. Get a fresh code on the phone." : "Take out your phone first.  [P]";
            return;
        }
        if (input != std::to_string(code)) {
            message = "Incorrect PLIK code. Try again.";
            input.clear();
            return;
        }
        action = bko::Withdraw;
    } else if (page == CashIn || page == CashOut) {
        amount = parse(input);
        if (amount <= 0) {
            message = "Enter an amount above 0.00 zł.";
            return;
        }
        if (amount > available(g)) {
            if (page == CashIn)
                message = "Not enough cash in your wallet.";
            else if (amount > bko::limit - g.run.withdrawn)
                message = "Over the withdrawal limit for this run.";
            else
                message = "Not enough money in your account.";
            return;
        }
        if (page == CashOut) {
            change(Pin);
            return;
        }
        action = bko::Deposit;
    } else
        return;
    if (!commit(action, action == bko::Buy ? selected : amount)) {
        message = "Could not save. No funds moved. Try again.";
        return;
    }
    last = action;
    if (action == bko::Withdraw)
        code = 0;
    change(Receipt);
}
void ATM::key(SDL_Keycode k, Game &g, const Transaction &commit) {
    if (!open)
        return;
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9)
        k = SDLK_1 + k - SDLK_KP_1;
    if (k == SDLK_KP_0)
        k = SDLK_0;
    if (k == SDLK_KP_ENTER)
        k = SDLK_RETURN;
    if (k == SDLK_KP_PERIOD || k == SDLK_COMMA)
        k = SDLK_PERIOD;
    for (int i = 0; i < 12; ++i)
        if (k == keys[i]) {
            pressed = i;
            strike = SDL_GetTicks();
        }
    if (k == SDLK_ESCAPE) {
        if (page == Home)
            close();
        else if (page == Review)
            change(Upgrades);
        else if (page == Pin) {
            change(CashOut);
            input = plain(amount);
        } else
            change(Home);
        return;
    }
    if (k == SDLK_p) {
        start = phoneY();
        raised = !raised;
        motion = SDL_GetTicks();
        if (raised && !valid())
            issue();
        return;
    }
    if (k == SDLK_RETURN) {
        pressed = 12;
        strike = SDL_GetTicks();
        submit(g, commit);
        return;
    }
    if (page == Home) {
        if (k == SDLK_d || k == SDLK_1)
            change(CashIn);
        if (k == SDLK_w || k == SDLK_2)
            change(CashOut);
        if (k == SDLK_u || k == SDLK_3)
            change(Upgrades);
    } else if (page == Upgrades) {
        // The printed number is the account slot, even on the last page.
        // Derive the page from that slot so Back restores the correct list.
        if (k >= SDLK_1 && k < SDLK_1 + total) {
            selected = k - SDLK_1;
            change(Review);
        } else if (k == SDLK_LEFT || k == SDLK_PAGEUP)
            selected = (selected + total - perPage) % total;
        else if (k == SDLK_RIGHT || k == SDLK_PAGEDOWN)
            selected = (selected + perPage) % total;
    } else if (page == CashIn || page == CashOut || page == Pin) {
        message.clear();
        if (k == SDLK_BACKSPACE) {
            if (!input.empty())
                input.pop_back();
        } else if (page != Pin && k == SDLK_PERIOD && input.find('.') == std::string::npos) {
            if (input.empty())
                input = "0";
            input += '.';
        } else if (k >= SDLK_0 && k <= SDLK_9) {
            if (page == Pin) {
                if (input.size() < 6)
                    input += char(k);
            } else {
                size_t dot = input.find('.');
                if (input == "0")
                    input.clear();
                if (dot == std::string::npos ? input.size() < 7 : input.size() - dot < 3)
                    input += char(k);
            }
        }
    }
}
void ATM::pointer(float canvas, float mx, float my, Game &g, const Transaction &commit) {
    vec2 local = Layout(canvas).local(mx, my);
    float x = local.x, y = local.y;
    auto hit = [&](Hit h) { return h.has(x, y); };
    auto tap = [&](SDL_Keycode k) { key(k, g, commit); };
    float py = phoneY();
    if (hit({918, 98 + py, 288, 566})) {
        if (raised && hit({937, py + 308, 250, 231}))
            issue();
        else
            tap(SDLK_p);
        return;
    }
    if (hit(backKey)) {
        tap(SDLK_ESCAPE);
        return;
    }
    if (hit(enterKey)) {
        tap(SDLK_RETURN);
        return;
    }
    for (int i = 0; i < 12; ++i)
        if (hit(pad(i))) {
            tap(keys[i]);
            return;
        }
    if (page == Upgrades && (hit(previous) || hit(following))) {
        tap(hit(previous) ? SDLK_LEFT : SDLK_RIGHT);
        return;
    }
    if (page == Home || page == Upgrades) {
        int first = page == Home ? 0 : selected / perPage * perPage;
        for (int i = 0; i < 3; i++)
            if (hit(page == Home ? menu(i) : perk(i))) {
                tap(SDLK_1 + first + i);
                return;
            }
    } else if (hit(confirm))
        tap(SDLK_RETURN);
    else if (page == Pin && hit(phoneKey)) {
        if (raised && !valid())
            issue();
        else
            tap(SDLK_p);
    } else if (page == CashIn || page == CashOut) {
        for (int i = 0; i < 3; i++)
            if (hit(quick(i))) {
                input = plain(i == 2 ? available(g) : i == 0 ? 500 : 1000);
                message.clear();
            }
    }
}
void ATM::event(const SDL_Event &e, SDL_Window *window, Game &g, const Transaction &commit) {
    if (!open)
        return;
    if (e.type == SDL_KEYDOWN && (!e.key.repeat || e.key.keysym.sym == SDLK_BACKSPACE))
        key(e.key.keysym.sym, g, commit);
    if (page == Upgrades && e.type == SDL_MOUSEWHEEL && e.wheel.y) {
        bool next = (e.wheel.y < 0) != (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
        key(next ? SDLK_RIGHT : SDLK_LEFT, g, commit);
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        if (h > 0)
        {
            Canvas canvas(w, h);
            auto at = canvas.at(float(e.button.x) / w, float(e.button.y) / h);
            pointer(canvas.width, at.x, at.y, g, commit);
        }
    }
}

namespace {
// Geometry is drawn in terminal space, then transformed as a single unit.

struct Console {
    HUD &u;
    vec2 pointer;
    unsigned ink, paper, accent, onAccent, glow, shadow;
    Console(HUD &ui, const Theme &t, const Layout &layout)
        : u(ui), pointer(layout.local(ui.mouseX, ui.mouseY)), ink(t.ink), paper(t.paper), accent(t.accent),
          onAccent(accentText(t)), glow(legibleAccent(t)) {
        shadow = t.shadow;
    }
    bool over(Hit h) const { return h.has(pointer.x, pointer.y); }
    void arc(float x, float y, float a, float b, float r, float w, unsigned tone) {
        auto at = [&](float j, float radius) {
            float t = (a + j * (b - a)) * .017453293f;
            return vec2(x + radius * cosf(t), y + radius * sinf(t));
        };
        int n = int(std::abs(b - a) / 10) + 1;
        for (int i = 0; i < n; i++) {
            float p = float(i) / n, q = float(i + 1) / n;
            u.quad(at(p, r), at(q, r), at(q, r - w), at(p, r - w), tone);
        }
    }
    void dot(float x, float y, float r, unsigned c) { arc(x, y, 0, 360, r, r, c); }
    void box(float x, float y, float w, float h, float r, unsigned c) {
        r = std::min({w * .5f, h * .5f, r});
        u.rect(x + r, y, w - 2 * r, h, c);
        u.rect(x, y + r, r, h - 2 * r, c);
        u.rect(x + w - r, y + r, r, h - 2 * r, c);
        arc(x + r, y + r, 180, 270, r, r, c);
        arc(x + w - r, y + r, 270, 360, r, r, c);
        arc(x + w - r, y + h - r, 0, 90, r, r, c);
        arc(x + r, y + h - r, 90, 180, r, r, c);
    }
    void line(float x, float y, float a, float b, float thickness, unsigned c) {
        u.line({x, y}, {a, b}, thickness, c);
    }
    void mid(float x, float y, const std::string &text, float size, unsigned c) {
        u.center(x, y, text, size, c);
    }
    void amount(float x, float y, int money, float size, unsigned c) {
        auto s = bko::pln(money);
        mid(x, y, s, std::min(size, 392.f / (s.size() - 1)), c);
    }
    // Folded sheet metal has hard cuts. Keep the circular strokes for
    // stamped details and turn the density of the ink dots with the light.
    void plate(float x, float y, float w, float h, float r, unsigned c) {
        r = std::min({w * .5f, h * .5f, r});
        u.quad({x + r, y}, {x + w - r, y}, {x + w, y + r}, {x, y + r}, c);
        u.rect(x, y + r, w, h - 2 * r, c);
        u.quad({x, y + h - r}, {x + w, y + h - r}, {x + w - r, y + h}, {x + r, y + h}, c);
    }
    void dots(float x, float y, int cols, int rows, unsigned c, float pitch = 5) {
        for (int i = 0; i < cols; i++)
            for (int j = 0; j < rows; j++) {
                float a = x + (i + .5f * (j % 2)) * pitch, b = y + j * pitch;
                float k = pitch * (.11f + .4f * float(j + 1) / rows);
                u.quad({a - k, b}, {a, b - k}, {a + k, b}, {a, b + k}, c);
            }
    }
    void logo(float x, float y, float r, unsigned c, unsigned coin) {
        // Winged roundel on both the cabinet and the handset.
        for (float s : {-1.f, 1.f})
            for (int i = 0; i < 3; i++) {
                float a = y + r * (i * .36f - .51f), l = x + s * r * (1.9f - i * .3f), m = x + s * r * .69f;
                u.quad({l, a}, {m, a}, {m, a + .25f * r}, {l - s * .23f * r, a + .25f * r}, c);
            }
        arc(x, y, 0, 360, r, .17f * r, c);
        dot(x, y, .58f * r, coin);
    }
    void screw(float x, float y) {
        dot(x, y + 1, 7, paper);
        dot(x, y, 7, ink);
        dot(x, y, 5, shadow);
        arc(x, y, 195, 286, 5, 2, paper);
        line(x - 3, y + 3, x + 3, y - 3, 2, ink);
    }
    void shell(const ATM &a) {
        // Stamped end caps and a folded orange hood sit proud of the screen.
        plate(4, 29, 885, 908, 42, ink);
        plate(10, 32, 866, 876, 39, shadow);
        plate(15, 35, 850, 870, 35, accent);
        dots(19, 125, 2, 139, ink);
        dots(852, 125, 3, 139, ink);
        plate(30, 46, 818, 814, 27, ink);
        plate(38, 53, 802, 775, 20, accent);
        dots(45, 590, 158, 13, shadow);
        plate(24, 46, 834, 102, 25, ink);
        u.quad({41, 56}, {840, 56}, {830, 49}, {51, 49}, paper);
        logo(99, 101, 28, paper, glow);
        u.text(166, 131, "BKO", 82, paper, true, -.04f);
        u.text(306, 118, "BANK OLSKI", 41, paper, true, -.04f);
        for (int j = 0; j < 5; j++) {
            float x = 504.f + j * 27;
            u.quad({x + 29, 66}, {x + 49, 66}, {x + 16, 137}, {x - 4, 137}, j < 3 ? shadow : glow);
        }
        plate(backKey.x, backKey.y - 3, backKey.w, backKey.h, 7, over(backKey) ? glow : paper);
        mid(750, 111, a.page == ATM::Home ? "EXIT  [ESC]" : "BACK  [ESC]", 18, ink);
        plate(39, 159, 586, 492, 17, shadow);
        plate(39, 154, 586, 491, 17, ink);
        plate(51, 165, 560, 467, 9, shadow);
        plate(56, 170, 551, 458, 5, paper);
        for (float x : {49.f, 614.f})
            for (float y : {172.f, 627.f})
                screw(x, y);
        plate(632, 159, 220, 492, 14, shadow);
        plate(632, 154, 220, 491, 14, ink);
        for (int x : {652, 831})
            screw(x, 177);
        u.text(699, 199, "KEYPAD", 32, paper, true, -.035f);
        for (int j = 0; j < 20; j++) {
            float x = 650 + j * 9.4f;
            u.quad({x, 225}, {x + 6, 225}, {x + 10, 214}, {x + 4, 214}, j < 3 ? glow : shadow);
        }
        // Split bill shutter, piano hinges and louvred speaker grille.
        plate(39, 664, 586, 129, 15, shadow);
        plate(39, 657, 586, 129, 15, ink);
        plate(53, 668, 558, 70, 10, shadow);
        dots(62, 669, 108, 5, ink);
        plate(66, 682, 531, 46, 8, ink);
        u.rect(80, 688, 500, 4, paper);
        u.rect(80, 718, 500, 3, shadow);
        for (float x : {88.f, 537.f})
            for (int i = 0; i < 3; i++) {
                float a = x + i * 15;
                u.quad({a, 768}, {a + 11, 768}, {a + 19, 748}, {a + 8, 748}, glow);
            }
        mid(332, 766, "CASH IN  /  CASH OUT", 20, paper);
        plate(632, 657, 220, 129, 14, ink);
        plate(640, 665, 204, 113, 9, shadow);
        dots(644, 718, 39, 11, ink);
        for (int i = 0; i < 7; i++) {
            float y = 681 + i * 12;
            u.quad({660, y}, {823, y}, {817, y + 8}, {654, y + 8}, ink);
            line(660, y, 822, y, 1, paper);
        }
        for (float x : {647.f, 837.f})
            for (float y : {673.f, 770.f})
                screw(x, y);
        for (float y : {152.f, 655.f, 796.f})
            for (float x : {22.f, 860.f})
                screw(x, y);
    }
    void dispense() {
        // The cash projects out of the shutter, with the printed pattern folded over its lip.
        u.quad({170, 699}, {495, 699}, {518, 802}, {142, 802}, ink);
        for (float depth : {10.f, 5.f, 0.f}) {
            u.quad({178, 700}, {486, 700}, {507, 784 + depth}, {157, 784 + depth}, paper);
            u.rect(164, 782 + depth, 337, 2, ink);
        }
        u.quad({186, 700}, {478, 700}, {496, 775}, {168, 775}, ink);
        u.quad({191, 700}, {473, 700}, {489, 770}, {175, 770}, paper);
        dots(198, 732, 53, 7, shadow);
        for (float x : {227.f, 437.f}) {
            dot(x, 732, 24, paper);
            arc(x, 732, 0, 360, 21, 3, ink);
            dot(x, 732, 13, accent);
        }
        plate(273, 701, 118, 65, 21, paper);
        logo(332, 734, 28, ink, accent);
        u.quad({179, 700}, {485, 700}, {487, 710}, {177, 710}, shadow);
    }
    void keyboard(int pressed) {
        for (int i = 0; i < 12; i++) {
            Hit b = pad(i);
            bool down = i == pressed;
            unsigned color = over(b) ? glow : paper;
            plate(b.x, b.y + 5, b.w, b.h, 11, ink);
            plate(b.x, b.y + 2, b.w, b.h, 6, shadow);
            float top = b.y + (down ? 7 : 0);
            plate(b.x, top, b.w, b.h - 6, 6, color);
            float x = b.x + b.w * .5f, y = top + 27;
            if (i == 11) {
                line(x - 17, y, x - 5, y - 11, 3, ink);
                line(x - 17, y, x - 5, y + 11, 3, ink);
                u.rect(x - 6, y - 12, 23, 3, ink);
                u.rect(x - 6, y + 9, 23, 3, ink);
                u.rect(x + 15, y - 12, 3, 24, ink);
                line(x, y - 5, x + 10, y + 5, 3, ink);
                line(x, y + 5, x + 10, y - 5, 3, ink);
            } else {
                mid(x, y + 10, std::string(1, char(keys[i])), 30, ink);
                if (i == 4)
                    box(x - 6, y + 16, 12, 3, 1.5f, shadow);
            }
        }
        plate(648, 556, 190, 64, 13, ink);
        plate(648, 551, 190, 64, 13, shadow);
        float depth = pressed == 12 ? 7.f : 0.f;
        plate(648, 548 + depth, 190, 60, 13, over(enterKey) ? paper : accent);
        mid(742, 586 + depth, "ENTER", 24, over(enterKey) ? ink : onAccent);
    }
    void button(Hit b, const std::string &text, bool primary = false, float size = 19) {
        bool hot = over(b);
        unsigned fg = hot ? paper : primary ? onAccent : ink;
        if (primary)
            u.rect(b.x + 5, b.y + 5, b.w, b.h, ink);
        u.rect(b.x, b.y, b.w, b.h, ink);
        u.rect(b.x + 2, b.y + 2, b.w - 4, b.h - 4, hot ? ink : primary ? accent : paper);
        mid(b.x + b.w * .5f, b.y + b.h * .5f + size * .35f, text, size, fg);
        if (primary) {
            float x = b.x + b.w - 22, y = b.y + b.h * .5f;
            line(x - 30, y, x, y, 6, fg);
            for (float d : {-1.f, 1.f})
                line(x - 13, y + d * 12, x + 1, y, 6, fg);
        }
    }
    void badge(float x, float y, int id, unsigned fg, unsigned bg, unsigned hi) {
        // Bespoke silhouettes, keyed to each action. Build the folds and
        // hatching in local coordinates so they survive a theme change.
        auto q = [&](vec2 a, vec2 b, vec2 d, vec2 e, unsigned c) {
            const vec2 ctr(x, y);
            u.quad(a + ctr, b + ctr, d + ctr, e + ctr, c);
        };
        auto l = [&](vec2 a, vec2 b, float w, unsigned c) {
            const vec2 ctr(x, y);
            u.line(a + ctr, b + ctr, w, c);
        };
        auto star = [&](float a, float b, float r, unsigned c) {
            auto tip = [&](int i) {
                float t = .62831853f * i;
                return vec2(a, b) + vec2(sinf(t), -cosf(t)) * r * (i % 2 ? .46f : 1.f);
            };
            for (int j = 0; j < 10; j += 2)
                q({a, b}, tip(j), tip(j + 1), tip(j + 2), c);
        };
        if (id == 0) {
            // A coin dropping through a folded slot.
            q({-19, -1}, {20, -1}, {28, 9}, {-26, 9}, fg);
            q({-26, 9}, {28, 9}, {25, 20}, {-24, 20}, fg);
            l({-22, 10}, {24, 10}, 2, bg);
            q({-16, 3}, {17, 3}, {20, 7}, {-18, 7}, bg);
            dot(x, y - 8, 17, bg);
            dot(x, y - 8, 15, fg);
            dot(x, y - 8, 12, hi);
            arc(x, y - 8, 113, 313, 10, 2, fg);
            star(0, -8, 7.5f, fg);
            l({-12, 15}, {12, 15}, 2, hi);
        } else if (id == 1) {
            // A stack of banknotes with a three-colour guilloche centre.
            for (int n = 2; n >= 0; --n) {
                float h = n * 4;
                q({-27, -9 + h}, {24, -23 + h}, {29, 6 + h}, {-22, 20 + h}, fg);
                q({-24, -7 + h}, {22, -19 + h}, {26, 4 + h}, {-20, 16 + h}, bg);
            }
            q({-21, -5}, {20, -16}, {23, 2}, {-18, 13}, hi);
            dot(x + 1, y - 2, 10, fg);
            dot(x + 1, y - 2, 7, bg);
            star(1, -2, 6, fg);
            dot(x + 16, y - 6, 3, fg);
            dot(x - 14, y + 2, 3, fg);
        } else if (id == 2) {
            for (float side : {-1.f, 1.f})
                for (float a : {0.f, 6.f, 12.f})
                    q({side * 9, -11 + a}, {side * (31 - a * .65f), -11 + a},
                      {side * (27 - a * .65f), -7 + a}, {side * 8, -7 + a}, fg);
            q({-15, -16}, {15, -16}, {12, 12}, {-12, 12}, fg);
            q({-12, 12}, {12, 12}, {0, 23}, {0, 23}, fg);
            q({-12, -13}, {12, -13}, {9, 10}, {-9, 10}, hi);
            q({-9, 10}, {9, 10}, {0, 19}, {0, 19}, hi);
            star(0, -2, 11, fg);
        } else if (id == 3) {
            // Cargo sling. The two straps run over all three faces.
            q({-23, -14}, {4, -21}, {23, -12}, {-4, -4}, fg);
            q({-23, -11}, {-5, -1}, {-5, 22}, {-23, 12}, fg);
            q({-2, -1}, {23, -9}, {23, 14}, {-2, 22}, fg);
            for (float dx : {0.f, 13.f}) {
                float k = -dx * .31f;
                l({4 + dx, -3 + k}, {4 + dx, 19 + k}, 3, hi);
                l({3 + dx, -6 + k}, {-14 + dx, -15 + k}, 3, hi);
            }
            l({-19, -5}, {-9, 13}, 3, bg);
            l({-19, 10}, {-9, 0}, 3, bg);
        } else if (id == 4) {
            // Crew headset with hinged ear cups and a boom.
            arc(x, y, 162, 375, 23, 6, fg);
            arc(x, y, 197, 344, 20, 2, hi);
            for (float s : {-1.f, 1.f}) {
                float a = x + s * 18;
                plate(a - 8, y - 5, 16, 21, 5, fg);
                plate(a - 5, y - 3, 10, 16, 3, hi);
                l({s * 18, 1}, {s * 18, 9}, 2, fg);
            }
            l({-18, 13}, {-6, 21}, 3, fg);
            l({-8, 21}, {4, 21}, 5, fg);
            star(0, -4, 9, fg);
        } else if (id == 3 + bko::First) {
            // Punched ticket with a priority star.
            q({-27, -9}, {20, -24}, {28, 7}, {-18, 23}, fg);
            q({-24, -7}, {18, -20}, {25, 5}, {-16, 19}, hi);
            dot(x - 22, y + 7, 5, bg);
            dot(x + 24, y - 8, 5, bg);
            for (int i = 0; i < 5; i++)
                l({5.f + i * 1.6f, -15.f + i * 5.5f}, {6.f + i * 1.6f, -12.f + i * 5.5f}, 2, fg);
            star(-5, 1, 13, fg);
        } else if (id == 3 + bko::Stash) {
            for (vec2 p : {vec2(-13, 9), vec2(13, 9), vec2(0, -13)}) {
                float a = x + p.x, b = y + p.y;
                plate(a - 12, b - 11, 24, 22, 6, fg);
                arc(a, b, 40, 205, 9, 3, hi);
                dot(a, b, 5, bg);
            }
        } else if (id == 3 + bko::Plating) {
            for (float side : {-1.f, 1.f}) {
                q({0, -25}, {side * 22, -18}, {side * 17, 10}, {0, 25}, fg);
                q({0, -19}, {side * 16, -14}, {side * 12, 8}, {0, 18}, side < 0 ? hi : bg);
            }
            l({0, -18}, {0, 19}, 3, fg);
        } else if (id == 3 + bko::Magnet) {
            arc(x, y + 3, 0, 180, 22, 12, hi);
            for (float side : {-1.f, 1.f}) {
                float a = x + side * 16;
                u.rect(a - 6, y - 10, 12, 14, hi);
                u.rect(a - 6, y - 21, 12, 9, fg);
            }
            star(0, -10, 9, fg);
        } else if (id == 3 + bko::Relay) {
            for (float start : {-55.f, 125.f}) {
                arc(x, y, start, start + 110, 26, 4, fg);
                arc(x, y, start + 11, start + 99, 18, 3, fg);
            }
            q({2, -22}, {11, -22}, {0, 0}, {-11, 4}, hi);
            q({-2, -1}, {11, -4}, {-8, 24}, {-4, 3}, hi);
        } else if (id == 3 + bko::Medic) {
            plate(x - 11, y - 22, 22, 12, 4, fg);
            u.rect(x - 7, y - 18, 14, 6, bg);
            plate(x - 25, y - 14, 50, 34, 6, fg);
            u.rect(x - 4, y - 9, 8, 24, bg);
            u.rect(x - 12, y - 1, 24, 8, bg);
        } else if (id == 3 + bko::Depot) {
            arc(x, y - 3, 180, 360, 23, 23, fg);
            for (float dx : {-21.f, -7.f, 7.f, 21.f})
                l({dx, -4}, {dx * .5f, 8}, 2, fg);
            plate(x - 14, y + 7, 28, 17, 3, hi);
            u.rect(x - 3, y + 7, 6, 17, fg);
        }
    }
    void choice(int i, int installed) {
        Hit b = menu(i);
        bool hot = over(b);
        unsigned bg = hot ? accent : paper, fg = hot ? onAccent : ink;
        u.rect(b.x, b.y, b.w, b.h, ink);
        u.rect(b.x + 2, b.y + 2, b.w - 4, b.h - 4, bg);
        u.quad({b.x, b.y}, {b.x + 90, b.y}, {b.x + 68, b.y + b.h}, {b.x, b.y + b.h}, ink);
        badge(b.x + 40, b.y + 37, i, paper, ink, glow);
        const char *names[] = {"DEPOSIT", "PLIK WITHDRAWAL", "PERMANENT UPGRADES"};
        if (i == 2) {
            u.text(b.x + 98, b.y + 35, names[i], 32, fg, true, -.015f);
            u.text(b.x + 98, b.y + 58, std::to_string(installed) + " / " + std::to_string(total) +
                       " installed", 17, fg);
        } else
            u.text(b.x + 98, b.y + 49, names[i], 36, fg, true, -.015f);
        mid(b.x + b.w - 39, b.y + 43, i == 0 ? "[D]" : i == 1 ? "[W]" : "[U]", 19, fg);
    }
};
} // namespace

void drawPhone(Console &c, float offset, bool raised, int balance, int code, Uint32 age) {
    auto &u = c.u;
    size_t base = u.rows.size();
    auto black = c.ink, white = c.paper, dark = c.shadow;
    // Raised wrist, radial gusset and stitched flight suit cuff.
    u.quad({947, 559}, {1174, 512}, {1278, 784}, {1007, 829}, black);
    u.quad({991, 746}, {1212, 671}, {1300, 857}, {1048, 930}, black);
    u.quad({980, 610}, {1172, 525}, {1218, 701}, {1025, 753}, dark);
    c.dots(1041, 662, 28, 12, black);
    u.quad({1000, 744}, {1220, 666}, {1254, 749}, {1034, 835}, black);
    u.quad({1008, 752}, {1226, 676}, {1243, 731}, {1026, 808}, dark);
    c.line(1017, 790, 1236, 714, 7, c.glow);
    for (int i = 0; i < 17; i++) {
        float x = 1022 + 12 * i, y = 761 - 4.2f * i;
        c.line(x, y, x + 6, y - 2, 2, white);
    }
    u.quad({1080, 741}, {1122, 726}, {1143, 793}, {1102, 808}, black);
    u.quad({1088, 744}, {1117, 734}, {1133, 787}, {1105, 797}, c.glow);
    u.quad({1095, 748}, {1113, 742}, {1120, 767}, {1103, 772}, black);
    // Protective rubber bumpers, engraved side keys and the glass bevel.
    c.plate(906, 228, 20, 88, 5, black);
    for (float y : {233.f, 272.f})
        c.plate(908, y, 9, 33, 3, dark);
    c.plate(1193, 227, 16, 67, 6, black);
    c.plate(1200, 233, 6, 54, 2, dark);
    c.plate(911, 94, 296, 580, 29, black);
    c.plate(917, 96, 284, 570, 24, dark);
    c.plate(918, 97, 278, 561, 23, c.accent);
    c.plate(923, 104, 271, 550, 19, black);
    c.plate(930, 114, 257, 526, 12, white);
    c.plate(1005, 108, 113, 24, 7, black);
    c.dot(1102, 121, 5, dark);
    c.dot(1101, 120, 2, white);
    for (int j = 0; j < 12; j++)
        c.dot(1020 + j * 6, 121, 1.8f, dark);
    for (int i = 0; i < 4; i++)
        u.rect(955 + i * 6, 133 - i * 3, 4, 4 + i * 3, black);
    c.plate(1136, 124, 28, 13, 3, black);
    u.rect(1139, 127, 18, 7, white);
    u.rect(1164, 127, 3, 7, black);
    c.logo(981, 179, 17, black, c.accent);
    u.text(1022, 196, "BKO", 46, black, true, -.05f);
    u.text(1100, 190, "MOBILE", 16, black);
    u.rect(946, 216, 226, 2, black);
    if (!raised) {
        c.plate(945, 234, 228, 63, 5, black);
        c.mid(1059, 271, "[P]  TAKE OUT PHONE", 17, white);
    } else {
        c.mid(1059, 248, "ACCOUNT", 16, black);
        c.amount(1059, 286, balance, 28, black);
        c.plate(939, 307, 240, 233, 10, black);
        u.text(1011, 364, "PLIK", 55, white, true, -.04f);
        for (float x : {960.f, 1119.f})
            for (int i = 0; i < 3; i++) {
                float a = x + 11 * i;
                u.quad({a, 356}, {a + 6, 356}, {a + 15, 333}, {a + 9, 333}, c.glow);
            }
        bool show = code && age < lifetime;
        std::string number = show ? std::to_string(code) : "------";
        number.insert(3, " ");
        c.mid(1059, 420, number, 46, white);
        if (show) {
            unsigned left = (lifetime - age + 999) / 1000;
            c.arc(1031, 455, 0, 360, 13, 4, c.shadow);
            c.arc(1031, 455, -90, -90 + 360.f * left / 120.f, 13, 4, c.glow);
            c.mid(1075, 462, std::to_string(left / 60) + ":" + std::to_string(left % 60 + 100).substr(1), 19,
                  white);
        } else
            c.mid(1059, 462, code ? "EXPIRED" : "CODE USED", 16, white);
        u.rect(985, 482, 173, 2, dark);
        c.mid(1071, 516, "TAP FOR NEW CODE", 16, c.glow);
        c.mid(1076, 586, "[P]  PUT AWAY", 18, black);
    }
    c.plate(1018, 623, 84, 5, 2.5f, black);
    // Each knuckle rolls around the side wall. Short dash stitches and
    // scalloped seams follow the direction of the finger, away from the PIN.
    for (int j = 0; j < 3; j++) {
        float x = 1176 - j * 4.f, y = 394 + j * 66.f;
        size_t first = u.rows.size();
        c.box(x, y, 74, 72, 29, black);
        c.box(x + 6, y + 6, 59, 57, 24, dark);
        c.box(x + 9, y + 8, 48, 38, 18, black);
        c.dots(x + 15, y + 31, 8, 4, black, 4.5f);
        c.arc(x + 31, y + 31, 188, 292, 22, 3, c.glow);
        for (int i = 0; i < 4; i++) {
            float a = x + 16 + 10 * i;
            c.line(a, y + 51, a + 5, y + 51, 2, white);
        }
        for (size_t k = first; k < u.rows.size(); k++) {
            auto &v = u.rows[k].xy;
            v.y -= (v.x - x) * (.22f - .062f * j);
        }
    }
    u.quad({931, 542}, {969, 531}, {1023, 682}, {974, 741}, black);
    u.quad({939, 537}, {960, 535}, {1007, 680}, {978, 706}, dark);
    size_t thumb = u.rows.size();
    c.box(911, 445, 65, 161, 29, black);
    c.box(917, 452, 52, 136, 24, dark);
    c.box(919, 455, 47, 51, 20, black);
    c.arc(944, 480, 193, 288, 23, 4, c.glow);
    c.dots(924, 489, 8, 6, black);
    c.line(918, 527, 968, 523, 6, black);
    c.line(918, 532, 968, 528, 2, c.glow);
    c.line(921, 546, 965, 543, 5, black);
    for (int i = 0; i < 5; i++) {
        float y = 552 + i * 8;
        c.line(931, y, 931, y + 4, 2, white);
    }
    for (size_t i = thumb; i < u.rows.size(); i++) {
        auto &v = u.rows[i].xy;
        v.x += (v.y - 458) * .146f;
    }
    for (size_t i = base; i < u.rows.size(); i++) {
        auto &v = u.rows[i].xy;
        float a = (v.y - 374) * .021f;
        v.y += offset + (v.x - 1059) * .021f;
        v.x -= a;
    }
}

void ATM::draw(HUD &u, Game &g, Renderer &r) {
    if (!open)
        return;
    u.hot = None;
    u.rows.clear();
    Layout layout(u.width);
    Console c(u, r.theme(), layout);
    u.rect(0, 0, u.width, 810, c.ink, .74f);
    size_t base = u.rows.size();
    c.shell(*this);
    c.keyboard(SDL_GetTicks() - strike < 135 ? pressed : -1);
    auto ink = c.ink;
    auto title = [&](const std::string &text) { u.text(86, 222, text, 44, ink, true); };
    auto info = [&](const std::string &text) { c.mid(335, 491, message.empty() ? text : message, 17, ink); };
    int left = bko::limit - g.run.withdrawn;
    if (page == Home) {
        c.mid(204, 208, "ACCOUNT", 17, ink);
        c.mid(468, 208, "RUN WALLET", 17, ink);
        c.amount(204, 256, account->balance, 35, ink);
        c.mid(468, 238, g.run.balance(), 20, ink);
        c.mid(468, 264, bko::pln(g.run.walletPLN()), 18, ink);
        u.rect(333, 190, 2, 79, ink);
        u.rect(86, 280, 498, 2, ink);
        int installed = 0;
        for (int i = 0; i < total; ++i)
            installed += account->has(i);
        for (int i = 0; i < 3; i++)
            c.choice(i, installed);
        c.mid(335, 592, "Withdrawals left this run   " + bko::pln(left) + " / " + bko::pln(bko::limit), 16,
              ink);
    } else if (page == CashOut || page == CashIn) {
        bool deposit = page == CashIn;
        title(deposit ? "DEPOSIT" : "PLIK WITHDRAWAL");
        u.text(86, 255,
               deposit ? "Wallet   " + g.run.balance() + "   /   " + bko::pln(g.run.walletPLN())
                       : "Account   " + bko::pln(account->balance),
               18, ink);
        c.plate(86, 279, 498, 91, 5, ink);
        c.mid(335, 342, (input.empty() ? "0.00" : input) + " zł", 46, c.paper);
        for (int i = 0; i < 3; i++)
            c.button(quick(i), i == 0 ? "5 zł" : i == 1 ? "10 zł" : "MAX");
        info(u.console.practice ? "Practice only. Funds reset when you exit."
             : deposit ? "Deposits carry over to future runs." : "Limit left this run   " + bko::pln(left));
        c.button(confirm, deposit ? "DEPOSIT   [ENTER]" : "CONTINUE   [ENTER]", true);
    } else if (page == Pin) {
        title("ENTER PLIK CODE");
        u.text(86, 255, "Withdraw   " + bko::pln(amount), 20, ink);
        for (int i = 0; i < 6; i++) {
            float x = 86 + i * 82.f + (i > 2 ? 14 : 0);
            c.plate(x, 279, 74, 89, 10, ink);
            if (i < int(input.size()))
                c.mid(x + 37, 341, input.substr(i, 1), 50, c.paper);
            else
                u.rect(x + 19, 341, 36, 5, i == int(input.size()) ? c.glow : c.shadow);
        }
        c.button(phoneKey, raised ? (valid() ? "PUT AWAY PHONE   [P]" : "NEW CODE") : "TAKE OUT PHONE   [P]");
        info(valid() ? "Type the six digits from your phone." : "Use your phone to get a new code.");
        c.button(confirm, "WITHDRAW   " + bko::pln(amount) + "   [ENTER]", true);
    } else if (page == Upgrades) {
        title("PERMANENT UPGRADES");
        u.text(86, 244, "Account   " + bko::pln(account->balance), 17, ink);
        int sheet = selected / perPage;
        for (int row = 0; row < perPage; ++row) {
            Hit b = perk(row);
            int i = sheet * perPage + row;
            const auto &p = bko::perks[i];
            unsigned bg = c.over(b) ? c.accent : c.paper, fg = c.over(b) ? c.onAccent : ink;
            u.rect(b.x, b.y, b.w, b.h, ink);
            u.rect(b.x + 79, b.y + 2, b.w - 81, b.h - 4, bg);
            c.badge(b.x + 39, b.y + b.h * .5f, 3 + i, c.paper, ink, c.glow);
            u.text(177, b.y + 35, "[" + std::to_string(i + 1) + "]", 17, fg);
            u.text(218, b.y + 38, p.title, 32, fg, true, -.015f);
            u.text(177, b.y + 67, p.desc, 17, fg);
            c.mid(518, b.y + 35, account->has(i) ? "OWNED" : bko::pln(p.price), 18, fg);
        }
        c.button(previous, "<  PREV");
        c.button(following, "NEXT  >");
        c.mid(335, 583, std::to_string(sheet + 1) + " / " + std::to_string(total / perPage), 20, ink);
    } else if (page == Review) {
        const auto &perk = bko::perks[selected];
        title("PERMANENT UPGRADE");
        u.text(86, 288, perk.title, 34, ink);
        u.text(86, 326, perk.desc, 22, ink);
        u.rect(86, 350, 498, 2, ink);
        u.text(86, 390, "Account    " + bko::pln(account->balance), 23, ink);
        u.text(86, 429, "Price      " + bko::pln(perk.price), 23, ink);
        info(account->has(selected) ? "Already unlocked."
             : u.console.practice ? "Practice only. Upgrades reset when you exit." : "Available on this and future runs.");
        c.button(confirm, account->has(selected) ? "OWNED" : "UNLOCK   [ENTER]", true);
    } else {
        if (last == bko::Withdraw)
            c.dispense();
        c.logo(334, 243, 54, ink, ink);
        c.dot(334, 243, 43, ink);
        c.line(308, 243, 328, 262, 8, c.glow);
        c.line(323, 262, 359, 222, 8, c.glow);
        c.mid(334, 338,
              last == bko::Deposit ? "DEPOSIT COMPLETE"
              : last == bko::Buy   ? "UPGRADE UNLOCKED"
                                   : "WITHDRAWAL COMPLETE",
              24, ink);
        c.mid(334, 389, last == bko::Buy ? bko::perks[selected].title : bko::pln(amount), 35, ink);
        for (int i = 0; i < 31; i++)
            u.rect(88 + i * 16, 415, 8, 2, c.shadow);
        c.mid(334, 451, "Account   " + bko::pln(account->balance), 18, ink);
        c.mid(334, 485, "Wallet    " + g.run.balance(), 18, ink);
        c.button(confirm, "DONE   [ENTER]", true);
    }
    drawPhone(c, phoneY(), raised, account->balance, code, SDL_GetTicks() - issued);
    for (size_t i = base; i < u.rows.size(); i++)
        u.rows[i].xy = u.rows[i].xy * layout.s + vec2(layout.x, layout.y);
}
