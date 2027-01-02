# Linux offscreen OpenGL ES test with simulated OpenXR events.
include Makefile
QUEST_OBJECTS = $(filter-out work/quest-test/main.o,$(patsubst src/%.cpp,work/quest-test/%.o,$(wildcard src/*.cpp)))
QUEST_FLAGS = -DSLIPSTREAM_PLAYTEST -DSLIPSTREAM_VR -DSLIPSTREAM_QUEST -DSLIP_TEST_ES -DGL_GLEXT_PROTOTYPES
-include $(QUEST_OBJECTS:.o=.d)
work/quest-test/%.o: src/%.cpp work/banks/samples.inc gles.mk
	@mkdir -p work/quest-test
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(QUEST_FLAGS) -MMD -MP -c $< -o $@
work/test-quest: tests/quest.cpp tests/xr_mock.inc $(QUEST_OBJECTS) src/questflight.hpp src/main.cpp $(wildcard src/*.inc src/*.hpp)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(QUEST_FLAGS) -Wno-missing-field-initializers $< $(QUEST_OBJECTS) $(LDLIBS) -lGLESv2 -lEGL -lopenxr_loader -o $@
