# Invocation and paths are set by build.sh. Work from the external build
# directory so relative .incbin paths always point at this build's banks.
HERE := $(ROOT)/tooling/android
NDK_BIN := $(ANDROID_NDK_HOME)/toolchains/llvm/prebuilt/linux-x86_64/bin
GLUE := $(ANDROID_NDK_HOME)/sources/android/native_app_glue
ANDROID_ABI ?= arm64-v8a
TRIPLET := $(if $(filter x86_64,$(ANDROID_ABI)),x86_64,aarch64)
CC := $(NDK_BIN)/$(TRIPLET)-linux-android26-clang
CXX := $(CC)++
STRIP := $(NDK_BIN)/llvm-strip
LIB := package/lib/$(ANDROID_ABI)
CFLAGS := -O2 -fPIC -ffunction-sections -fdata-sections
CXXFLAGS := $(CFLAGS) -fexceptions -frtti -fvisibility=hidden -fvisibility-inlines-hidden -MMD -MP
FLAGS := -std=c++20 -DGL_GLEXT_PROTOTYPES=1 -DSDL_MAIN_HANDLED -I$(ROOT)/src -Iwork/banks \
         -isystem prefix/include -isystem prefix/include/SDL2 -isystem prefix/include/freetype2
LINK := -shared -static-libstdc++ -Wl,--exclude-libs,ALL,--gc-sections,-z,max-page-size=16384,-z,defs
AUDIO := prefix/lib/librook_opusfile.a prefix/lib/libopus.a prefix/lib/libogg.a
SYSTEM := -lm -landroid -llog -lEGL -lGLESv3 -ldl
OBJECTS := $(patsubst $(ROOT)/src/%.cpp,obj/%.o,$(wildcard $(ROOT)/src/*.cpp)) obj/entry.o

.PHONY: all slipstream rookfall
all: slipstream rookfall
slipstream: $(LIB)/libslipstream.so $(LIB)/libSDL2.so
rookfall: $(LIB)/librookfall.so

$(LIB) obj story:
	mkdir -p $@

work/banks/samples.inc: $(ROOT)/tooling/pack.py $(wildcard assets/*.bin assets/audio/*.pcm assets/band/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B $< work/banks

obj/%.o: $(ROOT)/src/%.cpp $(HERE)/native.mk | obj work/banks/samples.inc
	$(CXX) $(CXXFLAGS) $(FLAGS) -c $< -o $@

obj/entry.o: $(HERE)/entry.cpp $(HERE)/native.mk | obj
	$(CXX) $(CXXFLAGS) $(FLAGS) -c $< -o $@

obj/music.o obj/sound.o obj/packed.o obj/render.o obj/threats.o obj/carrier.o: work/banks/samples.inc
obj/main.o: assets/Slipstream.png
obj/suit.o: assets/sova.motion
obj/room.o: assets/aurelia.xz assets/rookfall.png
obj/render.o: assets/press.png
obj/ui.o: assets/display.ttf assets/mono.ttf
obj/runner.o: assets/runner.bin

$(LIB)/libSDL2.so: prefix/lib/libSDL2.so | $(LIB)
	$(STRIP) --strip-unneeded $< -o $@

$(LIB)/libslipstream.so: $(OBJECTS) prefix/lib/libSDL2.so prefix/lib/libpng16.a prefix/lib/liblzma.a prefix/lib/libfreetype.a $(AUDIO) | $(LIB)
	$(CXX) $(LINK) -Wl,-soname,libslipstream.so $^ -lz $(SYSTEM) -o $@
	$(STRIP) --strip-unneeded $@

# The 0.25.0 Rookfall release includes the bridge in its own sources.
# Older checkouts still use the generated story patch. Distinct objects
# prevent a previous build directory from mixing either pair of headers.
ifneq ($(wildcard $(ROOK_ROOT)/src/black_sun.hpp),)
ROOK_APP := $(ROOK_ROOT)/src/app.cpp
ROOK_OBJ := obj/rook-integrated.o
else
ROOK_APP := story/app.cpp
ROOK_OBJ := obj/rook.o

story/app.cpp: $(ROOT)/tooling/story.py $(wildcard $(ROOT)/tooling/rookfall/*.hpp) $(ROOK_ROOT)/src/app.cpp $(wildcard $(ROOK_ROOT)/src/*.hpp) | story
	python3 -B $< --generate-only $(ROOK_ROOT) $(ANDROID_OUT)/story
endif

$(ROOK_OBJ): $(ROOK_APP) $(HERE)/native.mk rook.version | obj
	$(CXX) $(CXXFLAGS) -std=c++17 -I$(dir $<) -I$(ROOK_ROOT)/src -I$(ROOK_ROOT)/include -I$(GLUE) \
	  -Iprefix/include -DROOK_BALANCE_BUILD='"$(ROOK_VERSION)-android"' -DROOKFALL_VERSION='"$(ROOK_VERSION)"' -c $< -o $@

obj/bridge.o: $(HERE)/bridge.cpp $(HERE)/native.mk | obj
	$(CXX) $(CXXFLAGS) -std=c++17 -I$(GLUE) -c $< -o $@

obj/glue.o: $(GLUE)/android_native_app_glue.c | obj
	$(CC) $(CFLAGS) -I$(GLUE) -c $< -o $@

$(LIB)/librookfall.so: $(ROOK_OBJ) obj/bridge.o obj/glue.o $(AUDIO) | $(LIB)
	$(CXX) $(LINK) -Wl,-soname,librookfall.so $^ $(SYSTEM) -laaudio -o $@
	$(STRIP) --strip-unneeded $@

-include $(wildcard obj/*.d)
