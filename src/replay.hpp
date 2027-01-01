#pragma once
#include "flight.hpp"
#include <cstddef>
#include <deque>

// Post-step samples, in physics time. Neither the live rewind ring nor any UI,
// record-writing, networking or sound callbacks are part of playback.
class ReplayTape {
  public:
    static constexpr std::size_t hz = 144, capacity = 30 * hz, stride = hz / 2;
    static_assert(timestep == 1.f / hz);

    // Independent viewer. Sequential seeks need one simulation step, while a
    // scrub or a cut needs at most stride - 1 steps from a known good frame.
    class Cursor {
        friend class ReplayTape;
        const ReplayTape *owner = nullptr;
        std::uint64_t number = 0;
        Game state;

      public:
        const Game &game() const { return state; }
    };

    std::size_t size() const { return std::size_t(next - first); }
    float seconds() const { return float(size()) / hz; }
    bool empty() const { return next == first; }
    // A verified, finite shared race can be longer than the rolling buffer.
    // It uses the same seekable timeline and releases surplus memory on exit.
    void window(std::size_t count = capacity) {
        clear();
        auto ticks=std::clamp(count,capacity,capacity*6);
        if (ticks!=retained) std::vector<Sample>().swap(samples);
        retained=ticks;
    }
    void clear() {
        // Keep the serial monotonic so a cursor cannot resume a previous run.
        first = next;
        keys.clear();
        live = nullptr;
        pending = false;
    }
    // Call before resuming after any out-of-band edit to the world or loadout.
    void cut() { pending = true; }

    void step(Game &g, const Input &input) {
        if (g.linked || g.racing || g.shop || g.fleet.empty() || g.fleet.size() > maxFleet) {
            clear();
            g.step(input);
            return;
        }
        if (g.dead || g.won)
            return; // Freeze the final playable tick while the result is visible.
        if (samples.empty())
            samples.resize(retained + stride);
        const bool branch = !empty() && (pending || live != &g || edge != Edge(g));
        const auto &c = g.convoy;
        samples[next % samples.size()] = {input, g.echo, g.yaw, g.pitch, g.yb, g.run.handsOut, g.weapon,
                                          c.personal, c.world, g.slowed, c.ranked, c.writeFailed};
        g.step(input);
        if (g.fleet.size() > maxFleet) {
            clear();
            return;
        }
        if (keys.empty() || branch || next - keys.back().number >= stride)
            keys.push_back({next, branch, g});
        ++next;
        live = &g;
        edge = Edge(g);
        pending = false;
        if (next - first > retained)
            first = next - retained;
        // Hold one anchor immediately before the window, and its inputs. An
        // extreme burst of cuts evicts old segments instead of growing RAM.
        while (keys.size() > 1 && (keys[1].number <= first || keys.size() > retained / stride + 24)) {
            keys.pop_front();
            first = std::max(first, keys.front().number);
        }
    }

    // Index zero is the oldest retained tick. Do not interpolate a camera
    // across a branch. Natural Endless rebases are continuous in originZ().
    bool cutBefore(std::size_t index) const {
        return index && cutBetween(index - 1, index);
    }
    // A render frame can span several physics ticks in either direction.
    bool cutBetween(std::size_t a, std::size_t b) const {
        if (a > b)
            std::swap(a, b);
        if (a == b || b >= size())
            return false;
        for (auto k = keys.rbegin(); k != keys.rend() && k->number > first + a; ++k)
            if (k->cut && k->number <= first + b)
                return true;
        return false;
    }
    bool seek(std::size_t index, Game &detached) const {
        if (index >= size() || &detached == live)
            return false;
        auto target = first + index;
        const auto &key = anchor(target);
        detached = key.state;
        play(detached, key.number, target);
        return true;
    }
    bool seek(std::size_t index, Cursor &viewer) const {
        if (index >= size())
            return false;
        auto target = first + index;
        const auto &key = anchor(target);
        if (viewer.owner != this || viewer.number < key.number || viewer.number > target) {
            viewer.owner = this;
            viewer.state = key.state;
            viewer.number = key.number;
        }
        play(viewer.state, viewer.number, target);
        viewer.number = target;
        return true;
    }
    // Zero = newest, requests older than the retained window clamp to its start.
    bool seekBack(float secondsAgo, Game &detached) const {
        if (empty() || !std::isfinite(secondsAgo) || secondsAgo < 0)
            return false;
        auto ticks = std::size_t(std::lround(std::min(secondsAgo, 30.f) * hz));
        return seek(size() - 1 - std::min(ticks, size() - 1), detached);
    }
    // Excludes allocator overhead and any detached viewers.
    std::size_t bytes() const {
        std::size_t bytes = sizeof(*this) + samples.capacity() * sizeof(Sample);
        for (const auto &k : keys)
            bytes += sizeof(Key) + k.state.fleet.capacity() * sizeof(Craft);
        return bytes;
    }

  private:
    // The pilot and physics own different pieces of state. These are all the
    // values normally injected between ticks by the App and Rewind::play.
    struct Sample {
        Input input;
        Game::Echo echo;
        float yaw, pitch, yb;
        int handsOut, weapon, personal, world;
        bool slowed, ranked, writeFailed;
        void apply(Game &g) const {
            g.echo = echo;
            g.yaw = yaw;
            g.pitch = pitch;
            g.yb = yb;
            g.run.handsOut = handsOut;
            g.weapon = weapon;
            g.convoy.personal = personal;
            g.convoy.world = world;
            g.slowed = slowed;
            g.convoy.ranked = ranked;
            g.convoy.writeFailed = writeFailed;
            g.step(input);
        }
    };
    // Detect a restore against the last post-step state. Clock or origin
    // wraps that happened *inside* the last step must never cause a cut.
    struct Edge {
        vec3 p{}, velocity{};
        FlightRules rules{};
        float time{}, grace{};
        std::uint32_t seed{};
        int stage{}, lives{}, scrap{}, hearts{};
        Edge() = default;
        explicit Edge(const Game &g)
            : p(g.p), velocity(g.velocity), rules(g.rules), time(g.time), grace(g.repairGrace),
              seed(g.seed), stage(g.run.stage), lives(g.run.lives), scrap(g.run.scrap), hearts(g.run.hearts) {}
        bool operator==(const Edge &) const = default;
    } edge;
    struct Key {
        std::uint64_t number;
        bool cut;
        Game state;
    };
    static constexpr std::size_t maxFleet = 64;
    std::size_t retained=capacity;
    std::vector<Sample> samples;
    std::deque<Key> keys;
    const Game *live = nullptr;
    std::uint64_t first = 0, next = 0;
    bool pending = false;
    const Key &anchor(std::uint64_t target) const {
        // Use the last key on the target branch. A sample at the key itself
        // is already represented by its post-step state.
        auto k = keys.rbegin();
        while (k->number > target)
            ++k;
        return *k;
    }
    void play(Game &state, std::uint64_t from, std::uint64_t target) const {
        while (from < target)
            samples[++from % samples.size()].apply(state);
    }
};
