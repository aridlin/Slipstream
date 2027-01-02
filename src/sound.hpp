#pragma once
#include <cstdint>

const char *slipstreamAudioCredits();

// SDL owns the playback thread. No audio device is touched before open().
struct Game;
struct SDL_AudioDeviceEvent;
class ReplayTape;
namespace dialogue {struct Caption;}
struct MixOptions {
    float radio = 1, air = 1;
    bool night = false, focus = false, classic = false;
    bool operator==(const MixOptions &) const = default;
};
class Sound {
  public:
    Sound() = default;
    Sound(const Sound &) = delete;
    Sound &operator=(const Sound &) = delete;
    ~Sound();
    bool open();
    // Forward output hotplug notices and service once after draining SDL events.
    void deviceEvent(const SDL_AudioDeviceEvent &event);
    void serviceDevice();
    // A separate instance per continuous replay. Set volumes after opening,
    // then render interleaved stereo floats at 48 kHz, one block per game tick.
    bool openBounce();
    void bounce(const Game &step, float *stereo, int frames);
    // Use the current device for the viewer. Position is a fractional tape tick.
    void preview(const ReplayTape &, float position, float speed, bool playing, float master, float effects, MixOptions mix = {});
    void endPreview();
    void volumes(float master, float music, float effects, float reverse = 0, MixOptions mix = {});
    void mute(bool muted);
    void update(float dt, float speed, bool airborne, float heliProximity01, bool active);
    void turbine(float jetProximity01, float throttle01);
    void enemies(const Game &game);
    // Emit once when grading a drill. Retry = 0, bronze through gold = 1..3.
    void schoolResult(int medal, bool best);
    void step();
    void floorCreak();
    void quietRoom();
    void speak(const dialogue::Caption &caption);
    void land(float force01);
    void dash();
    void grab();
    void battle(const Game &game);
    void score(float speed, int chain, float progress, int flags, int state, bool off, uint32_t seed);

  private:
    friend struct AudioTest;
    struct Mixer;
    struct Output;
    Mixer *mixer = nullptr;
    Output *output = nullptr;
    float nextStep = 0;
    bool muted = false;
};
