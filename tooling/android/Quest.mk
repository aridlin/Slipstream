include $(ROOT)/tooling/android/native.mk
FLAGS += -DSLIPSTREAM_PLAYTEST -DSLIPSTREAM_VR -DSLIPSTREAM_QUEST -Iprefab/modules/headers/include
SYSTEM += jni/arm64-v8a/libopenxr_loader.so
.PHONY: base
base: $(filter-out obj/main.o,$(OBJECTS)) $(LIB)/libSDL2.so

