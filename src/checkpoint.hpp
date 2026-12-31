#pragma once
#include "flight.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <fcntl.h>
#include <sys/file.h>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <unistd.h>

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

    // Explicit fields avoid depending on struct padding or compiler ABI.
    template <class Archive> void fields(Archive archive) {
        auto &r = run;
        archive(r.root, difficulty, attempt, r.stage, aboard, elapsed, time, shopTime, perfects, r.clock,
                r.book.parts, r.book.convoys, r.book.bestStage, r.hearts, r.capacity, r.shields, r.saves,
                r.upgrades, r.gun, r.scrap, r.loaded, r.kills, r.drones, r.initialDrones, r.rides,
                r.initialRides, r.completed, r.earned, r.cash, r.deposited, r.reshuffles, r.offers[0],
                r.offers[1], r.offers[2], r.lives, r.change, r.withdrawn);
    }
    bool valid() const {
        if (!account.valid())
            return false;
        if (!active)
            return !anchored;
        if (anchored) {
            State start;
            start.active = true;
            start.run = anchor;
            start.account = account;
            if (anchor.root != run.root || anchor.tender != run.tender || anchor.stage <= 1 ||
                anchor.leg() != 1 || anchor.stage > run.stage || anchor.withdrawn != run.withdrawn ||
                anchor.lives != 2 || !start.valid())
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
            !between(r.shields, 0, stages) || !between(r.saves, 0, 1) || !between(r.gun, 1, 3) ||
            !between(r.upgrades, 0, (1 << Count) - 1) || !between(r.scrap, 0, r.loaded ? 1000000 : 2) ||
            !between(r.kills, 0, 1000000) || !between(r.drones, 0, r.kills) ||
            !between(r.initialDrones, 0, r.drones) || !between(r.rides, 0, 1000000) ||
            !between(r.initialRides, 0, r.rides) || !between(r.cash, 0, 1000) ||
            !between(r.deposited, 0, beaconParts) || !between(r.reshuffles, 0, r.rerollLimit()) ||
            !between(r.lives, 0, 2) || !between(r.change, 0, bank::groszPerDollar - 1) ||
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
    std::string encode(int version = 4) {
        if (!active)
            return header();
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << header() << "SLIP-RUN " << version
            << std::setprecision(std::numeric_limits<float>::max_digits10);
        fields([&](auto... value) { ((out << ' ' << value), ...); });
        if (version >= 3)
            out << ' ' << run.tender;
        if (version >= 4) {
            out << ' ' << anchored;
            if (anchored) {
                State start;
                start.run = anchor;
                start.fields([&](auto... value) { ((out << ' ' << value), ...); });
            }
        }
        return checked(out.str());
    }
    bool read(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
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
        *this = next;
        if (!(input >> magic >> version) || magic != "SLIP-RUN" || (version < 2 || version > 4))
            return true;
        next.active = true;
        next.run.perks = next.account.upgrades;
        next.fields([&](auto &...value) { ((input >> value), ...); });
        // Older runs displayed the currency of the route seed. Check the
        // original bytes before writing the independent ticket on next save.
        if (version == 2)
            next.run.tender = next.run.root;
        else
            input >> next.run.tender;
        if (version >= 4 && (input >> next.anchored) && next.anchored) {
            State start;
            start.fields([&](auto &...value) { ((input >> value), ...); });
            next.anchor = start.run;
            next.anchor.tender = next.run.tender;
            next.anchor.perks = next.account.upgrades;
        }
        if (input && next.valid() && next.encode(version) == raw)
            *this = next;
        return true;
    }
    bool write(const std::string &path) {
        if (!valid() || revision == UINT64_MAX)
            return false;
        // A second running instance must not spend an older bank balance.
        auto dir = std::filesystem::path(path).parent_path();
        int lock = ::open(dir.empty() ? "." : dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (lock < 0)
            return false;
        bool ok = false;
        if (flock(lock, LOCK_EX | LOCK_NB) == 0) {
            State prior;
            bool exists = ::access(path.c_str(), F_OK) == 0;
            if (exists ? (prior.read(path) && prior.revision == revision) : (!revision && errno == ENOENT)) {
                revision++;
                ok = replace(path);
                if (ok)
                    fsync(lock);
                else
                    revision--;
            }
        }
        close(lock);
        return ok;
    }

  private:
    bool replace(const std::string &path) {
        auto data = encode(), tmp = path + ".XXXXXX";
        // Same directory, exclusive creation and atomic replacement. Neither
        // side of a transfer becomes visible until the whole file is written.
        int fd = mkstemp(tmp.data());
        if (fd < 0)
            return false;
        bool ok = ::write(fd, data.data(), data.size()) == ssize_t(data.size()) && fsync(fd) == 0;
        if (close(fd) == 0 && ok && std::rename(tmp.c_str(), path.c_str()) == 0)
            return true;
        std::remove(tmp.c_str());
        return false;
    }
};
} // namespace checkpoint
