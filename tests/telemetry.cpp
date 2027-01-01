#ifndef SLIPSTREAM_TELEMETRY_TEST
#error "Run make work/telemetry for the offline sender"
#endif
#include "telemetry.hpp"
#include "flight.hpp"
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <unistd.h>

namespace {
std::mutex guard;
std::condition_variable received;
std::vector<std::string> posts;
int status = 204;
std::string await(size_t count) {
    std::unique_lock lock(guard);
    if (!received.wait_for(lock, std::chrono::seconds(3), [=] { return posts.size() >= count; }))
        throw std::runtime_error("Telemetry test worker did not report");
    return posts.at(count - 1);
}
bool has(const std::string &body, const std::string &segment) {
    return body.find(segment) != std::string::npos;
}
void check(const std::string &body, std::initializer_list<std::string> expected) {
    for (const auto &part : expected) {
        if (!has(body, part))
            throw std::runtime_error("Missing field: " + part);
    }
    assert(body.size() < 32768 && !has(body, "seed") && !has(body, "/") && !has(body, "key") &&
           !has(body, "wallet"));
}
} // namespace
// The production network transport is excluded at compile time.
int telemetryTestPost(const std::string &body) {
    std::lock_guard lock(guard);
    posts.push_back(body);
    received.notify_one();
    return status;
}
int main(int argc, char **argv) {
    namespace fs = std::filesystem;
    auto dir = fs::path("work") / ("telemetry-" + std::to_string(getpid()));
    if (!fs::create_directories(dir))
        return 1;
    auto file = (dir / "outbox").string();
    auto player = Telemetry::identity();
    assert(Telemetry::validId(player) && !Telemetry::validId(std::string(32, 'z')));
    Game g{};
    g.run.root = 12345678;
    g.started = true;
    {
        Telemetry t;
        assert(!t.enabled());
        t.start(g);
        t.step(g);
        t.leave();
        t.configure(true, "bad ID", file);
        assert(!t.enabled());
        t.configure(true, "", file);
        assert(t.enabled());
        // Enabling in the pause menu never includes a run in progress.
        t.step(g);
        t.leave();
        assert(!fs::exists(file));
    }
    assert(posts.empty());
    {
        Telemetry t;
        t.configure(true, "", file);
        t.start(g);
        g.run.kills = 1;
        g.dashes = 2;
        g.grabs = 3;
        g.flags = Fire;
        t.step(g);
        g.rocketFX = .42f;
        g.flags = Fire | Burst;
        t.step(g);
        g.dead = true;
        g.flags = 0;
        t.step(g);
        g.dead = false;
        g.run.kills = 0;
        t.step(g);
        g.run.kills = 1;
        for (int i = 4; i < 144; ++i)
            t.step(g);
        g.run.completed = 7;
        t.delivered(g);
        t.shop(1.25f);
        t.purchase();
        g.run.stage++;
        g.run.completed = g.grabs = g.dashes = 0;
        t.next(g);
        auto body = await(1);
        check(body, {"\"game\":\"0.95.3\"", "\"outcome\":\"stage\"", "\"seq\":0,", "\"stage\":1,",
                     "\"active_ms\":1000,", "\"shop_ms\":1250}", "\"purchases\":1,", "\"rewinds\":1,",
                     "\"deaths\":1,", "\"falls\":1,", "\"grabs\":3,", "\"dashes\":2,", "\"shots\":1,",
                     "\"rockets\":1,", "\"kills\":2,", "\"contracts\":7,"});
        assert(!has(body, "player") && !has(body, ":12345678"));
        auto run = body.substr(body.find("\"run\":\"") + 7, 32);
        assert(Telemetry::validId(run));
        g.dead = true;
        g.run.lives = 0;
        g.run.hearts = 0;
        t.step(g);
        check(await(2), {run, "\"outcome\":\"defeat\"", "\"seq\":1,", "\"stage\":2,", "\"kills\":0,",
                         "\"deaths\":1,", "\"falls\":0,"});
        t.configure(true, player, file);
        g.dead = false;
        g.run.stage = stages;
        t.start(g, true);
        t.step(g);
        t.delivered(g);
        check(await(3), {player, "\"outcome\":\"victory\"", "\"resumed\":1,"});
        t.start(g);
        t.step(g);
        t.start(g);
        check(await(4), {player, "\"outcome\":\"retry\""});
        t.step(g);
        t.configure(false, "", file);
        t.leave();
        assert(!fs::exists(file));
    }
    assert(posts.size() == 4);
    // Keep an unacknowledged packet, replay the exact same run and sequence
    // on restart, reject corrupt and expired records, then revoke consent.
    status = 503;
    {
        Telemetry t;
        t.configure(true, player, file);
        t.start(g);
        t.step(g);
        t.leave();
        check(await(5), {"\"outcome\":\"leave\""});
        for (int i = 0; i < 20; ++i) {
            t.start(g);
            t.step(g);
            t.leave();
        }
    }
    {
        std::ifstream saved(file);
        std::string line, first;
        int n = 0;
        while (std::getline(saved, line)) {
            if (!n++)
                first = line;
        }
        assert(n == 8);
        std::ofstream out(file);
        out << "0" << first.substr(first.find(' ')) << '\n';
        out << "{\"game\":\"arbitrary\"}\n" << first << '\n';
    }
    {
        Telemetry t;
        t.configure(true, player, file);
        auto replay = await(6);
        assert(replay == posts[4]);
        t.configure(false, "", file);
        assert(!fs::exists(file));
        t.configure(true, "", file);
        t.start(g);
        t.step(g);
    }
    assert(fs::exists(file));
    {
        Telemetry t;
        t.configure(true, "", file);
        check(await(7), {"\"outcome\":\"suspend\""});
        t.configure(false, "", file);
    }
    assert(posts.size() == 7 && !fs::exists(file));
    fs::remove(dir);
    if (argc == 2 && std::string(argv[1]) == "--json")
        std::cout << posts.front() << "\n";
    else
        std::cout << "Telemetry checks passed with in-memory transport.\n";
}
