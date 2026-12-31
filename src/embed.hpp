#pragma once

// PE/COFF uses .rdata and lacks the ELF section stack. These file-scope
// blocks run between text sections in the MinGW assembler.
#ifdef _WIN32
#define SLIP_EMBED_BEGIN ".section .rdata,\"dr\"\n"
#define SLIP_EMBED_END ".text\n"
#else
#define SLIP_EMBED_BEGIN ".pushsection .rodata\n"
#define SLIP_EMBED_END ".popsection\n"
#endif

#ifdef __EMSCRIPTEN__
// tooling/web/assets.py supplies the linked data and its one-past-end pointer.
#define SLIP_EMBED(NAME, FILE) extern "C" const unsigned char NAME[], *const NAME##_end
#else
#define SLIP_EMBED(NAME, FILE) \
    asm(SLIP_EMBED_BEGIN ".balign 16\n" #NAME ":\n.incbin \"" FILE "\"\n" #NAME "_end:\n" SLIP_EMBED_END); \
    extern "C" const unsigned char NAME[], NAME##_end[]
#endif
