// Standalone reader and mixer checks. An optional path captures the room exchange as a WAV.
#include "../src/dialogue_mix.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace dialogue;

static void check(bool passed, const char *why) {
    if (!passed)
        throw std::runtime_error(why);
}

static void timing(bool sova) {
    Reader reader;
    const char *line = "Hello, again!";
    const int clip = sova ? 2 : 1;
    auto read = [&](size_t n, float t) { return reader.read({line, n, t, sova}); };
    check(read(0, 0).clip <= 0, "Empty caption spoke");
    auto first = read(1, .01f);
    check(first.clip == clip && first.gain > 0, "First glyph missed or played the wrong voice");
    check(read(2, .04f).clip == 0, "Retriggered too soon");
    check(read(2, .1f).clip == 0, "Debounced glyph replayed");
    check(read(3, .1f).clip == (sova ? 0 : clip), "Speaker timing lost");
    check(read(5, .25f).clip == clip, "Frame jump lost the latest glyph");
    check(read(7, .45f).clip == 0, "Punctuation or space spoke");
    check(read(13, .8f).clip == clip, "Skipped the last word");
    check(read(13, 1.5f).clip == 0, "Completed line replayed");
    check(read(0, 0).clip < 0 && read(1, .01f).clip == clip, "Rewind did not reset");
    check(reader.read({}).clip < 0 && reader.read({}).clip == 0, "Skip did not release once");
}

static std::vector<float> render(Voice &voice, int rate, int frames, float volume = 1) {
    std::vector<float> out(frames * 2);
    voice.mix(out.data(), frames, rate, volume);
    for (int i = 0; i < frames * 2; i += 2)
        check(std::isfinite(out[i]) && std::abs(out[i]) < 1 && out[i] == out[i + 1],
              "Invalid stereo sample");
    return out;
}

static bool silent(const std::vector<float> &block) {
    return std::all_of(block.begin(), block.end(), [](float x) { return x == 0; });
}

template<size_t N>
static void recording(int clip, const int16_t (&source)[N]) {
    Voice voice;
    voice.send({clip, 0, .5f});
    // A native-rate pulse should add the original recording to both channels.
    std::vector<float> mix(2 * (N + 1), .125f);
    voice.mix(mix.data(), N + 1, 24000, .5f);
    for (size_t i = 0; i <= N; ++i) {
        const float expected = .125f + (i < N ? source[i] / 131072.f : 0.f);
        check(mix[2 * i] == expected && mix[2 * i + 1] == expected, "PCM, rate or gain mismatch");
    }
}

static void playback(int rate) {
    Voice voice, reference;
    const Pulse high{1, 120, .5f}, low{2, -110, .375f};
    const int frames = rate / 4;
    check(silent(render(voice, rate, frames)), "Idle mixer emitted audio");
    voice.send(high);
    auto a = render(voice, rate, frames);
    check(!silent(a) && silent(render(voice, rate, frames)), "Aurelia missing or looping");
    // Only the most recent request survives a callback stall.
    for (int i = 0; i < 50; ++i)
        voice.send(high);
    voice.send(low);
    voice.send({});
    reference.send(low);
    auto b = render(voice, rate, frames);
    check(!silent(b) && a != b && b == render(reference, rate, frames), "Sova or latest pulse lost");
    check(silent(render(voice, rate, frames)), "Backlog after frame stall");
    voice.send(high);
    voice.send({-1});
    check(silent(render(voice, rate, frames)), "Cancelled pulse sounded");
    voice.send(low);
    check(!silent(render(voice, rate, rate / 100)), "No sound before skip");
    voice.send({-1});
    render(voice, rate, 192); // Allow the short de-click tail.
    check(silent(render(voice, rate, frames)), "Voice survived skip");
    voice.send(high);
    check(silent(render(voice, rate, frames, 0)) && silent(render(voice, rate, frames)),
          "A muted line leaked or replayed");
}

constexpr int rate = 48000;

// Match the subtitle reveal weights and timings from the room scene in ui.cpp.
static void line(std::vector<float> &pcm, Reader &reader, Voice &voice, std::string_view text,
                 bool sova, int centiseconds) {
    auto weight = [](char c) {
        return c == '.' || c == '?' || c == '!' ? 3.5f : c == ',' ? 2.3f : c == ' ' ? .5f : 1.f;
    };
    float units = 0;
    for (char c : text)
        units += weight(c);
    const float duration = .01f * centiseconds;
    const float speed = std::max(19.f, units / (.72f * duration));
    constexpr int frames = rate / 100;
    int attacks = 0;
    for (int tick = 0; tick < centiseconds; ++tick) {
        const float t = tick * .01f;
        float remaining = t * speed;
        size_t visible = 0;
        while (visible < text.size() && remaining > 0)
            remaining -= weight(text[visible++]);
        auto pulse = reader.read({text.data(), visible, t, sova});
        if (pulse.clip > 0) {
            check(pulse.clip == (sova ? 2 : 1), "Speaker changed mid-line");
            ++attacks;
        }
        voice.send(pulse);
        auto block = render(voice, rate, frames);
        if (tick >= centiseconds - 20)
            check(silent(block), "Voice continued past the line");
        pcm.insert(pcm.end(), block.begin(), block.end());
    }
    check(attacks >= 4, "Missing dialogue pulses");
}

static void wav(const char *path, const std::vector<float> &pcm) {
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    auto little = [&](uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i)
            out.put(static_cast<char>(value >> (8 * i)));
    };
    const uint32_t size = pcm.size() * 2;
    out << "RIFF";
    little(36 + size, 4);
    out << "WAVEfmt ";
    little(16, 4);
    little(1, 2);
    little(2, 2);
    little(rate, 4);
    little(rate * 4, 4);
    little(4, 2);
    little(16, 2);
    out << "data";
    little(size, 4);
    for (float v : pcm)
        little(std::lround(v * 32767), 2);
    out.close();
}

int main(int argc, char **argv) {
    Reader phrases;
    const char* text="Fire there! Go?";
    int seen=0;
    for(size_t i=0;text[i];++i) {
        Pulse p=phrases.read({text,i+1,i*.14f,false});
        if(p.clip>0) {
            check(p.shape>0 && p.shape<=6 && abs(p.cents)<512, "Bad recording contour");
            seen|=1<<p.shape;
        }
    }
    check((seen&62)==62, "Missing attack, vowel, passing consonant or punctuation");
    timing(false);
    timing(true);
    recording(1, aureliaPCM);
    recording(2, sovaPCM);
    for (int hz : {24000, 44100, rate})
        playback(hz);
    Reader reader;
    Voice voice;
    std::vector<float> pcm;
    line(pcm, reader, voice, "Hello again.", false, 188);
    line(pcm, reader, voice, "I took an oath here. I serve Ukraine.", true, 293);
    if (argc > 1)
        wav(argv[1], pcm);
    std::cout << "Aurelia and Sova timing, stereo playback, silence, skip and stalled callbacks passed\n";
}
