#pragma once
#include <cstdint>
#include <vector>

namespace packed {
using Bytes = std::vector<unsigned char>;
Bytes expand(const unsigned char *data, const unsigned char *end);
enum Bank { notes, effects, air };
struct Span {
    Bank bank;
    int offset, frames;
    const int16_t *samples() const;
};
#include "samples.inc"
} // namespace packed

#define STREAM(NAME, FILE)                                                                                   \
    asm(".pushsection .rodata\n.balign 16\n" #NAME ":\n.incbin \"work/banks/" FILE "\"\n" #NAME              \
        "_end:\n.popsection\n");                                                                             \
    extern "C" const unsigned char NAME[], NAME##_end[]
#define MESH_DATA(NAME, FILE)                                                                                \
    STREAM(NAME##_compressed, FILE);                                                                         \
    static const auto NAME##_raw = packed::expand(NAME##_compressed, NAME##_compressed_end);                 \
    static const auto *const NAME = NAME##_raw.data(), *const NAME##_end = NAME + NAME##_raw.size()
