#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
#include <random>
#include "bank.hpp"

// Every crossing helps rebuild a beacon for the next pilot.
// Only completed deliveries enter the permanent log.
constexpr int stages = 30, interval = 5, beaconParts = 24;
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
    Coil, LineGun, AirDefence,
    PulseLens, SalvageCable, TimeCell, JumpMemory, GuardLining,
    FirstRig, SlipCoil = FirstRig, Deadeye, Flywheel,
    Count
};
struct Stock {
    const char *title;
    const char *desc;
    int price;
};
inline constexpr Stock stock[Count] = {{"Shotgun", "Both barrels fire at once. Aim down to jump", 7},
                                       {"Rail lance", "Aim at the center for extra damage", 9},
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
                                       {"Arc mesh", "A burst can deflect an impact", 7},
                                       {"Arc caster", "Chain a stun through three targets", 10},
                                       {"Harpoon", "Hold to pull enemies toward you", 11},
                                       {"Flak", "Blast and stagger groups of aircraft", 9},
                                       {"EMP lens", "+1 m EMP radius", 6},
                                       {"Salvage cable", "+0.5 m scrap reach", 5},
                                       {"Time cell", "+0.2 s Time Slip per full charge", 7},
                                       {"Jump memory", "Queue a jump 20 ms earlier", 5},
                                       {"Guard lining", "+0.1 s protection after a hit", 7},
                                       {"Slip coil", "0.2s in wake or jet gives a burst\nOnce per deck. Jet heat x2", 8},
                                       {"Deadeye", "Time Slip adds +2 gun damage\nEach shot costs up to 1/8 Yb", 10},
                                       {"Flywheel", "Perfect landings fill Yb and EMP\nOther landings give no Yb", 9}};
// Numeric IDs 1–3 are retained for older checkpoints and replays.
enum Primary { Riveter = 1, Shotgun, RailLance, ArcCaster, Harpoon, Flak };
inline const char *gunName(int w) {
    constexpr const char *names[] = {"UNARMED", "RIVETER", "SHOTGUN", "RAIL", "ARC CASTER", "HARPOON", "FLAK"};
    return w >= Riveter && w <= Flak ? names[w] : names[0];
}
inline const char *stageName(int n) {
    constexpr const char *names[] = {
        "DAWN POST",    "THE NARROWS", "HORNET PASS", "BLACK KITES", "FIREBREAK",    "ECHO LINE",
        "HIGH WIRE",    "CROSSFIRE",   "COLD FRONT",  "CLOCK TOWER", "GLASS RIVER",  "EMPTY SEATS",
        "LOW CEILING",  "DEAD AIR",    "SECOND HAND", "WIND SHEAR",  "RED LEDGER",   "SPLIT SIGNAL",
        "NIGHT SHIFT",  "RELAY ZERO",  "RUNWAY 70",   "TAIL CHASE",  "BLIND SPOT",   "IRON RAIN",
        "THE LAST ARC", "AFTERIMAGE",  "CLOSED SKY",  "NO RETURN",   "THE GAUNTLET", "LAST LIGHT"};
    static_assert(std::size(names) == stages);
    return names[std::clamp(n - 1, 0, stages - 1)];
}
struct Run {
    uint32_t root = 0, tender = 0;
    Logbook book{};
    int stage = 1, scrap = 0, earned = 0, deposited = 0, hearts = 3, capacity = 3, gun = 1, kills = 0,
        rides = 0;
    int lives = 2, rewindLimit = 2, excessSpent = 0;
    // Derived from the active rules. Store the player's actual loadout
    // and finite rewind balance unchanged in the campaign checkpoint.
    bool quietFlight = false, peaceful = false;
    // Preserve spent charges across moves through a lower limit, including
    // zero. Dragging the slider back cannot refill the time machine.
    void setRewinds(int limit) {
        const int spent = rewindLimit - lives + excessSpent;
        rewindLimit = std::clamp(limit, 0, 5);
        lives = std::max(0, rewindLimit - spent);
        excessSpent = std::max(0, spent - rewindLimit);
    }
    void refillRewinds() {
        lives = rewindLimit;
        excessSpent = 0;
    }
    int second = 0, handsOut = 1;
    bool owns(int w) const { return w >= Riveter && w <= Flak && (w == gun || w == second); }
    int leftGun() const { return !peaceful && (handsOut&1) && (stage>=3 || gun!=Riveter) ? gun : 0; }
    int rightGun() const { return !peaceful && (handsOut&2) ? second : 0; }
    bool equip(int w) {
        if (!owns(w)) return false;
        if (w != gun) std::swap(gun,second);
        handsOut=1;
        return true;
    }
    void unlock(int w) {
        if(w<Riveter || w>Flak || equip(w)) return;
        if(!second) second=gun;
        gun=w;
        handsOut=1;
    }
    int leg() const { return (stage - 1) % interval + 1; }
    int sector() const { return (stage - 1) / interval + 1; }
    bool beacon() const { return leg() == interval && stage < stages; }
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
    std::string balance() const { return bank::price(tender, cash, change); }
    bool perk(bko::PerkId id) const { return (perks & (1 << id)) != 0; }
    void startGear(int owned) {
        perks = owned;
        if (perk(bko::Stash)) salvage(3);
        if (perk(bko::Plating)) ++shields;
    }
    int rerollLimit() const { return perks & (1 << bko::Shipments) ? 3 : 2; }
    int rerollCost() const {
        if (reshuffles == 0 && (perks & (1 << bko::First)))
            return 0;
        return perks & (1 << bko::Crew) ? 1 : 2;
    }
    bool loaded = true, rotary = false, airburst = false;
    enum Module { Airburst, Minigun };
    static constexpr int moduleCost(Module m) { return m == Minigun ? 5 : 3; }
    bool fitted(Module m) const { return m == Minigun ? rotary : airburst; }
    bool buyModule(Module m) {
        if (!peaceful || fitted(m) || scrap < moduleCost(m))
            return false;
        scrap -= moduleCost(m);
        (m == Minigun ? rotary : airburst) = true;
        return true;
    }
    // Unused ticks stay on the belt when the trigger is released.
    int belt = 0;
    bool salvage(int n) {
        scrap += n;
        if (loaded || scrap < 3)
            return false;
        scrap -= 3;
        loaded = true;
        return true;
    }
    std::string money(int n) const { return bank::price(tender, n); }
    enum Job { Express = 1, Mission = 2, Power = 4 };
    void newLeg() {
        completed = earned = 0;
        initialDrones = drones;
        initialRides = rides;
    }
    int bounty(Job id) const { return id == Express ? 7 : id == Power ? 5 : 3 + std::min(5, stage / 2); }
    void settle(Job id) {
        if (completed & id)
            return;
        completed |= id;
        earned += bounty(id);
        cash += bounty(id);
    }
    bool landingMission() const { return stage < 3 || quietFlight || stage == 21 || stage == 29; }
    int objective() const {
        return stage == 1 ? 2 : stage == 2 ? 3 : leg() == 5 ? 1 : stage % 6 == 0 ? 4 : 2;
    }
    int progress(int perfect) const {
        return landingMission() ? perfect : leg() == 5 ? rides - initialRides : drones - initialDrones;
    }
    const char *mission() const {
        return landingMission() ? "Clean landings" : leg() == 5 ? "Ride a drone" : "Down drones";
    }
    // The third payout slot retains its original bit in saved runs. Rotate
    // a six-job sheet from the root seed, dealing each job once per six flights.
    enum SideJob { Rewire, ClimbCargo, LaunchDeck, CatchLedge, BurstRun, Reserve };
    static constexpr int jobs = Reserve + 1;
    SideJob sideJob() const {
        uint32_t ticket = root > 1 ? (root - 1) * 0x9e3779b9u : 0;
        ticket ^= ticket >> 16;
        int direction = ticket & 0x80000000u ? -1 : 1;
        return SideJob((int(ticket % jobs) + jobs + direction * ((stage - 1) % jobs)) % jobs);
    }
    const char *sideName() const {
        constexpr const char *names[] = {"Rewire",      "Climb sling loads", "Spring launch",
                                         "Grab ledges", "Use bursts",        "Earn spare burst"};
        return names[sideJob()];
    }
    int sideTarget() const {
        constexpr int goals[] = {1, 2, 1, 2, 3, 1};
        return goals[sideJob()];
    }
    int sideProgress(int climbed, int grabs, int springs, int dashes, int reserves) const {
        if (completed & Power)
            return sideTarget();
        const int counters[] = {0, climbed, springs, grabs, dashes, reserves};
        return std::clamp(counters[sideJob()], 0, sideTarget());
    }
    void checkContracts(int perfect, int climbed = 0, int grabs = 0, int springs = 0, int dashes = 0,
                        int reserves = 0) {
        if (progress(perfect) >= objective())
            settle(Mission);
        if (sideProgress(climbed, grabs, springs, dashes, reserves) >= sideTarget())
            settle(Power);
    }
    int shields = 0;
    // A shipment contains a recovery item and two pieces of specialist
    // cargo. Only the chosen kit crosses the ramp. No currency is awarded.
    enum Cargo {
        Empty,
        MedRoll,
        FieldPack,
        PlatePack,
        DropLine,
        SpareTape,
        Case,
        BloodPrice,
        FirstTrial,
        Cryostat = FirstTrial,
        BroadPulse,
        Afterburner,
        Leech,
        SplitTip,
        Dynamo,
        JumpCoil,
        BlackBox,
        KitCount
    };
    struct Kit {
        const char *title, *desc, *tag;
        int icon;
    };
    inline static constexpr Kit kits[KitCount] = {
        {"", "", "", -1},
        {"Trauma foam", "Restore up to two hearts", "+2 HP", Repair},
        {"Field pack", "Mend one heart and take two scrap", "HP + SCRAP", Repair},
        {"Blast liner", "Block one hit and take one scrap", "+1 PLATE", Shield},
        {"Drop line", "Catch one fall before using a rewind", "1 RESCUE", Rescue},
        {"Yb time spool", "Restore a spent rewind", "+1 REWIND", Count},
        {"Rocket case", "Three scrap make one RPG round", "+3 SCRAP", Count + 2},
        {"Red smuggler", "Lose one heart for six RPG scrap", "-1 HP", Count + 2},
        {"Cryostat", "Time Slip drains Yb half as fast", "1 FLIGHT", Count + 3},
        {"Longwave EMP", "Double the radius of every pulse", "1 FLIGHT", Insulator},
        {"Afterburner", "Each new landing gives a spare burst", "1 FLIGHT", Booster},
        {"Leech rounds", "Each takedown pulls in one scrap", "1 FLIGHT", LongReach},
        {"Split tips", "Gun hits deal one extra damage", "1 FLIGHT", Rail},
        {"Heart starter", "Clean landings heal one heart", "1 FLIGHT", Count + 1},
        {"Jump coil", "RPG jumps launch you 25% faster", "1 FLIGHT", JumpJets},
        {"Black box", "Every takedown refills your EMP", "1 FLIGHT", Overclock}};
    int kit = Empty;
    struct Manifest {
        const char *name;
        int first, second;
    };
    // Deal without replacement inside each campaign chapter. Keys are
    // stable under reloads, purchases at the ATM and different C++ runtimes.
    Manifest shipment() const {
        static constexpr Manifest cargo[] = {{"DEMOLITION", Case, JumpCoil},
                                             {"INTERCEPT", SplitTip, BroadPulse},
                                             {"HIGH ALTITUDE", Cryostat, Afterburner},
                                             {"RECOVERY", Leech, Dynamo},
                                             {"RADIO RELAY", BroadPulse, BlackBox},
                                             {"JET FUEL", Afterburner, JumpCoil},
                                             {"COLD STORAGE", Cryostat, SplitTip},
                                             {"DEAD DROP", BloodPrice, Leech},
                                             {"SEARCH AND RESCUE", Dynamo, Afterburner},
                                             {"GUN RUNNER", BlackBox, Case},
                                             {"BLACK SITE", BloodPrice, Cryostat},
                                             {"STATIC STORM", BroadPulse, Dynamo},
                                             {"TEST RANGE", JumpCoil, SplitTip},
                                             {"LAST RESERVE", BlackBox, Leech}};
        static_assert(std::size(cargo) == (stages - 1) / 2);
        int stop = std::clamp(stage / 2 - 1, 0, int(std::size(cargo)) - 1);
        int base = stop < 4 ? 0 : stop < 9 ? 4 : 9;
        int n = base ? 5 : 4;
        auto salt = root * 0x9e3779b9u + unsigned(base) * 0x68e31da4u;
        int index = (stop - base + int((salt >> 9) % n)) % n;
        return cargo[base + (salt & 1 ? n - 1 - index : index)];
    }
    const char *holdName() const { return shipment().name; }
    std::array<int, 3> supplyChoices() const {
        if (peaceful)
            return {Case, stage % 4 ? Afterburner : Cryostat, loaded ? JumpCoil : PlatePack};
        auto ship = shipment();
        const uint32_t mix = (root ^ (uint32_t(stage) * 0x9e3779b9u)) * 0x85ebca6bu;
        int aid = PlatePack;
        if (hearts < capacity)
            aid = capacity - hearts >= 2 && (mix & 0x40) ? MedRoll : FieldPack;
        // Below the already spent count, one spool cannot give an
        // immediate charge without forgiving additional spent rewinds.
        else if (!excessSpent && lives < rewindLimit && (mix & 0x400))
            aid = SpareTape;
        else if (!saves && (mix & 0x200))
            aid = DropLine;
        // Never ask for the last heart, or offer jump gear with an empty tube.
        for (int *id : {&ship.first, &ship.second}) {
            if ((*id == BloodPrice && hearts <= 1) || (*id == JumpCoil && !loaded))
                *id = (ship.first == Case || ship.second == Case) ? BroadPulse : Case;
        }
        // Offer a loaded launcher before the first FPV encounter.
        if (stage == 2 && !loaded && ship.first != Case && ship.second != Case)
            ship.second = Case;
        std::array<int, 3> result = {aid, ship.first, ship.second};
        if (mix & 0x10000)
            std::swap(result[1], result[2]);
        std::swap(result[0], result[(mix >> 18) % 3]);
        return result;
    }
    int suggestSupply() const {
        const auto choices = supplyChoices();
        auto rank = [&](int id) {
            if (id == MedRoll || id == FieldPack)
                return 6;
            if (id == SpareTape)
                return 5;
            if (!loaded && id == Case)
                return 4;
            if (id == DropLine || (id == PlatePack && !shields))
                return 3;
            // With a spare plate already fitted, favour flight gear over
            // stacking yet another plate. Never auto-spend a heart.
            if (id >= FirstTrial && (id != Dynamo || hearts < capacity))
                return 2;
            return id == BloodPrice ? 0 : 1;
        };
        int best = 0;
        for (int i = 1; i < 3; i++)
            if (rank(choices[i]) > rank(choices[best]))
                best = i;
        return best;
    }
    bool takeSupply(int slot) {
        if (slot < 0 || slot >= 3 || stage % 2 || stage >= stages)
            return false;
        int id = supplyChoices()[slot];
        switch (id) {
        case MedRoll:
            hearts = std::min(capacity, hearts + 2);
            break;
        case FieldPack:
            ++hearts;
            salvage(2);
            break;
        case PlatePack:
            ++shields;
            salvage(1);
            break;
        case DropLine:
            saves = 1;
            break;
        case SpareTape:
            if (excessSpent || lives >= rewindLimit) return false;
            ++lives;
            break;
        case Case:
            salvage(3);
            break;
        case BloodPrice:
            --hearts;
            salvage(6);
            break;
        default:
            kit = id;
            break;
        }
        return true;
    }
    // A single replaceable rig lasts for the run, alongside one-flight supplies.
    // Network and distance runs never offer rigs, even with custom rules.
    int rig = 0;
    bool fixedLoadout = false;
    bool rigShop() const {
        return !fixedLoadout && !peaceful && stage >= interval && stage < stages && stage % 2 && !floormart();
    }
    int reshuffles = 0, upgrades = 0, saves = 0;
    float clock = 0;
    std::array<int, 3> offers{};
    // Original saves use the low 16 bits. The five 3-bit ranks above
    // them start at zero on existing runs and travel with rewind anchors.
    static_assert(PulseLens == 16 && PulseLens + 3 * (FirstRig - PulseLens) == 31);
    static int rankShift(int id) { return PulseLens + 3 * (id - PulseLens); }
    int rank(int id) const {
        if (id >= FirstRig)
            return rig == id && !peaceful && !fixedLoadout;
        return id < PulseLens ? (upgrades >> id) & 1 : (upgrades >> rankShift(id)) & 7;
    }
    bool has(int id) const { return rank(id) != 0; }
    std::string itemTitle(int id, bool offer) const {
        std::string title = stock[id].title;
        if (id >= FirstRig)
            return (offer && rig ? "Swap to " : "Rig / ") + title;
        if (id >= PulseLens) title += " " + std::to_string(rank(id) + int(offer)) + "/7";
        return title;
    }
    void begin(uint32_t s, Logbook b) {
        *this = Run{};
        root = tender = s;
        book = b;
        if (book.parts >= 6)
            scrap = 2;
        if (book.parts >= 12)
            hearts = capacity = 4;
        if (book.parts >= beaconParts)
            saves = 1;
    }
    bool floormart() const { return !peaceful && (stage % 4 == 3 || stage == 29); }
    int pendingGun=0, pickupStage=0;
    int tradeValue(int w) const {
        if(w==Riveter) return 2;
        for(int i=0;i<Count;++i) if(model(i)==w) return stock[i].price/2;
        return 0;
    }
    bool sell(int hand) {
        if(!floormart() || !second || (hand!=1 && hand!=2)) return false;
        int value=tradeValue(hand==1 ? gun : second);
        if(cash+value>1000) return false;
        cash+=value;
        if(hand==1) gun=second;
        second=0;
        handsOut=1;
        restock();
        return true;
    }
    bool takingOrders() const { return floormart() && stage < 29 && !second && !pendingGun; }
    bool canReroll() const {
        return (!floormart() || takingOrders()) && reshuffles < rerollLimit() && canPay(rerollCost());
    }
    bool canOrder(int id) const {
        if (id < 0 || id >= Count)
            return false;
        if (id >= FirstRig)
            return rigShop() && rig != id;
        int weapon = model(id);
        if (peaceful && (weapon > 0 || id == Capacitor || id == Overclock || id == Rescue ||
                         id == PulseLens || id == Bloodhound || id == SalvageCable))
            return false;
        if (floormart())
            return weapon > 0 && takingOrders() && !owns(weapon);
        if (id >= PulseLens) return rank(id) < 7;
        return weapon < 0 || (id == Rail && !second && !pendingGun && !owns(weapon));
    }
    void pickup(){
        if (pendingGun && stage >= pickupStage && !second && (peaceful || floormart())) {
            // Keep a prepaid order made before a preset change in storage.
            if (peaceful)
                second = pendingGun;
            else
                unlock(pendingGun);
            pendingGun=0;
            pickupStage=0;
        }
    }
    static int model(int id) {
        switch (id) {
        case Scatter: return Shotgun;
        case Rail: return RailLance;
        case Coil: return ArcCaster;
        case LineGun: return Harpoon;
        case AirDefence: return Flak;
        default: return -1;
        }
    }
    int marketGun(int slot) const { return model(offers[slot]); }
    void restock() {
        offers.fill(-1);
        std::array<int, Count> pool{};
        int n = 0;
        if (floormart()) {
            // Pat sells guns only. A reserved slot or final pickup closes
            // orders, but a full loadout can still be traded at the counter.
            if (pendingGun || stage >= 29)
                return;
            constexpr int rack[]{Scatter, Coil, LineGun, AirDefence, Rail};
            for (int j = 0; j < int(std::size(rack)); ++j) {
                int id = rack[(j + (stage - 3) / 4) % std::size(rack)];
                if (!owns(model(id)))
                    pool[n++] = id;
            }
            for (int j = 0; j < 3 && j < n; ++j)
                offers[j] = pool[(j + reshuffles) % n];
            return;
        }

        // Lev sells support gear and an immediately available rail lance.
        std::mt19937 gen(root ^ (stage * 0x38cfe513u) ^ (reshuffles * 0xfba31217u));
        for (int i = Rail; i < Coil; ++i) {
            if (!canOrder(i) || (i == Repair && hearts >= capacity) || (i == Rescue && saves) ||
                (i == Shield && capacity >= 6) || (i > Rail && has(i)))
                continue;
            pool[n++] = i;
        }
        if (stage >= 5 || n < 3)
            for (int id = PulseLens; id < FirstRig; ++id)
                if (canOrder(id)) pool[n++] = id;
        for (int k = 0; k < 3 && n; ++k) {
            int i = gen() % n;
            if (k == 0 && stage == 1 && pool[0] == Rail && !reshuffles)
                i = 0;
            offers[k] = pool[i];
            pool[i] = pool[--n];
        }
        // Keep the first two ordinary offers and the same RNG stream.
        // Two rerolls reveal every rig, without offering the one fitted.
        if (rigShop()) {
            std::array<int, Count - FirstRig> options{};
            int count = 0;
            for (int id = FirstRig; id < Count; ++id)
                if (id != rig)
                    options[count++] = id;
            offers[2] = options[(root % count + stage / 4 + reshuffles) % count];
        }
    }
    int cost(int id) const {
        if (id >= FirstRig) return stock[id].price;
        return stock[id].price + std::min(stage - 1, 4 + sector()) + (id >= PulseLens ? 2 * rank(id) : 0);
    }
    bool buy(int slot) {
        if (slot == 3) {
            if (!canReroll())
                return false;
            cash -= rerollCost();
            reshuffles++;
            restock();
            return true;
        }
        if (slot < 0 || slot >= 3 || offers[slot] < 0)
            return false;
        int id = offers[slot];
        if (!canOrder(id) || !canPay(cost(id)))
            return false;
        cash -= cost(id);
        offers[slot] = -1;
        if (id >= FirstRig) {
            rig = id;
            return true;
        }
        if (floormart()) {
            pendingGun=model(id);
            pickupStage=std::min(stage+4,29);
            restock();
            return true;
        }
        switch (id) {
        case Rail:
            unlock(RailLance);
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
            if (id >= PulseLens)
                upgrades += 1 << rankShift(id);
            else
                upgrades |= 1 << id;
        }
        return true;
    }
    void deliver(float seconds, float target, int perfect) {
        kit = Empty;
        clock += seconds;
        if (beacon()) {
            refillRewinds();
            if (perk(bko::Medic)) hearts = std::min(capacity, hearts + 1);
            if (perk(bko::Depot)) salvage(3);
        }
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
        pickup();
        restock();
    }
    uint32_t nextSeed() const { return root + 0x9e3779b9u * uint32_t(stage - 1); }
};
