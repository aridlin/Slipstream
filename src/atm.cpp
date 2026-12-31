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
Hit perk(int i) {
    return {86, 266.f + i * 110, 498, 98};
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
        message = "Transfer failed. No funds moved.";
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
    } else if (page == Upgrades && k >= SDLK_1 && k <= SDLK_3) {
        selected = k - SDLK_1;
        change(Review);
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
    if (page == Home || page == Upgrades) {
        for (int i = 0; i < 3; i++)
            if (hit(page == Home ? menu(i) : perk(i))) {
                tap(SDLK_1 + i);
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
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        if (h > 0)
            pointer(810.f * w / h, 810.f * e.button.x / h, 810.f * e.button.y / h, g, commit);
    }
}

namespace {
// Geometry is drawn in terminal space, then transformed as a single unit.
// Rounded glass, bevels, rivets and the phone use the same circular arcs.
struct Console {
    HUD &u;
    vec2 pointer;
    unsigned ink, paper, accent, onAccent, glow, metal, shadow, deep;
    Console(HUD &ui, const Theme &t, const Layout &layout)
        : u(ui), pointer(layout.local(ui.mouseX, ui.mouseY)), ink(t.ink), paper(t.paper), accent(t.accent),
          onAccent(accentText(t)), glow(legibleAccent(t)) {
        auto mix = [&](float k) {
            vec3 c = glm::mix(channels(ink), channels(paper), k);
            return unsigned(c.x) << 16 | unsigned(c.y) << 8 | unsigned(c.z);
        };
        metal = mix(.72f);
        shadow = mix(.43f);
        deep = mix(.13f);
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
    void logo(float x, float y, float radius, unsigned c, unsigned coin) {
        arc(x, y, 195, 345, radius, radius * .14f, c);
        arc(x, y, 0, 180, radius, radius * .21f, c);
        arc(x, y, 0, 180, radius * .64f, radius * .18f, c);
        dot(x, y - radius * .23f, radius * .30f, coin);
    }
    void screw(float x, float y) {
        dot(x, y + 1, 7, paper);
        dot(x, y, 7, ink);
        dot(x, y, 5, shadow);
        line(x - 3, y + 3, x + 3, y - 3, 2, ink);
    }
    void shell(const ATM &a) {
        box(21, 51, 868, 830, 51, ink);
        box(9, 39, 868, 830, 51, ink);
        box(14, 44, 858, 830, 46, shadow);
        box(17, 45, 846, 830, 43, paper);
        box(25, 57, 833, 825, 38, metal);
        box(30, 60, 823, 86, 26, ink);
        logo(90, 104, 32, paper, glow);
        u.text(137, 127, "BKO", 67, paper, true, -.04f);
        u.text(258, 113, "BANK OLSKI", 29, paper);
        for (int i = 0; i < 5; i++)
            u.quad({477.f + i * 26, 77}, {494.f + i * 26, 77}, {470.f + i * 26, 130}, {453.f + i * 26, 130},
                   i < 3 ? deep : glow);
        box(backKey.x, backKey.y - 3, backKey.w, backKey.h, 12, over(backKey) ? glow : paper);
        mid(750, 111, a.page == ATM::Home ? "EXIT  [ESC]" : "BACK  [ESC]", 18, ink);
        box(42, 160, 579, 488, 24, paper);
        box(42, 156, 579, 487, 24, shadow);
        box(47, 160, 569, 478, 21, ink);
        box(57, 169, 549, 458, 14, paper);
        box(633, 164, 218, 483, 22, paper);
        box(633, 161, 218, 483, 22, ink);
        box(636, 165, 212, 474, 20, deep);
        for (int x : {659, 825})
            screw(x, 191);
        mid(742, 201, "KEYPAD", 19, paper);
        for (int j = 0; j < 20; j++)
            box(651 + j * 9.4f, 218, 6, 9, 3, j < 3 ? glow : shadow);
        // Bill slot and status lights below the glass.
        box(42, 669, 579, 126, 24, paper);
        box(42, 665, 579, 126, 24, shadow);
        box(48, 672, 567, 110, 19, ink);
        box(69, 695, 519, 32, 12, deep);
        box(76, 699, 506, 17, 7, 0x060607);
        for (float x : {85.f, 545.f}) {
            box(x, 684, 30, 6, 3, glow);
            u.quad({x, 744}, {x + 15, 732}, {x + 30, 744}, {x + 15, 738}, glow);
        }
        mid(332, 761, "CASH IN  /  CASH OUT", 17, paper);
        for (int i = 0; i < 7; i++)
            box(659, 697 + i * 10, 167, 5, 2.5f, deep);
        for (float x : {644.f, 838.f}) {
            screw(x, 680);
            screw(x, 781);
        }
    }
    void keyboard(int pressed) {
        for (int i = 0; i < 12; i++) {
            Hit b = pad(i);
            bool down = i == pressed;
            unsigned color = over(b) ? glow : paper;
            box(b.x, b.y + 5, b.w, b.h, 11, ink);
            box(b.x, b.y + 2, b.w, b.h, 11, shadow);
            float top = b.y + (down ? 7 : 0);
            box(b.x, top, b.w, b.h - 6, 11, color);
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
        box(648, 556, 190, 64, 13, ink);
        box(648, 551, 190, 64, 13, shadow);
        box(648, 548, 190, 60, 13, over(enterKey) ? paper : accent);
        mid(742, 586, "ENTER", 24, over(enterKey) ? ink : onAccent);
    }
    void button(Hit b, const std::string &text, bool primary = false, float size = 19) {
        bool hot = over(b);
        box(b.x, b.y, b.w, b.h, 12, ink);
        box(b.x + 2, b.y + 2, b.w - 4, b.h - 4, 10, hot ? ink : primary ? accent : paper);
        mid(b.x + b.w * .5f, b.y + b.h * .5f + size * .35f, text, size,
            hot       ? paper
            : primary ? onAccent
                      : ink);
    }
    void choice(int i) {
        Hit b = menu(i);
        float x = b.x + 43, y = b.y + 37;
        unsigned bg = over(b) ? accent : ink, fg = over(b) ? onAccent : paper;
        box(b.x, b.y, b.w, b.h, 11, bg);
        const char *names[] = {"DEPOSIT", "PLIK WITHDRAWAL", "PERMANENT UPGRADES"};
        u.text(x + 45, y + 8, names[i], 23, fg);
        mid(b.x + b.w - 43, y + 7, i == 0 ? "[D]" : i == 1 ? "[W]" : "[U]", 19, fg);
        float d = i == 0 ? 1 : -1;
        if (i < 2) {
            line(x, y - 19 * d, x, y + 7 * d, 4, fg);
            line(x - 10, y - 2 * d, x + 1, y + 9 * d, 4, fg);
            line(x - 1, y + 9 * d, x + 10, y - 2 * d, 4, fg);
            line(x - 16, y + 17 * d, x + 16, y + 17 * d, 4, fg);
            for (float s : {-1.f, 1.f})
                line(x + s * 15, y + 10 * d, x + s * 15, y + 19 * d, 4, fg);
        } else {
            for (float q : {-11.f, 1.f, 13.f})
                u.quad({x - 17, y + q}, {x, y + q - 9}, {x + 17, y + q}, {x, y + q - 3}, fg);
        }
    }
};
} // namespace

void drawPhone(Console &c, float offset, bool raised, int balance, int code, Uint32 age) {
    auto &u = c.u;
    size_t base = u.rows.size();
    auto black = c.ink, white = c.paper, metal = c.metal;
    // Palm and tapered glove with a stitched cuff behind the handset.
    u.quad({947, 559}, {1174, 512}, {1278, 784}, {1007, 829}, black);
    u.quad({991, 746}, {1212, 671}, {1300, 857}, {1048, 930}, black);
    u.quad({1004, 772}, {1223, 694}, {1242, 731}, {1020, 805}, c.deep);
    c.line(1017, 790, 1228, 714, 7, c.glow);
    c.box(909, 225, 17, 88, 7, black);
    c.box(1193, 227, 15, 67, 6, black);
    c.box(914, 102, 291, 571, 42, black);
    c.box(915, 96, 286, 565, 40, metal);
    c.box(919, 99, 281, 562, 40, black);
    c.box(928, 111, 263, 537, 31, white);
    c.box(1019, 116, 82, 16, 8, black);
    c.dot(1089, 124, 5, c.shadow);
    // Signal bars and a battery outline.
    for (int i = 0; i < 4; i++)
        u.rect(955 + i * 6, 133 - i * 3, 4, 4 + i * 3, black);
    c.box(1136, 124, 28, 13, 3, black);
    u.rect(1139, 127, 18, 7, white);
    u.rect(1164, 127, 3, 7, black);
    c.logo(981, 182, 21, black, c.accent);
    u.text(1015, 196, "BKO", 42, black, true, -.05f);
    u.text(1095, 191, "MOBILE", 16, black);
    u.rect(946, 216, 226, 2, black);
    if (!raised) {
        c.box(946, 238, 226, 58, 14, black);
        c.mid(1059, 273, "[P]  TAKE OUT PHONE", 17, white);
        c.mid(1059, 340, "PLIK", 36, black);
    } else {
        c.mid(1059, 251, "ACCOUNT", 16, black);
        c.amount(1059, 287, balance, 28, black);
        c.box(940, 308, 239, 231, 20, black);
        c.dot(1009, 338, 5, c.glow);
        u.text(1017, 365, "PLIK", 45, white, true, -.05f);
        bool show = code && age < lifetime;
        std::string number = show ? std::to_string(code) : "------";
        number.insert(3, " ");
        c.mid(1059, 424, number, 44, white);
        if (show) {
            unsigned left = (lifetime - age + 999) / 1000;
            c.arc(1031, 460, 0, 360, 12, 3, c.shadow);
            c.arc(1031, 460, -90, -90 + 360.f * left / 120.f, 12, 3, c.glow);
            c.mid(1075, 466, std::to_string(left / 60) + ":" + std::to_string(left % 60 + 100).substr(1), 19,
                  white);
        } else
            c.mid(1059, 466, code ? "EXPIRED" : "CODE USED", 16, white);
        c.mid(1066, 509, "TAP FOR NEW CODE", 16, c.glow);
        c.mid(1078, 585, "[P]  PUT AWAY", 18, black);
    }
    c.box(1018, 631, 84, 5, 2.5f, black);
    // Exposed knuckle seams and thumb wrap around the phone perimeter.
    for (int j = 0; j < 3; j++) {
        float y = 407 + j * 62.f;
        c.box(1179 - j * 3, y, 66, 67, 28, black);
        c.box(1186 - j * 3, y + 7, 53, 52, 22, c.deep);
        c.arc(1214 - j * 3, y + 32, 143, 267, 20, 3, c.shadow);
    }
    u.quad({943, 469}, {983, 539}, {1017, 714}, {971, 734}, black);
    c.box(919, 457, 66, 162, 32, black);
    c.box(925, 465, 52, 119, 26, c.deep);
    c.arc(953, 495, 180, 298, 23, 3, c.shadow);
    c.line(928, 527, 977, 510, 6, black);
    c.line(929, 533, 979, 516, 3, c.shadow);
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
    u.rect(0, 0, u.width, 810, 0x070709, .71f);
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
        u.rect(333, 190, 2, 79, c.metal);
        for (int i = 0; i < 3; i++)
            c.choice(i);
        c.mid(335, 592, "Withdrawals left this run   " + bko::pln(left) + " / " + bko::pln(bko::limit), 16,
              ink);
    } else if (page == CashOut || page == CashIn) {
        bool deposit = page == CashIn;
        title(deposit ? "DEPOSIT" : "PLIK WITHDRAWAL");
        u.text(86, 255,
               deposit ? "Wallet   " + g.run.balance() + "   /   " + bko::pln(g.run.walletPLN())
                       : "Account   " + bko::pln(account->balance),
               18, ink);
        c.box(86, 279, 498, 91, 11, ink);
        c.mid(335, 342, (input.empty() ? "0.00" : input) + " zł", 46, c.paper);
        for (int i = 0; i < 3; i++)
            c.button(quick(i), i == 0 ? "5 zł" : i == 1 ? "10 zł" : "MAX");
        info(deposit ? "Deposits carry over to future runs." : "Limit left this run   " + bko::pln(left));
        c.button(confirm, deposit ? "DEPOSIT   [ENTER]" : "CONTINUE   [ENTER]", true);
    } else if (page == Pin) {
        title("ENTER PLIK CODE");
        u.text(86, 255, "Withdraw   " + bko::pln(amount), 20, ink);
        for (int i = 0; i < 6; i++) {
            float x = 86 + i * 82.f + (i > 2 ? 14 : 0);
            c.box(x, 279, 74, 89, 10, ink);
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
        u.text(86, 249, "Account   " + bko::pln(account->balance), 17, ink);
        for (int i = 0; i < 3; i++) {
            Hit b = perk(i);
            const auto &p = bko::perks[i];
            unsigned bg = c.over(b) ? c.accent : ink, fg = c.over(b) ? c.onAccent : c.paper;
            c.box(b.x, b.y, b.w, b.h, 11, bg);
            u.text(104, b.y + 38, "[" + std::to_string(i + 1) + "]  " + p.title, 21, fg);
            u.text(104, b.y + 74, p.desc, 17, fg);
            c.mid(510, b.y + 38, account->has(i) ? "OWNED" : bko::pln(p.price), 19, fg);
        }
    } else if (page == Review) {
        const auto &perk = bko::perks[selected];
        title("PERMANENT UPGRADE");
        u.text(86, 288, perk.title, 34, ink);
        u.text(86, 326, perk.desc, 22, ink);
        u.rect(86, 350, 498, 2, c.metal);
        u.text(86, 390, "Account    " + bko::pln(account->balance), 23, ink);
        u.text(86, 429, "Price      " + bko::pln(perk.price), 23, ink);
        info(account->has(selected) ? "Already unlocked." : "Available on this and future runs.");
        c.button(confirm, account->has(selected) ? "OWNED" : "UNLOCK   [ENTER]", true);
    } else {
        c.dot(334, 243, 50, ink);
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
