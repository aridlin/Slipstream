#include "packed.hpp"
#include <cstring>
#include <lzma.h>
#include <opusfile.h>
#include <memory>
#include <stdexcept>
STREAM(scoreData, "notes.opus");
STREAM(fieldData, "effects.opus");
STREAM(windData, "air.opus");

namespace packed {
Bytes expand(const unsigned char *data, const unsigned char *end) {
    uint32_t size = 0;
    if (end - data < 5)
        throw std::runtime_error("Truncated aircraft");
    std::memcpy(&size, data, 4);
    if (size > 16000000)
        throw std::runtime_error("Invalid mesh size");
    Bytes raw(size);
    uint64_t limit = 32ULL << 20;
    size_t input = 4, output = 0;
    if (lzma_stream_buffer_decode(&limit, 0, nullptr, data, &input, end - data, raw.data(), &output, size) !=
            LZMA_OK ||
        input != size_t(end - data) || output != size)
        throw std::runtime_error("Invalid mesh stream");
    return raw;
}
namespace {
using Samples = std::vector<int16_t>;
Samples unpack(const unsigned char *data, const unsigned char *end, int channels) {
    std::unique_ptr<OggOpusFile, decltype(&op_free)> file(op_open_memory(data, end - data, nullptr), op_free);
    if (!file || op_channel_count(file.get(), -1) != channels)
        throw std::runtime_error("Invalid sample bank");
    auto count = op_pcm_total(file.get(), -1);
    if (count <= 0 || count > 12000000)
        throw std::runtime_error("Invalid sample count");
    Samples pcm((count + 1) * channels);
    int read = 0;
    while (read < count) {
        int n = op_read(file.get(), pcm.data() + read * channels, int(count - read) * channels, nullptr);
        if (n <= 0)
            throw std::runtime_error("Incomplete sample bank");
        read += n;
    }
    // Restore the source mixer's exact sample rate before the audio callback.
    Samples raw((count * 2 / 3) * channels);
    for (int i = 0; i < int(raw.size()) / channels; ++i) {
        int base = (i * 3 / 2) * channels;
        for (int ch = 0; ch < channels; ++ch) {
            auto *p = pcm.data() + base + ch;
            raw[i * channels + ch] = (i & 1) ? (int(p[0]) + int(p[channels])) / 2 : p[0];
        }
    }
    return raw;
}
} // namespace
const int16_t *Span::samples() const {
    static const Samples banks[] = {unpack(scoreData, scoreData_end, 1), unpack(fieldData, fieldData_end, 1),
                                    unpack(windData, windData_end, 2)};
    int channels = bank == air ? 2 : 1;
    if ((offset + frames) * channels > int(banks[bank].size()))
        throw std::runtime_error("Sample outside bank");
    return banks[bank].data() + offset * channels;
}
} // namespace packed
