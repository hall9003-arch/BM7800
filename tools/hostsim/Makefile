#
# PC unit tests for BM7800 (ProSystem A78/Bankset/XM core + input + OSD helpers).
#

ROOT := ../..
PRO  := $(ROOT)/third_party/prosystem
CC   ?= cc
CFLAGS := -std=gnu99 -Wall -Wextra -Wno-unused-parameter -O2 \
          -I$(ROOT)/src -I$(ROOT)/src/port -I$(PRO)/core -I$(PRO)/bupboop \
          -DBM7800_VERSION=\"0.1.0\" -DBM7800_GIT=\"test\"

CORE_SRCS := \
	$(PRO)/core/Bios.c \
	$(PRO)/core/BupChip.c \
	$(PRO)/core/Cartridge.c \
	$(PRO)/core/Database.c \
	$(PRO)/core/Hash.c \
	$(PRO)/core/Maria.c \
	$(PRO)/core/Memory.c \
	$(PRO)/core/Palette.c \
	$(PRO)/core/Pokey.c \
	$(PRO)/core/ProSystem.c \
	$(PRO)/core/Region.c \
	$(PRO)/core/Riot.c \
	$(PRO)/core/Sally.c \
	$(PRO)/core/Tia.c \
	$(PRO)/bupboop/coretone/channel.c \
	$(PRO)/bupboop/coretone/coretone.c \
	$(PRO)/bupboop/coretone/music.c \
	$(PRO)/bupboop/coretone/sample.c

TEST_SRCS := \
	bm7800_test.c \
	$(ROOT)/src/port/input.c \
	$(ROOT)/src/port/osd.c \
	$(ROOT)/src/bootmenu/bootmenu_config.c

all: bm7800_test

bm7800_test: $(TEST_SRCS) $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRCS) $(CORE_SRCS) -lm

test: bm7800_test
	./bm7800_test

clean:
	rm -f bm7800_test

.PHONY: all test clean
