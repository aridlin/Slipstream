CXX ?= g++
PKGS = sdl2 epoxy freetype2 libpng
CPPFLAGS += -Isrc $(shell pkg-config --cflags $(PKGS))
CXXFLAGS += -std=c++20 -O2 -Wall -Wextra -Wpedantic
LDLIBS += $(shell pkg-config --libs $(PKGS))
OBJECTS = $(patsubst src/%.cpp,work/obj/%.o,$(wildcard src/*.cpp))
outputs/Slipstream: $(OBJECTS)
	@mkdir -p outputs
	$(CXX) $(OBJECTS) $(LDLIBS) -o $@.new
	mv -f $@.new $@
work/obj/%.o: src/%.cpp $(wildcard src/*.hpp)
	@mkdir -p work/obj
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
work/obj/render.o: assets/press.png assets/rig.bin assets/airframes.bin
work/obj/runner.o: assets/runner.bin
work/obj/suit.o: src/helm.inc src/talons.inc src/falcon.inc
work/obj/carrier.o: assets/transport.bin
work/obj/threats.o: assets/threats.bin
work/obj/music.o: $(wildcard assets/band/*.pcm)
work/obj/sound.o: $(wildcard assets/audio/*.pcm)
work/obj/ui.o: assets/mono.ttf assets/display.ttf
work/combat: tests/combat.cpp work/obj/flight.o work/obj/combat.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/score: tests/score.cpp work/obj/music.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/check: tests/check.cpp work/obj/flight.o work/obj/combat.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/campaign: tests/campaign.cpp work/obj/flight.o work/obj/combat.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/pilot: tests/pilot.cpp work/obj/flight.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
.PHONY: test
test: outputs/Slipstream work/check work/pilot work/score work/campaign work/combat
	work/combat
	work/campaign 1 0 work/stage
	work/score
	work/check
	work/pilot 1 1 work/run
	outputs/Slipstream --verify work/run-1-2.txt --seed 1 --difficulty 2
	outputs/Slipstream --verify campaign
	outputs/Slipstream --verify runner
