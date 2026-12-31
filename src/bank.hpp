#pragma once
#include "cash.hpp"
#include <array>

namespace bko {
constexpr int limit = 2500; // Per run, in grosz.
enum Action { Deposit, Withdraw, Buy };
enum PerkId { Shipments, Crew, First, Stash, Plating, Magnet, Relay, Medic, Depot };
struct Perk {
    const char *title, *desc;
    int price;
};
inline constexpr std::array<Perk, 9> perks{{{"Extra shipment", "One more reroll per shop", 4500},
                                            {"Crew rate", "Half-price rerolls", 7000},
                                            {"First pick", "First reroll free per shop", 10500},
                                            {"Scrap stash", "Start each run with +3 scrap", 3000},
                                            {"Hull plating", "Start each run with a shield", 8500},
                                            {"Magnetic glove", "Reach 25% farther for scrap", 6500},
                                            {"Pulse relay", "20% faster EMP cooldown", 9500},
                                            {"Beacon medic", "Heal 1 heart at each beacon", 11000},
                                            {"Supply depot", "+3 scrap at each beacon", 7500}}};
struct Bank {
    int balance = 0, upgrades = 0;
    bool has(int id) const { return id >= 0 && id < int(perks.size()) && (upgrades & (1 << id)); }
    bool valid() const { return balance >= 0 && upgrades >= 0 && upgrades < (1 << perks.size()); }
};
inline std::string pln(int grosz) {
    return bank::decimal(grosz, 2) + " zł";
}
} // namespace bko
