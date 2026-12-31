#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
#include <random>
#include "bank.hpp"

// Every crossing helps rebuild a beacon for the next pilot.
// Only completed deliveries enter the permanent log.
constexpr int stages = 6, beaconParts = 24;
struct Logbook {
    int parts = 0, convoys = 0, bestStage = 0;
};
enum Upgrade {
    Scatter = 0,
    Rail,
    JumpJets,
    Capacitor,
    LongReach,
    Sails,
    Overclock,
    Bloodhound,
    Shield,
    Rescue,
    Repair,
    Booster,
    Insulator,
    Count
};
struct Stock {
    const char *title;
    const char *desc;
    int price;
};
inline constexpr Stock stock[Count] = {{"Scattergun", "Close spread hits a whole swarm", 7},
                                       {"Rail lance", "Pierces a line of targets", 9},
                                       {"Kick jets", "Tap SPACE for a second jump", 8},
                                       {"Quick charge", "EMP recovers twice as fast", 5},
                                       {"Grapnel", "Double your boarding range", 4},
                                       {"Silk wings", "Descend 30% slower while gliding", 5},
                                       {"Overclock", "Fire 40% faster", 7},
                                       {"Flux magnet", "One extra scrap per recovery", 4},
                                       {"Armour plate", "Gain a heart and raise the cap", 6},
                                       {"Rescue line", "Recover from one fatal fall", 9},
                                       {"Field kit", "Restore two missing hearts", 3},
                                       {"Slip drive", "Start each stage with a spare burst", 5},
                                       {"Arc mesh", "A burst can deflect an impact", 7}};
inline const char *gunName(int w) {
    return w == 2 ? "SCATTER" : w == 3 ? "RAIL" : "RIVETER";
}
inline const char *stageName(int n) {
    constexpr const char *names[] = {"DAWN POST",   "THE NARROWS", "HORNET PASS",
                                     "BLACK KITES", "FIREBREAK",   "LAST LIGHT"};
    return names[std::clamp(n - 1, 0, 5)];
}
struct Run {
    uint32_t root = 0;
    Logbook book{};
    int stage = 1, scrap = 0, earned = 0, deposited = 0, hearts = 3, capacity = 3, gun = 1, kills = 0,
        rides = 0;
    int lives = 2;
    // Contracts earn whole dollars. BKO moves exact grosz in and out of the
    // wallet. The remainder is always smaller than the value of one dollar.
    int cash = 0, drones = 0, initialDrones = 0, completed = 0, initialRides = 0;
    int change = 0, withdrawn = 0, perks = 0;
    int walletPLN() const { return cash * bank::groszPerDollar + change; }
    void setWalletPLN(int amount) {
        cash = amount / bank::groszPerDollar;
        change = amount % bank::groszPerDollar;
    }
    bool canPay(int price) const { return price >= 0 && cash >= price; }
    std::string balance() const { return bank::price(root, cash, change); }
    int rerollLimit() const { return perks & (1 << bko::Shipments) ? 3 : 2; }
    int rerollCost() const {
        if (reshuffles == 0 && (perks & (1 << bko::First)))
            return 0;
        return perks & (1 << bko::Crew) ? 1 : 2;
    }
    bool loaded = true;
    bool salvage(int n) {
        scrap += n;
        if (loaded || scrap < 3)
            return false;
        scrap -= 3;
        loaded = true;
        return true;
    }
    std::string money(int n) const { return bank::price(root, n); }
    enum Job { Express = 1, Mission = 2, Power = 4 };
    void newLeg() {
        completed = earned = 0;
        initialDrones = drones;
        initialRides = rides;
    }
    int bounty(Job id) const { return id == Express ? 7 : id == Power ? 5 : 3 + stage / 2; }
    void settle(Job id) {
        if (completed & id)
            return;
        completed |= id;
        earned += bounty(id);
        cash += bounty(id);
    }
    int objective() const { return stage == 1 ? 2 : stage == 2 ? 3 : stage == 5 ? 1 : stage == 6 ? 4 : 2; }
    int progress(int perfect) const {
        return stage < 3 ? perfect : stage == 5 ? rides - initialRides : drones - initialDrones;
    }
    const char *mission() const {
        return stage < 3 ? "Clean landings" : stage == 5 ? "Ride a drone" : "Down drones";
    }
    void checkContracts(int perfect) {
        if (progress(perfect) >= objective())
            settle(Mission);
    }
    int shields = 0;
    void supply(bool firstAid) {
        if (!firstAid)
            salvage(2);
        else if (hearts < capacity)
            hearts++;
        else
            shields++;
    }
    int reshuffles = 0, upgrades = 0, saves = 0;
    float clock = 0;
    std::array<int, 3> offers{};
    bool has(int a) const { return (upgrades & (1 << a)) != 0; }
    void begin(uint32_t s, Logbook b) {
        *this = Run{};
        root = s;
        book = b;
        if (book.parts >= 6)
            scrap = 2;
        if (book.parts >= 12)
            hearts = capacity = 4;
        if (book.parts >= beaconParts)
            saves = 1;
    }
    void restock() {
        std::mt19937 gen(root ^ (stage * 0x38cfe513u) ^ (reshuffles * 0xfba31217u));
        std::array<int, Count> pool{};
        int n = 0;
        for (int i = 0; i < Count; i++) {
            if ((i == Repair && hearts >= capacity) || (i == Rescue && saves) ||
                (i == Shield && capacity >= 6))
                continue;
            if ((i == Scatter && gun == 2) || (i == Rail && gun == 3) || (i > Rail && has(i)))
                continue;
            pool[n++] = i;
        }
        offers.fill(-1);
        for (int k = 0; k < 3 && n > 0; k++) {
            int i = gen() % n;
            if (k == 0 && stage <= 2 && gun == 1 && !reshuffles)
                i = stage == 1 ? 0 : 1;
            offers[k] = pool[i];
            pool[i] = pool[--n];
        }
    }
    int cost(int id) const { return stock[id].price + stage - 1; }
    bool buy(int slot) {
        if (slot == 3) {
            if (reshuffles >= rerollLimit() || !canPay(rerollCost()))
                return false;
            cash -= rerollCost();
            reshuffles++;
            restock();
            return true;
        }
        if (slot < 0 || slot >= 3 || offers[slot] < 0)
            return false;
        int id = offers[slot];
        if (!canPay(cost(id)))
            return false;
        cash -= cost(id);
        offers[slot] = -1;
        switch (id) {
        case Scatter:
            gun = 2;
            break;
        case Rail:
            gun = 3;
            break;
        case Rescue:
            saves++;
            break;
        case Shield:
            capacity++;
            hearts++;
            break;
        case Repair:
            hearts = std::min(capacity, hearts + 2);
            break;
        default:
            upgrades |= 1 << id;
        }
        return true;
    }
    void deliver(float seconds, float target, int perfect) {
        clock += seconds;
        int bonus = seconds <= target ? 6 : seconds <= target * 1.21f ? 4 : seconds <= target * 1.5f ? 2 : 0;
        checkContracts(perfect);
        if (seconds <= target * 1.5f)
            settle(Express);
        deposited = std::min(beaconParts - book.parts, 1 + bonus / 3 + (stage == stages ? 3 : 0));
        book.parts += deposited;
        book.bestStage = std::max(book.bestStage, stage);
        if (stage == stages)
            book.convoys++;
        reshuffles = 0;
        restock();
    }
    uint32_t nextSeed() const { return root + 0x9e3779b9u * uint32_t(stage - 1); }
};
