#pragma once
#include <memory>
#include <string>

struct Game;

// Called only on the game thread. The uploader sees immutable stage totals,
// never game state, player input, filenames or checkpoint contents.
class Telemetry {
    struct State;
    std::unique_ptr<State> state;

  public:
    Telemetry();
    ~Telemetry();
    static std::string identity();
    static bool validId(const std::string &value);
    void configure(bool enabled, const std::string &player, const std::string &path);
    bool enabled() const;
    void start(const Game &, bool resumed = false);
    void step(const Game &);
    void delivered(const Game &);
    void shop(float seconds);
    void purchase();
    void next(const Game &);
    void leave();
};
