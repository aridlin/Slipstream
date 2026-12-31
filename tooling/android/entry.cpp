extern "C" int slipstream_main(int argc, char **argv);

// SDL owns the complete argument array, including its synthetic process name.
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char **argv) {
    return slipstream_main(argc, argv);
}
