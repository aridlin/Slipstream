#pragma once
#include "flight.hpp"
#include "savefile.hpp"
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace checkpoint {
// Save at a launch or a completed delivery. At a launch, the seed and gear
// reproduce the whole course. At a stop, keep the already settled ledger.
struct State {
    Run run;
    int difficulty = 0, attempt = 1;
    bool aboard = false;
    float elapsed = 0, time = 0, shopTime = 0;
    int perfects = 0;
    bko::Bank account;
    bool active = false;
    uint64_t revision = 0;
    // The durable launch and the ordinary quit/resume state share one
    // checksum, one revision and one atomic write with the bank.
    bool anchored = false;
    Run anchor{};
    // A readable bank header does not make an unknown run safe to replace.
    bool unreadable = false, closedBook = false;
    // Compare the exact bytes read, including legacy versions. Two offline
    // copies may diverge while advancing to the same revision number.
    // This guard is never serialized.
    std::string sourceBytes{};

    // Explicit fields avoid depending on struct padding or compiler ABI.
    static constexpr int format = 9;
    template <class Archive> void fields(int version, Archive archive) {
        auto &r = run;
        archive(r.root, difficulty, attempt, r.stage, aboard, elapsed, time, shopTime, perfects, r.clock,
                r.book.parts, r.book.convoys, r.book.bestStage, r.hearts, r.capacity, r.shields, r.saves,
                r.upgrades, r.gun, r.scrap, r.loaded, r.kills, r.drones, r.initialDrones, r.rides,
                r.initialRides, r.completed, r.earned, r.cash, r.deposited, r.reshuffles, r.offers[0],
                r.offers[1], r.offers[2], r.lives, r.change, r.withdrawn);
        // Both the current launch and the beacon carry their own one-flight reward.
        if (version >= 5)
            archive(r.kit);
        if (version >= 6)
            archive(r.rotary, r.belt);
        if (version >= 7)
            archive(r.airburst, r.second, r.handsOut, r.pendingGun, r.pickupStage);
        else if(r.gun != Riveter)
            r.second = Riveter;
        if (version >= 8)
            archive(r.rewindLimit, r.excessSpent);
        if (version >= 9)
            archive(r.rig);
    }
    bool valid() const {
        if (unreadable || !account.valid())
            return false;
        if (!active)
            return !anchored && (!closedBook ||
                   (run.book.parts >= 0 && run.book.parts <= beaconParts &&
                    run.book.convoys >= 0 && run.book.convoys < 1000000000 &&
                    run.book.bestStage >= 0 && run.book.bestStage <= stages));
        if (anchored) {
            State start;
            start.active = true;
            start.run = anchor;
            start.account = account;
            if (anchor.root != run.root || anchor.tender != run.tender || anchor.stage <= 1 ||
                anchor.leg() != 1 || anchor.stage > run.stage || anchor.withdrawn != run.withdrawn ||
                anchor.lives != anchor.rewindLimit || anchor.excessSpent || !start.valid())
                return false;
        }
        auto &r = run;
        auto between = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
        auto duration = [](float t) { return std::isfinite(t) && t >= 0 && t < 1.e7f; };
        if (!between(difficulty, 0, 2) || !between(attempt, 1, 1000000000) ||
            !between(r.stage, 1, stages - int(aboard)) || !duration(elapsed) || !duration(time) ||
            !duration(shopTime) || !duration(r.clock) || !between(perfects, 0, 1000) ||
            !between(r.book.parts, 0, beaconParts) || !between(r.book.convoys, 0, 999999999) ||
            !between(r.book.bestStage, 0, stages))
            return false;
        if (!between(r.capacity, 3, 6) || !between(r.hearts, 1, r.capacity) ||
            (r.kit != 0 && (aboard || !between(r.kit, Run::FirstTrial, Run::KitCount - 1))) ||
            !between(r.belt, 0, 143) || (!r.rotary && r.belt) || !between(r.shields, 0, stages) || !between(r.saves, 0, 1) || !between(r.gun, Riveter, Flak) || !between(r.second,0,Flak) || r.gun == r.second ||
            !between(r.handsOut,0,r.second?3:1) ||
            (r.pendingGun ? (r.second || !between(r.pendingGun,Shotgun,Flak) || r.owns(r.pendingGun) ||
            r.pickupStage<r.stage || r.pickupStage>29 || (r.pickupStage % 4 !=3 && r.pickupStage!=29)) : r.pickupStage!=0) ||
            (r.rig && (!between(r.rig, FirstRig, Count - 1) || r.stage < (aboard ? interval : interval + 1))) ||
            r.upgrades < 0 || !between(r.scrap, 0, r.loaded ? 1000000 : 2) ||
            !between(r.kills, 0, 1000000) || !between(r.drones, 0, r.kills) ||
            !between(r.initialDrones, 0, r.drones) || !between(r.rides, 0, 1000000) ||
            !between(r.initialRides, 0, r.rides) || !between(r.cash, 0, 1000) ||
            !between(r.deposited, 0, beaconParts) || !between(r.reshuffles, 0, r.rerollLimit()) ||
            !between(r.rewindLimit, 0, 5) || !between(r.lives, 0, r.rewindLimit) ||
            !between(r.excessSpent, 0, 5 - r.rewindLimit) || (r.lives && r.excessSpent) || !between(r.change, 0, bank::groszPerDollar - 1) ||
            !between(r.withdrawn, 0, bko::limit) || r.perks != account.upgrades ||
            !between(r.completed, 0, Run::Express | Run::Mission | Run::Power))
            return false;
        int earned = 0;
        for (auto job : {Run::Express, Run::Mission, Run::Power})
            if (r.completed & job)
                earned += r.bounty(job);
        if (earned != r.earned || (!aboard && (r.completed || elapsed || time || shopTime || perfects)))
            return false;
        int offered = 0;
        for (int id : r.offers) {
            if (id == -1)
                continue;
            if (!between(id, 0, Count - 1) || (aboard && (offered & (1 << id))))
                return false;
            offered |= 1 << id;
        }
        return true;
    }
    // The profile header remains recoverable if only the run section is damaged.
    static std::string checked(std::string text) {
        uint32_t check = 2166136261u;
        for (unsigned char c : text)
            check = (check ^ c) * 16777619u;
        return text + " " + std::to_string(check) + "\n";
    }
    std::string header() const {
        return checked("SLIP-BKO 1 " + std::to_string(revision) + " " + std::to_string(account.balance) +
                       " " + std::to_string(account.upgrades));
    }
    std::string encode(int version = format) {
        if (!active) {
            if (!closedBook)
                return header();
            const auto &b = run.book;
            return checked(header() + "SLIP-BOOK 1 " + std::to_string(b.parts) + " " +
                           std::to_string(b.convoys) + " " + std::to_string(b.bestStage));
        }
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << header() << "SLIP-RUN " << version
            << std::setprecision(std::numeric_limits<float>::max_digits10);
        fields(version, [&](auto... value) { ((out << ' ' << value), ...); });
        if (version >= 3)
            out << ' ' << run.tender;
        if (version >= 4) {
            out << ' ' << anchored;
            if (anchored) {
                State start;
                start.run = anchor;
                start.fields(version, [&](auto... value) { ((out << ' ' << value), ...); });
            }
        }
        return checked(out.str());
    }
    bool read(const std::string &path, bool peaceful = false) {
        std::ifstream in(savefile::path(path), std::ios::binary);
        char bytes[1024];
        if (!in || in.read(bytes, sizeof bytes) || !in.eof() || in.bad())
            return false;
        std::string raw(bytes, in.gcount());
        std::istringstream input(raw);
        input.imbue(std::locale::classic());
        std::string magic;
        int version;
        State next;
        uint32_t sum;
        if (!(input >> magic >> version >> next.revision >> next.account.balance >> next.account.upgrades >>
              sum) ||
            !next.revision || !next.account.valid() || !raw.starts_with(next.header()))
            return false;
        next.sourceBytes = raw;
        *this = next;
        if (raw == next.header())
            return true;
        unreadable = true;
        if (!(input >> magic >> version))
            return true;
        if (magic == "SLIP-BOOK" && version == 1) {
            next.closedBook = true;
            auto &b = next.run.book;
            if ((input >> b.parts >> b.convoys >> b.bestStage) && next.valid() && next.encode() == raw)
                *this = next;
            return true;
        }
        if (magic != "SLIP-RUN" || version < 2 || version > format)
            return true;
        next.active = true;
        next.run.perks = next.account.upgrades;
        next.fields(version, [&](auto &...value) { ((input >> value), ...); });
        // Older runs displayed the currency of the route seed. Check the
        // original bytes before writing the independent ticket on next save.
        if (version == 2)
            next.run.tender = next.run.root;
        else
            input >> next.run.tender;
        if (version >= 4 && (input >> next.anchored) && next.anchored) {
            State start;
            start.fields(version, [&](auto &...value) { ((input >> value), ...); });
            next.anchor = start.run;
            next.anchor.tender = next.run.tender;
            next.anchor.perks = next.account.upgrades;
        }
        // IDs at and above FirstRig were invalid before v9. Never reinterpret
        // a malformed older offer as gear from the new stock list.
        auto oldOffers = [](const Run &r) {
            return std::all_of(r.offers.begin(), r.offers.end(), [](int id) { return id < FirstRig; });
        };
        if (version < 9 && (!oldOffers(next.run) || (next.anchored && !oldOffers(next.anchor))))
            return true;
        if (input && next.valid() && next.encode(version) == raw) {
            // Migrate old listings only after verifying the original bytes.
            // Keep purchased gear, paid orders, cash and rerolls intact.
            auto &r = next.run;
            // Shop type depends on the active preset, not serialized state.
            // Peaceful has support gear even on Pat's final pickup flight.
            r.peaceful = peaceful;
            if (next.aboard && r.floormart()) {
                // Older versions replaced the entire rack with ordinary
                // goods after an order and at the final pickup.
                if (r.pendingGun || r.stage == 29 || std::any_of(r.offers.begin(), r.offers.end(),
                    [](int id) { return id >= 0 && Run::model(id) < 0; }))
                    r.restock();
            } else if (next.aboard && r.stage % 2) {
                // Replace a shotgun at Lev's without disturbing sold slots.
                for (int &id : r.offers) {
                    if (id != Scatter)
                        continue;
                    Run fresh = r;
                    fresh.restock();
                    id = -1;
                    for (int candidate : fresh.offers)
                        if (candidate >= 0 && std::find(r.offers.begin(), r.offers.end(), candidate) == r.offers.end()) {
                            id = candidate;
                            break;
                        }
                }
            }
            *this = next;
        }
        return true;
    }
    bool write(const std::string &path) {
        if (!valid() || revision == UINT64_MAX)
            return false;
        // A second running instance must not spend an older bank balance.
        savefile::ProfileLock lock(path);
        if (!lock)
            return false;
        State prior;
        std::error_code error;
        bool exists = std::filesystem::exists(savefile::path(path), error);
        if (error || (exists ? (!prior.read(path) || prior.unreadable || prior.revision != revision ||
                                 (!sourceBytes.empty() && prior.sourceBytes != sourceBytes)) : revision != 0))
            return false;
        ++revision;
        auto raw = encode();
        if (savefile::write(path, raw)) {
            sourceBytes = std::move(raw);
            return true;
        }
        --revision;
        return false;
    }
};
} // namespace checkpoint
