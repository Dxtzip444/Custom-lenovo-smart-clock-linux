# Cross-build the clock face as a static binary (runs on Alpine's musl).
#   make LVGL=/path/to/lvgl          (LVGL v9.6: git clone -b v9.6.0 https://github.com/lvgl/lvgl)
LVGL    ?= $(HOME)/build/lvgl
CC      := aarch64-linux-gnu-gcc
CXX     := aarch64-linux-gnu-g++
AR      := aarch64-linux-gnu-ar
OUT     ?= build
CFLAGS  := -O2 -Wall -DLV_CONF_INCLUDE_SIMPLE -I. -I$(LVGL)
LDFLAGS := -static -lm

CXXFLAGS := $(CFLAGS) -std=c++17

# LVGL, including the ThorVG vector library (C++) for Lottie
LVGL_SRCS := $(shell find $(LVGL)/src -type f -name '*.c')
LVGL_CXX_SRCS := $(shell find $(LVGL)/src -type f -name '*.cpp')
LVGL_OBJS := $(patsubst $(LVGL)/%.c,$(OUT)/lvgl/%.o,$(LVGL_SRCS)) \
	     $(patsubst $(LVGL)/%.cpp,$(OUT)/lvgl/%.o,$(LVGL_CXX_SRCS))

$(OUT)/clockface: $(OUT)/main.o $(OUT)/liblvgl.a
	$(CXX) -o $@ $^ $(LDFLAGS)

$(OUT)/main.o: main.c lv_conf.h $(wildcard meteocons/*.json ha-icons/*.png)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OUT)/liblvgl.a: $(LVGL_OBJS)
	$(AR) rcs $@ $^

$(OUT)/lvgl/%.o: $(LVGL)/%.c lv_conf.h
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w -c -o $@ $<

$(OUT)/lvgl/%.o: $(LVGL)/%.cpp lv_conf.h
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -w -c -o $@ $<

clean:
	rm -rf $(OUT)

.PHONY: clean

# Use the same LVGL build as the Home Assistant face. Keep both executables.
standalone: $(OUT)/smartclock $(OUT)/nixie/.ready

$(OUT)/smartclock: $(OUT)/standalone.o $(OUT)/liblvgl.a
	$(CXX) -fopenmp -o $@ $^ $(LDFLAGS) -lpthread

# The moving faces draw most of the pixels themselves: tune for the clock's own Cortex-A35.
# OpenMP spreads the heavy ones over several cores, see standalone/crew.h.
$(OUT)/standalone.o $(OUT)/touch-test.o: CFLAGS += -O3 -mcpu=cortex-a35 -fopenmp

$(OUT)/standalone.o: standalone/main.c ../brightness.h $(wildcard standalone/*.h) lv_conf.h $(wildcard meteocons/*.json ha-icons/*.png)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OUT)/nixie/.ready: standalone/bake_nixie.c standalone/paint.h
	@mkdir -p $(dir $@)
	$(HOSTCC) -O3 -Wall -o $(OUT)/bake_nixie $< -lm
	$(OUT)/bake_nixie $(dir $@)
	@touch $@

# The artwork as it is on the clock, for the test and the preview: the fonts, the gallery's pictures and the baked tubes.
# Asked from the shell, as make's own path functions split a path that has spaces.
ART_OUT = $(shell mkdir -p $(OUT)/art && cd $(OUT)/art && pwd)/
$(OUT)/art/.ready: $(OUT)/nixie/.ready Makefile
	@mkdir -p $(dir $@)
	for d in fonts thumbs; do \
		ln -sfn "$(CURDIR)/../../standalone/overlay/usr/local/share/clock/$$d" $(dir $@)$$d; done
	ln -sfn ../nixie $(dir $@)nixie
	@touch $@

HOSTCC ?= cc
.PHONY: standalone

# Exercise real LVGL pointer events without using the framebuffer or a network.
# Four parts, which make -j runs side by side.
test-standalone: touch-part-0 touch-part-1 touch-part-2 touch-part-3
touch-part-%: $(OUT)/touch-test
	$(AARCH64_RUNNER) $< $*

$(OUT)/touch-test: $(OUT)/touch-test.o $(OUT)/liblvgl.a | $(OUT)/art/.ready
	$(CXX) -fopenmp -o $@ $^ $(LDFLAGS) -lpthread

$(OUT)/touch-test.o: standalone/test_touch.c standalone/main.c ../brightness.h $(wildcard standalone/*.h) lv_conf.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DART_DIR='"$(ART_OUT)"' -c -o $@ $<

AARCH64_RUNNER ?= qemu-aarch64-static
.PHONY: test-standalone

# Check what the listening faces measure. Needs nothing but a C compiler.
test-sound: standalone/test_sound.c standalone/sound.h standalone/paint.h
	@mkdir -p $(OUT)
	$(HOSTCC) -O2 -Wall -o $(OUT)/test_sound $< -lm
	$(OUT)/test_sound
.PHONY: test-sound

# The same for what the wild faces take out of a song: kick, snare, hats, tempo, stereo, chord and drops.
test-ears: standalone/test_ears.c standalone/test_sound.c standalone/ears.h standalone/sound.h standalone/paint.h
	@mkdir -p $(OUT)
	$(HOSTCC) -O2 -Wall -Wno-unused-function -o $(OUT)/test_ears $< -lm
	$(OUT)/test_ears
.PHONY: test-ears

# Render any face to images on the build host, no clock needed. See tools/preview_faces.py.
#   make LVGL=... HOSTOUT=... preview
HOSTOUT ?= $(OUT)-host
HOST_CFLAGS := -O2 -Wall -DLV_CONF_INCLUDE_SIMPLE -I. -I$(LVGL)
HOST_OBJS := $(patsubst $(LVGL)/%.c,$(HOSTOUT)/lvgl/%.o,$(LVGL_SRCS)) \
	     $(patsubst $(LVGL)/%.cpp,$(HOSTOUT)/lvgl/%.o,$(LVGL_CXX_SRCS))
ART ?= $(ART_OUT)
preview: $(HOSTOUT)/preview

$(HOSTOUT)/preview: $(HOSTOUT)/preview.o $(HOSTOUT)/liblvgl.a | $(OUT)/art/.ready
	$(HOSTCXX) -fopenmp -o $@ $^ -lm -lpthread

$(HOSTOUT)/preview.o: standalone/preview.c standalone/main.c ../brightness.h $(wildcard standalone/*.h) lv_conf.h
	@mkdir -p $(dir $@)
	$(HOSTCC) $(HOST_CFLAGS) -fopenmp -DART_DIR='"$(ART)"' -c -o $@ $<

$(HOSTOUT)/liblvgl.a: $(HOST_OBJS)
	@ar rcs $@ $^

$(HOSTOUT)/lvgl/%.o: $(LVGL)/%.c lv_conf.h
	@mkdir -p $(dir $@)
	@$(HOSTCC) $(HOST_CFLAGS) -w -c -o $@ $<

$(HOSTOUT)/lvgl/%.o: $(LVGL)/%.cpp lv_conf.h
	@mkdir -p $(dir $@)
	@$(HOSTCXX) $(HOST_CFLAGS) -std=c++17 -w -c -o $@ $<

HOSTCXX ?= g++
.PHONY: preview
