# Cross-build from the repository root with make -f tooling/windows.mk -j8
# Private offline build: make -f tooling/windows.mk PLAYTEST=1
WIN := work/win64
PREFIX := $(WIN)/prefix
INC := $(PREFIX)/include
CXX := x86_64-w64-mingw32-g++
RC := x86_64-w64-mingw32-windres
CPPFLAGS := -Isrc -Iwork/banks -isystem $(INC) -isystem $(INC)/SDL2 -isystem $(INC)/opus -isystem $(INC)/freetype2 \
            -DWIN32_LEAN_AND_MEAN -DNOMINMAX -DSDL_MAIN_HANDLED -DPNG_STATIC -DLZMA_API_STATIC -D_WIN32_WINNT=0x0A00
# Keep the release and the private playtest link inputs disjoint. Make
# does not otherwise rebuild a .o file when only a preprocessor flag changes.
ifeq ($(PLAYTEST),1)
ifeq ($(STEAMVR),1)
OBJDIR := $(WIN)/steamvr
OUT := outputs/Slipstream-VR.exe
CPPFLAGS += -DSLIPSTREAM_VR -Iwork/openvr
VR_DLL := work/openvr/openvr_api.dll
else
OBJDIR := $(WIN)/playtest
OUT := outputs/Slipstream-playtest.exe
endif
CPPFLAGS += -DSLIPSTREAM_PLAYTEST
PRIVATE_RC := -DSLIPSTREAM_PLAYTEST
else
OBJDIR := $(WIN)/obj
OUT := outputs/Slipstream.exe
endif
OBJ := $(patsubst src/%.cpp,$(OBJDIR)/%.o,$(wildcard src/*.cpp))
CXXFLAGS := -std=c++20 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -pthread
LDLIBS := -L$(PREFIX)/lib -lSDL2 -lfreetype -lpng16 -lz -llzma -lopusfile -lopus -logg \
          -lwinhttp -lbcrypt -lkernel32 -luser32 -lgdi32 -lwinmm -ldinput8 -ldxguid -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32
LDFLAGS := -static -pthread -mwindows -s -Wl,--stack,8388608,--gc-sections,--no-insert-timestamp
.PHONY: all windows-package
all: $(OUT)
ifeq ($(PLAYTEST),1)
windows-package:
	$(error Packaging is disabled for private playtests)
else
windows-package: outputs/Slipstream.exe
	python3 -B tooling/win_package.py
endif
$(WIN)/dependencies.stamp: tooling/win_deps.py
	python3 -B $<
work/banks/samples.inc: tooling/pack.py $(wildcard assets/*.bin assets/band/*.pcm assets/audio/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B tooling/pack.py work/banks
$(OBJDIR)/%.o: src/%.cpp tooling/windows.mk $(WIN)/dependencies.stamp work/banks/samples.inc
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(OBJDIR)/main.o: assets/Slipstream.png
$(OBJDIR)/suit.o: assets/sova.motion
$(OBJDIR)/room.o: assets/aurelia.xz assets/rookfall.png
ifneq ($(PLAYTEST),1)
$(OBJDIR)/runner.o: assets/runner.bin
endif
$(OBJDIR)/render.o: assets/press.png
$(OBJDIR)/ui.o: assets/mono.ttf assets/display.ttf
$(WIN)/Slipstream.ico: assets/Slipstream.png tooling/win_icon.py
	@mkdir -p $(@D)
	python3 -B tooling/win_icon.py $< $@
$(OBJDIR)/windows-res.o: tooling/windows.rc $(WIN)/Slipstream.ico
	@mkdir -p $(@D)
	$(RC) $(PRIVATE_RC) -i $< -o $@
$(OUT): $(OBJ) $(OBJDIR)/windows-res.o $(VR_DLL)
	@mkdir -p outputs
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@.new
	mv -f $@.new $@
ifneq ($(VR_DLL),)
	cp $(VR_DLL) outputs/
endif
-include $(OBJ:.o=.d)
