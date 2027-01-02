#pragma once
#include <array>
#include <cstdint>

// The calling mixer serializes control() and mix() with its device lock.
// One mix call adds one stereo frame at 48 kHz, independent of video timing.
struct ScoreFlight {
    int style = 0;
    bool danger = false;
};

class Music {
  public:
    void control(float speed, int chain, float progress, int flags, int state, bool muted,
                 std::uint32_t seed, ScoreFlight flight = {}, bool classic = false);
    void mix(float &l, float &r);

  private:
    enum class Bus { Main, Key, Low, Edge };
    struct Voice {
        const std::int16_t *wave = nullptr;
        int frames = 0, wait = 0, left = 0, release = 0;
        double position = 0, step = 0;
        float gainL = 0, gainR = 0, send = 0;
        int drive=0;
        float bend=0;
        Bus bus = Bus::Main;
    };
    struct Reflection {
        std::array<float, 4096> line{};
        int index = 0;
        float low = 0;
        float read() const { return line[index]; }
        void write(float value, int length);
    };
    std::array<Voice, 48> voices{};
    std::array<Reflection, 4> room{};
    int section = -1, events = 0, clean = 0;
    std::uint32_t seed = 0, rng = 1, pulse = 0;
    double untilNext = 0;
    float kickDrop=0, detector=0;
    float dynamics = 0, target = 0, master = 0, bus = 0;
    bool classicScore = false, silent = false;
    float random();
    void play(int part, int note, float gain, float seconds, float pan, float delay = 0);
    void perform();
    void mach(int bar, int n, float tick);
    ScoreFlight flight;
    struct Arrangement {
        float style = 0, combat = 0, relief = 0;
        int pressure = 0, accent = 0, release = 0;
        bool resolve = false, grouped = false, alert = false;
    } arrangement;
    void conduct(int n);
    void action(int bar, int n, int chord);
    void shop(int bar, int n);
    void overture(int bar, int n, int chord);
};
