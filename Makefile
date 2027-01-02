CXX ?= g++
PKGS = sdl2 epoxy freetype2 libpng liblzma opusfile
CPPFLAGS += $(shell pkg-config --cflags libcurl) -Isrc -Iwork/banks $(shell pkg-config --cflags $(PKGS))
CXXFLAGS += -std=c++20 -Os -ffunction-sections -fdata-sections -pthread -Wall -Wextra -Wpedantic
LDLIBS += -pthread -ldl -Wl,--gc-sections -s $(shell pkg-config --libs $(PKGS))
OBJECTS = $(patsubst src/%.cpp,work/obj/%.o,$(wildcard src/*.cpp))
outputs/Slipstream: $(OBJECTS)
	@mkdir -p outputs
	$(CXX) $(OBJECTS) $(LDLIBS) -o $@.new
	mv -f $@.new $@
work/obj/%.o: src/%.cpp $(wildcard src/*.hpp) src/stunt.inc src/salvage.inc src/style.inc
	@mkdir -p work/obj
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
work/banks/samples.inc: tooling/pack.py $(wildcard assets/*.bin assets/band/*.pcm assets/audio/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B tooling/pack.py work/banks
work/obj/packed.o work/obj/music.o work/obj/sound.o work/obj/render.o work/obj/threats.o work/obj/carrier.o: work/banks/samples.inc
work/obj/render.o: src/thermal_render.inc src/echo_visual.inc src/refuel_render.inc src/fracture_render.inc src/itemgeometry.hpp src/weather.inc assets/press.png assets/rig.bin assets/airframes.bin
work/obj/room.o: src/simulation.inc assets/aurelia.xz assets/rookfall.png
work/obj/runner.o: assets/runner.bin
work/obj/combat.o: src/echo.inc src/raids.inc src/pursuit.inc src/boarding.inc src/crew.inc src/lift.inc src/convoy.inc src/missile.inc src/salvage.inc src/primary.inc src/heavy.inc src/cathedral.inc
work/obj/flight.o: src/thermal.inc src/airbattle.inc src/refuel.inc src/fracture.inc src/crossing.inc src/panel.inc src/climbing.inc src/airflow.inc
work/obj/suit.o: src/wingsuit.inc src/newguns.inc src/doublebarrel.inc src/katana.inc
work/obj/threats.o: src/gunship.inc src/heavymodels.inc src/coredeck.inc
work/obj/terminal.o: src/rookpanel.inc
work/boss work/obj/main.o: src/siegetest.inc
work/obj/main.o: src/briefing.inc src/slots.inc src/gamepad.inc src/school.inc src/wardrobe.inc src/crewtest.inc src/firstreadtest.inc src/echotest.inc src/rigtest.inc src/thermaltest.inc src/acetest.inc src/depthtest.inc
work/obj/main.o: src/trial.inc src/reel.inc src/reel_export.inc src/reeltest.inc src/plannertest.inc src/planner.inc src/distance.inc src/journeytest.inc src/portraittest.inc src/stunttest.inc src/refuelflight.inc src/online.inc src/crossingtest.inc src/touch.inc src/console.inc src/settings.inc src/checkpoint.inc src/bank.inc src/rewindtest.inc src/damagetest.inc src/supplytest.inc src/atmtest.inc assets/Slipstream.png
work/obj/suit.o: assets/sova.motion src/opening.inc src/portal.inc src/salvageWeapon.inc src/helm.inc src/talons.inc src/falcon.inc
work/obj/carrier.o: src/beacon.inc assets/transport.bin
work/obj/threats.o: src/airbattle_render.inc src/arrival.inc src/blast.inc src/gunship.inc src/itemgeometry.hpp assets/threats.bin
work/obj/flight.o: src/blackout.inc
work/obj/render.o: src/blackout_render.inc
work/obj/sound.o: src/replay.hpp src/blackout_audio.inc src/incoming_audio.inc src/echo_audio.inc
work/obj/music.o: $(wildcard assets/band/*.pcm)
work/obj/sound.o: $(wildcard assets/audio/*.pcm)
work/obj/ui.o: src/briefing_ui.inc src/slots_ui.inc src/gamepad_ui.inc src/school_ui.inc src/wardrobe_ui.inc src/trial_ui.inc src/reel_ui.inc src/planner_ui.inc src/room_ui.inc assets/mono.ttf assets/display.ttf
work/refuel work/stunt work/lift work/journey work/collision work/combat work/recovery work/panel work/boss: work/%: tests/%.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter-out %.inc,$^) -o $@
work/supplies: tests/supplies.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/blackout: tests/blackout.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/locomotion work/traversal: work/%: tests/%.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/jobcheck: tests/contracts.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/telemetry: tests/telemetry.cpp src/telemetry.cpp $(wildcard src/*.hpp)
	@mkdir -p work
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_TELEMETRY_TEST tests/telemetry.cpp src/telemetry.cpp -o $@
work/dialogue: tests/dialogue.cpp src/dialogue.hpp src/dialogue_mix.hpp src/dialogue_pcm.hpp
	@mkdir -p work
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
work/obj/sound.o: src/airbattle_audio.inc src/steps_audio.inc src/air_audio.inc src/weapon_audio.inc src/stress_audio.inc
work/sortie work/audition: work/%: tests/%.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o work/obj/music.o work/obj/packed.o work/obj/sound.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter-out work/obj/sound.o,$^) $(LDLIBS) -o $@
work/lessons work/tempest work/thermal work/loadout work/echo work/engine work/airbattle work/crossing work/fracture: work/%: tests/%.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
MIX_DEPS = work/obj/sound.o work/obj/music.o work/obj/packed.o work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
work/audio_device work/lift_audio work/ace work/echo_audio work/airbattle_audio work/incoming_audio work/air_audio work/hull_audio work/school_sound work/movement_audio: work/%: tests/%.cpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter-out work/obj/sound.o,$^) $(LDLIBS) -o $@
work/school_mix: tests/school_mix.cpp tests/lessons.cpp src/school.hpp src/lessons.hpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter-out work/obj/sound.o,$(MIX_DEPS)) $(LDLIBS) -o $@

.PHONY: listen-school
listen-school: work/school_mix
	mkdir -p work/listen-school
	work/school_mix work/listen-school
	python3 -B tooling/school_mix.py work/listen-school

work/score_dynamics: tests/score_dynamics.cpp src/sound.cpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter-out work/obj/sound.o,$(MIX_DEPS)) $(LDLIBS) -o $@
work/score_flight: tests/score_flight.cpp tests/campaign.cpp src/sound.cpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter-out work/obj/sound.o,$(MIX_DEPS)) $(LDLIBS) -o $@
work/comfort: tests/comfort.cpp src/sound.cpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter-out work/obj/sound.o,$(MIX_DEPS)) $(LDLIBS) -o $@
work/replay_sound: tests/replay_sound.cpp src/sound.cpp src/replay.hpp src/reel.hpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter-out work/obj/sound.o,$(MIX_DEPS)) $(LDLIBS) -o $@
work/sfx: tests/audio.cpp $(MIX_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter-out work/obj/sound.o,$^) $(LDLIBS) -o $@
work/score: tests/score.cpp work/obj/music.o work/obj/packed.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ $(LDLIBS) -o $@
work/check: tests/check.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/replay: tests/replay.cpp tests/campaign.cpp src/replay.hpp src/rewind.hpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/replay.cpp $(filter %.o,$^) -o $@
work/campaign: tests/campaign.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
work/pilot: tests/pilot.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
.PHONY: test-rooms work/rooms test-endless
test-endless: work/campaign
	work/campaign --custom
	@set -e; for day in 0 20819; do for route in 0 1 2; do work/campaign --endless $$day $$route; work/campaign --peaceful $$day $$route; done; done

test-rooms: outputs/Slipstream
	python3 -B tooling/rooms/test_rooms.py
	python3 -B tooling/rooms/check_game.py
	python3 -B tooling/rooms/check_sections.py
work/section_room: tests/section_room.cpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -ldl -o $@
work/rooms: tests/rooms.cpp $(filter-out work/obj/main.o,$(OBJECTS))
	@test -n "$(TEST_ROOM_URL)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) '-DSLIPSTREAM_ROOM_URL="$(TEST_ROOM_URL)"' $^ $(LDLIBS) -o $@
# Standalone offline builds keep test saves and unfinished runs out of release profiles.
PLAYTEST_OBJECTS = $(patsubst src/%.cpp,work/playtest/%.o,$(wildcard src/*.cpp))
-include $(PLAYTEST_OBJECTS:.o=.d)
work/playtest/%.o: src/%.cpp work/banks/samples.inc $(wildcard assets/*.bin assets/*.png assets/*.xz assets/*.motion assets/*.ttf)
	@mkdir -p work/playtest
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_PLAYTEST -MMD -MP -c $< -o $@
outputs/Slipstream-playtest: $(PLAYTEST_OBJECTS)
	@mkdir -p outputs
	$(CXX) $^ $(LDLIBS) -o $@.new
	mv -f $@.new $@

# Linux offscreen export check. Run with an explicit secondary output directory.
work/replay_export: tests/replay_export.cpp src/replay_export.hpp
	@mkdir -p work
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
.PHONY: test-ghost
test-ghost: work/trial work/trial_routes
	mkdir -p work/cards
	work/trial_routes work/cards
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/trial send work/cards/stunt.slip
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/trial race work/cards/stunt.slip work/cards/Flight-7.slip
work/trial_routes: tests/trial_routes.cpp tests/campaign.cpp src/flight.hpp src/replay.hpp src/trial.hpp work/obj/flight.o work/obj/combat.o work/obj/arrivals.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/trial_routes.cpp $(filter %.o,$^) -o $@
work/trial: tests/trial.cpp tests/campaign.cpp $(PLAYTEST_OBJECTS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_PLAYTEST tests/trial.cpp $(filter-out work/playtest/main.o,$(PLAYTEST_OBJECTS)) $(LDLIBS) -o $@
work/flight_radio: tests/flight_radio.cpp $(filter-out work/obj/main.o,$(OBJECTS)) work/obj/main.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter-out work/obj/main.o work/obj/sound.o,$^) $(LDLIBS) -o $@
work/briefing work/slots work/school work/gamepad work/wardrobe: work/%: tests/%.cpp $(PLAYTEST_OBJECTS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_PLAYTEST $< $(filter-out work/playtest/main.o,$(PLAYTEST_OBJECTS)) $(LDLIBS) -o $@
work/suit_mesh: tests/suit_mesh.cpp work/obj/suit.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDLIBS) -o $@

.PHONY: test-pilots
work/briefing work/gamepad work/school work/slots: tests/virtual_pad.hpp
.PHONY: test-briefing
test-briefing: work/briefing
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/briefing
.PHONY: test-slots
test-slots: work/slots
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/slots
	python3 -B tests/slots_boot.py
work/school work/briefing: tests/lessons.cpp
.PHONY: test-school
test-school: test-briefing work/school work/school_sound work/lessons
	work/lessons
	work/school_sound
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/school

test-pilots: work/suit_mesh work/gamepad work/wardrobe work/flight_radio
	work/suit_mesh
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/wardrobe
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/gamepad
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/flight_radio

.PHONY: listen-radio
listen-radio: work/flight_radio
	mkdir -p work/listen/radio/dry work/listen/radio/live
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/flight_radio work/listen/radio/take
	@set -e; for cue in jump pulse; do \
		mv work/listen/radio/take-$$cue-dry.f32 work/listen/radio/dry/$$cue.f32; \
		mv work/listen/radio/take-$$cue-radio.f32 work/listen/radio/live/$$cue.f32; \
	done
	python3 -B tooling/listen.py work/listen/radio/dry work/listen/radio/live work/listen/radio/compare

work/replay_movie: tests/replay_movie.cpp tests/campaign.cpp $(PLAYTEST_OBJECTS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_PLAYTEST tests/replay_movie.cpp $(filter-out work/playtest/main.o,$(PLAYTEST_OBJECTS)) $(LDLIBS) -o $@

.PHONY: test-cargo
# Generate the regular medium convoy, then take the falling shortcut on Flight 10.
# Run separately from 'test' as both use the same stage tape filenames.
test-cargo: outputs/Slipstream work/campaign
	work/campaign 1 1 work/stage
	xz -dc tests/cargo-1.txt.xz > work/stage-10.txt
	outputs/Slipstream --verify cargo --difficulty 1 --portrait

.PHONY: test
test: outputs/Slipstream work/score_dynamics work/score_flight work/comfort work/replay work/replay_sound work/tempest work/thermal work/loadout work/echo work/engine work/airbattle work/audio_device work/lift_audio work/ace work/echo_audio work/airbattle_audio work/incoming_audio work/crossing work/refuel work/stunt work/fracture work/air_audio work/hull_audio work/movement_audio work/collision work/dialogue work/check work/pilot work/score work/sfx work/campaign work/combat work/recovery work/panel work/boss work/jobcheck work/telemetry work/locomotion work/traversal work/supplies work/lift work/journey work/blackout
	python3 -B tooling/test_verify_assets.py
	work/crossing
	work/airbattle
	work/airbattle_audio
	work/replay
	work/replay_sound
	work/comfort
	work/score_dynamics
	work/score_flight
	work/tempest
	work/thermal
	work/ace
	work/audio_device
	work/lift_audio
	work/loadout
	work/echo
	work/echo_audio
	work/incoming_audio
	work/fracture
	work/engine
	work/air_audio
	work/hull_audio
	work/movement_audio
	work/blackout
	work/lift
	work/journey
	work/supplies
	work/locomotion
	work/traversal
	work/collision
	work/telemetry
	work/jobcheck
	work/refuel
	work/stunt
	work/combat
	work/recovery
	work/panel
	work/boss
	work/campaign 1 0 work/stage
	work/campaign 1 1
	work/campaign 1 2
	work/score
	work/sfx
	work/dialogue
	work/check
	work/pilot 1 1 work/run
	outputs/Slipstream --verify work/run-1-2.txt --seed 1 --difficulty 2
	outputs/Slipstream --verify campaign
	outputs/Slipstream --verify runner
	outputs/Slipstream --verify checkpoint
	outputs/Slipstream --verify ace
	outputs/Slipstream --verify thermal
	outputs/Slipstream --verify rigs
	outputs/Slipstream --verify echo
	outputs/Slipstream --verify rewind
	outputs/Slipstream --verify damage
	outputs/Slipstream --verify supplies
	outputs/Slipstream --verify atm
	outputs/Slipstream --verify opening
	outputs/Slipstream --verify black-sun
	outputs/Slipstream --verify crossing
	outputs/Slipstream --verify journey
	outputs/Slipstream --verify tempest
	outputs/Slipstream --verify depth
	outputs/Slipstream --verify planner
	outputs/Slipstream --verify reel
	outputs/Slipstream --verify portrait
	outputs/Slipstream --verify firstread
	outputs/Slipstream --verify intro
	outputs/Slipstream --verify crew
	outputs/Slipstream --portrait --verify crew
	outputs/Slipstream --verify tanker
	outputs/Slipstream --verify cathedral

PREFIX ?= /usr/local
.PHONY: install
install: outputs/Slipstream
	install -Dm755 $< "$(DESTDIR)$(PREFIX)/bin/Slipstream"
	install -Dm644 -t "$(DESTDIR)$(PREFIX)/share/doc/Slipstream/assets/audio" assets/audio/*.txt
	install -Dm644 -t "$(DESTDIR)$(PREFIX)/share/doc/Slipstream/assets/band" assets/band/*.txt
	install -Dm644 assets/Slipstream.png "$(DESTDIR)$(PREFIX)/share/icons/hicolor/256x256/apps/Slipstream.png"
	install -Dm644 assets/Slipstream.desktop "$(DESTDIR)$(PREFIX)/share/applications/Slipstream.desktop"

work/room_client: tests/room_client.cpp tests/lift_client.inc src/console.inc src/crewtest.inc tests/campaign.cpp src/main.cpp src/online.inc src/online.hpp $(filter-out work/obj/main.o,$(OBJECTS))
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(filter %.o,$^) $(LDLIBS) -o $@
work/lan_client: tests/room_client.cpp tests/lift_client.inc tests/campaign.cpp $(PLAYTEST_OBJECTS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DSLIPSTREAM_PLAYTEST $< $(filter-out work/playtest/main.o,$(PLAYTEST_OBJECTS)) $(LDLIBS) -o $@
.PHONY: test-room-lan
test-room-lan: work/lan_client outputs/Slipstream-playtest
	python3 -B tooling/rooms/test_lan.py
	SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SLIPSTREAM_LAN_ROOM=127.0.0.1:38609 outputs/Slipstream-playtest --verify portrait
	SLIPSTREAM_TEST_LAN=1 python3 -B tooling/rooms/check_lift.py
.PHONY: test-sprint
test-sprint: work/room_client
	python3 -B tooling/rooms/check_sprint.py
test-room-network: work/room_client
	python3 -B tooling/rooms/check_network.py
.PHONY: test-room-network test-room-reconnect test-room-lift
test-room-reconnect: work/room_client
	python3 -B tooling/rooms/check_reconnect.py
test-room-lift: work/room_client
	python3 -B tooling/rooms/check_lift.py

# Standalone SteamVR target. Plain desktop, mobile and web have no OpenVR dependency.
VR_OBJECTS = $(patsubst src/%.cpp,work/steamvr/%.o,$(wildcard src/*.cpp))
VR_FLAGS = -DSLIPSTREAM_PLAYTEST -DSLIPSTREAM_VR -Iwork/openvr
VR_LIBS = -Lwork/openvr -lopenvr_api -Wl,-rpath,'$$ORIGIN'
-include $(VR_OBJECTS:.o=.d)
work/steamvr/%.o: src/%.cpp work/banks/samples.inc work/openvr/openvr.h $(wildcard assets/*.bin assets/*.png assets/*.xz assets/*.motion assets/*.ttf)
	@mkdir -p work/steamvr
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(VR_FLAGS) -MMD -MP -c $< -o $@
outputs/Slipstream-VR: $(VR_OBJECTS) work/openvr/libopenvr_api.so
	@mkdir -p outputs
	cp work/openvr/libopenvr_api.so outputs/
	$(CXX) $(VR_OBJECTS) $(LDLIBS) $(VR_LIBS) -o $@
work/test-steamvr: tests/steamvr.cpp $(VR_OBJECTS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(VR_FLAGS) $< $(filter-out work/steamvr/main.o,$(VR_OBJECTS)) $(LDLIBS) $(VR_LIBS) -o $@
