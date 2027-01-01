HERE := $(ROOT)/tooling/web
PORTS := -sUSE_SDL=2 -sUSE_FREETYPE=1 -sUSE_LIBPNG=1
FLAGS := -std=c++20 -O2 -fexceptions -fdata-sections -ffunction-sections -MMD -MP \
         -I$(ROOT)/src -I$(HERE) -Iwork/banks -isystem prefix/include $(PORTS)
LINK := -O2 -fexceptions -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
        -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=8388608 \
        -sENVIRONMENT=web -sEXIT_RUNTIME=0 -sFORCE_FILESYSTEM=1 -sWASM_ASYNC_COMPILATION=1
LIBS := prefix/lib/liblzma.a prefix/lib/librook_opusfile.a prefix/lib/libopus.a prefix/lib/libogg.a
SOURCE := $(wildcard $(ROOT)/src/*.cpp)
OBJECTS := $(patsubst $(ROOT)/src/%.cpp,obj/%.o,$(SOURCE)) obj/embed.o

.PHONY: all
all: dist/index.html dist/slipstream.js

dist/index.html: $(HERE)/index.html $(ROOT)/src/telemetry.cpp
	@version=$$(sed -nE 's/^constexpr char build\[\] = "([0-9]+\.[0-9]+\.[0-9]+)";$$/\1/p' $(ROOT)/src/telemetry.cpp); \
	 test -n "$$version" && sed "s/@VERSION@/$$version/g" $< > $@

dist/slipstream.js: $(OBJECTS) $(LIBS)
	em++ $(LINK) $(OBJECTS) $(LIBS) $(PORTS) -o $@

work/banks/samples.inc: $(ROOT)/tooling/pack.py $(wildcard assets/*.bin assets/audio/*.pcm assets/band/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B $< work/banks

embed.cpp: $(HERE)/assets.py $(SOURCE) work/banks/samples.inc $(wildcard assets/*.png assets/*.xz assets/*.ttf assets/*.motion)
	python3 -B $< > $@.new && mv $@.new $@

obj/embed.o: embed.cpp
	em++ -std=c++20 -O2 -Wno-c++26-extensions -c $< -o $@

obj/%.o: $(ROOT)/src/%.cpp $(HERE)/web.mk | work/banks/samples.inc
	em++ $(FLAGS) -c $< -o $@

-include $(wildcard obj/*.d)
