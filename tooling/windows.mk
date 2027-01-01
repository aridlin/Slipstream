# Cross-build from the repository root with make -f tooling/windows.mk -j8
WIN := work/win64
PREFIX := $(WIN)/prefix
INC := $(PREFIX)/include
CXX := x86_64-w64-mingw32-g++
RC := x86_64-w64-mingw32-windres
OBJ := $(patsubst src/%.cpp,$(WIN)/obj/%.o,$(wildcard src/*.cpp))
CPPFLAGS := -Isrc -Iwork/banks -isystem $(INC) -isystem $(INC)/SDL2 -isystem $(INC)/opus -isystem $(INC)/freetype2 \
            -DWIN32_LEAN_AND_MEAN -DNOMINMAX -DSDL_MAIN_HANDLED -DPNG_STATIC -DLZMA_API_STATIC -D_WIN32_WINNT=0x0A00
CXXFLAGS := -std=c++20 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -pthread
LDLIBS := -L$(PREFIX)/lib -lSDL2 -lfreetype -lpng16 -lz -llzma -lopusfile -lopus -logg \
          -lwinhttp -lbcrypt -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32
LDFLAGS := -static -pthread -mwindows -s -Wl,--stack,8388608,--gc-sections,--no-insert-timestamp
.PHONY: all windows-package
all: outputs/Slipstream.exe
windows-package: outputs/Slipstream.exe
	python3 -B tooling/win_package.py
$(WIN)/dependencies.stamp: tooling/win_deps.py
	python3 -B $<
work/banks/samples.inc: tooling/pack.py $(wildcard assets/*.bin assets/band/*.pcm assets/audio/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B tooling/pack.py work/banks
$(WIN)/obj/%.o: src/%.cpp tooling/windows.mk $(WIN)/dependencies.stamp work/banks/samples.inc
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(WIN)/obj/main.o: assets/Slipstream.png
$(WIN)/obj/suit.o: assets/sova.motion
$(WIN)/obj/room.o: assets/aurelia.xz assets/rookfall.png
$(WIN)/obj/runner.o: assets/runner.bin
$(WIN)/obj/render.o: assets/press.png
$(WIN)/obj/ui.o: assets/mono.ttf assets/display.ttf
$(WIN)/Slipstream.ico: assets/Slipstream.png tooling/win_icon.py
	@mkdir -p $(@D)
	python3 -B tooling/win_icon.py $< $@
$(WIN)/app.o: tooling/windows.rc $(WIN)/Slipstream.ico
	$(RC) -i $< -o $@
outputs/Slipstream.exe: $(OBJ) $(WIN)/app.o
	@mkdir -p outputs
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@.new
	mv -f $@.new $@
-include $(OBJ:.o=.d)
