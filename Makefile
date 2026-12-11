#
# Makefile for the BM7800 kernel image (Raspberry Pi 4 and 5, 64-bit).
#
# Run ./make_all.sh pi4 or ./make_all.sh pi5 once first; it fetches/builds
# circle-stdlib and then compiles the kernel:
#   pi4 -> kernel8-rpi4.img (with armstub8-rpi4.bin)
#   pi5 -> kernel_2712.img
# ./build_sdcard.sh stages everything for the SD card in build/sdcard.
#

ROOT := $(CURDIR)

ifeq ($(wildcard third_party/circle-stdlib/Config.mk),)
$(error circle-stdlib is not configured. Run ./make_all.sh pi4 or ./make_all.sh pi5 first)
endif

include third_party/circle-stdlib/Config.mk
include $(CIRCLEHOME)/Config.mk

ifeq ($(filter 4 5,$(RASPPI)),)
$(error BM7800 supports Raspberry Pi 4 and 5 only (RASPPI=$(RASPPI)))
endif

BM7800_VERSION ?= $(shell sh tools/version.sh --semver)
BM7800_GIT ?= $(shell sh tools/version.sh --git)

PRO_DIR := third_party/prosystem
include src/port/bm7800.mk

BUILD := build
PRO_OBJS := $(addprefix $(BUILD)/prosystem/,$(PROSYSTEM_CORE_SRCS:.c=.o))
PRO_LIB := $(BUILD)/libprosystem.a
.DEFAULT_GOAL :=

OBJS = src/main.o src/kernel.o src/logging.o src/options.o src/gamepad_profiles.o \
       src/port/platform.o src/port/input.o src/port/osd.o src/port/fswrap.o \
       src/sdcard/sd_fs_fatfs.o src/sdcard/sd_fs_file.o \
       src/av/video.o src/av/sound.o src/av/hdmisound.o src/av/scaler.o \
       src/kms/common/filter.o src/kms/common/modes.o \
       src/v3d/gpu.o src/v3d/draw.o src/v3d/crt.o src/v3d/shaders.o

ifeq ($(RASPPI),4)
OBJS += src/kms/pi4/dlist.o src/kms/pi4/hvs.o src/kms/pi4/display.o \
        src/kms/pi4/phy.o src/kms/pi4/modeset.o
else
OBJS += src/kms/pi5/dlist.o src/kms/pi5/hvs.o src/kms/pi5/display.o \
        src/kms/pi5/phy.o src/kms/pi5/modeset.o \
        src/pi45/board.o src/pi45/fan.o
endif

# Smooth scaling and the ARM CRT fallback benefit heavily from -O3 auto-vectorization.
src/av/scaler.o: OPTIMIZE = -O3

include $(CIRCLEHOME)/Rules.mk

INCLUDE := $(CIRCLE_STDLIB_INCLUDES) $(INCLUDE) -I $(CIRCLEHOME)/addon/fatfs

# See src/port/fswrap.c
LDFLAGS += --wrap=stat

VERSION_DEFINES = -DBM7800_VERSION=\"$(BM7800_VERSION)\" \
                  -DBM7800_GIT=\"$(BM7800_GIT)\"
CFLAGS += $(VERSION_DEFINES)
CPPFLAGS += $(VERSION_DEFINES)

# Port C files include ProSystem headers.
src/port/%.o src/port/%.d: CFLAGS += -I src/port -I $(PRO_DIR)/core -I $(PRO_DIR)/bupboop

# ProSystem + BupBoop core compiled into build/libprosystem.a.
PRO_CFLAGS = -I $(PRO_DIR)/core -I $(PRO_DIR)/bupboop -O3 -w

$(BUILD)/prosystem/%.o: $(PRO_DIR)/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    $<"
	@$(CC) $(CFLAGS) $(PRO_CFLAGS) $(C_STANDARD) -c -o $@ $<

$(PRO_LIB): $(PRO_OBJS)
	@echo "  AR    $@"
	@rm -f $@
	@$(AR) cr $@ $(PRO_OBJS)

$(TARGET).img: $(PRO_LIB)

LIBS := $(PRO_LIB) \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libm.a \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libc.a \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libcirclenewlib.a \
	$(CIRCLEHOME)/addon/SDCard/libsdcard.a \
	$(CIRCLEHOME)/lib/usb/libusb.a \
	$(CIRCLEHOME)/lib/input/libinput.a \
	$(CIRCLEHOME)/addon/fatfs/libfatfs.a \
	$(CIRCLEHOME)/lib/fs/libfs.a \
	$(CIRCLEHOME)/lib/sound/libsound.a \
	$(CIRCLEHOME)/lib/sched/libsched.a \
	$(CIRCLEHOME)/lib/libcircle.a

EXTRACLEAN += $(OBJS) src/*.o src/*.d src/port/*.d src/sdcard/*.d \
              src/av/*.o src/av/*.d src/kms/common/*.o src/kms/common/*.d \
              src/kms/pi4/*.o src/kms/pi4/*.d \
              src/kms/pi5/*.o src/kms/pi5/*.d src/v3d/*.o src/v3d/*.d \
              src/pi45/*.o src/pi45/*.d

.PHONY: distclean

distclean: clean
	rm -rf $(BUILD)

-include $(DEPS)
