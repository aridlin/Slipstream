#pragma once
#include "bank.hpp"
#include <SDL.h>
#include <functional>
#include <string>

struct Game;
struct Renderer;
struct HUD;

// All amounts are grosz. The UI only requests a transaction. The saved
// account and run, including the per-run limit, belong to the game.
struct ATM {
    using Transaction = std::function<bool(bko::Action, int)>;
    enum Page { Home, CashIn, CashOut, Pin, Upgrades, Review, Receipt } page = Home;
    bool open = false, raised = false;
    int code = 0;
    void begin(const bko::Bank &bank);
    void close();
    void draw(HUD &, Game &, Renderer &);
    void event(const SDL_Event &, SDL_Window *, Game &, const Transaction &);
    void key(SDL_Keycode, Game &, const Transaction &);

  private:
    const bko::Bank *account = nullptr;
    int amount = 0, selected = 0;
    bko::Action last = bko::Deposit;
    std::string input, message;
    Uint32 issued = 0, motion = 0, strike = 0;
    float start = 0;
    int pressed = -1;
    int available(const Game &) const;
    void change(Page next);
    float phoneY() const;
    bool valid() const;
    void issue();
    void submit(Game &, const Transaction &);
    void pointer(float width, float x, float y, Game &, const Transaction &);
};
