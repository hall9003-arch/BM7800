#
# fbneo_arcade.mk - Arcade-Only FinalBurn Neo driver, CPU, and device list.
#
# Included after third_party/fbneo/src/burner/libretro/Makefile.common.
# Includes all 18 FBNeo arcade driver families (Capcom CPS-1/2/3, Neo Geo,
# Konami, Sega, Taito, Namco/Galaxian, Atari, Midway, Data East, Irem, Cave,
# Toaplan, Psikyo, PGM, PGM2, Pre-90s, Post-90s) while excluding home console
# driver directories to keep the bare-metal kernel lean and fast to boot.
#

# Override FBNEO_BURN_DRIVERS_DIRS from Makefile.common with Arcade-Only dirs.
FBNEO_BURN_DRIVERS_DIRS := $(ATARI_DIR) \
	$(CAPCOM_DIR) \
	$(CAVE_DIR) \
	$(CPS3_DIR) \
	$(DATAEAST_DIR) \
	$(GALAXIAN_DIR) \
	$(IREM_DIR) \
	$(KONAMI_DIR) \
	$(MIDWAY_DIR) \
	$(NEOGEO_DIR) \
	$(PGM_DIR) \
	$(PGM2_DIR) \
	$(PRE90S_DIR) \
	$(PSIKYO_DIR) \
	$(PST90S_DIR) \
	$(SEGA_DIR) \
	$(TAITO_DIR) \
	$(TOAPLAN_DIR) \
	$(FBNEO_BURN_DRIVERS_DIR)

FBNEO_BURN_DIRS := $(FBNEO_BURN_DEVICES_DIR) \
	$(FBNEO_BURN_SND_DIR) \
	$(FBNEO_BURN_DRIVERS_DIRS)

# Same core blacklist as FBNeo's Makefile.all, plus d_atari2600.cpp (console).
BURN_BLACKLIST += $(ADSP2100_CPU_DIR)/2100ops.c \
	$(ADSP2100_CPU_DIR)/2100dasm.cpp \
	$(ARM7_CPU_DIR)/arm7exec.c \
	$(ARM7_CPU_DIR)/arm7core.c \
	$(H6280_CPU_DIR)/tblh6280.c \
	$(HD6309_CPU_DIR)/6309tbl.c \
	$(HD6309_CPU_DIR)/6309ops.c \
	$(HMCS40_CPU_DIR)/hmcs40op.cpp \
	$(I386_CPU_DIR)/i386dasm.c \
	$(I386_CPU_DIR)/i386op16.c \
	$(I386_CPU_DIR)/i386op32.c \
	$(I386_CPU_DIR)/i386ops.c \
	$(I386_CPU_DIR)/i486ops.c \
	$(I386_CPU_DIR)/pentops.c \
	$(I386_CPU_DIR)/x87ops.c \
	$(M6502_CPU_DIR)/t65sc02.c \
	$(M6502_CPU_DIR)/t65c02.c \
	$(M6502_CPU_DIR)/tdeco16.c \
	$(M6502_CPU_DIR)/tn2a03.c \
	$(M6502_CPU_DIR)/t6502.c \
	$(M68K_CPU_DIR)/m68k_in.c \
	$(M68K_CPU_DIR)/m68kmake.c \
	$(M68K_CPU_DIR)/m68kfpu.c \
	$(M68K_CPU_DIR)/m68kdasm.c \
	$(NEC_CPU_DIR)/v25sfr.c \
	$(NEC_CPU_DIR)/v25instr.c \
	$(NEC_CPU_DIR)/necinstr.c \
	$(NEC_CPU_DIR)/i186.c \
	$(TMS34010_CPU_DIR)/34010fld.c \
	$(TMS34010_CPU_DIR)/34010gfx.c \
	$(TMS34010_CPU_DIR)/34010ops.c \
	$(TMS34010_CPU_DIR)/34010tbl.c \
	$(V60_CPU_DIR)/am.c \
	$(V60_CPU_DIR)/am1.c \
	$(V60_CPU_DIR)/am2.c \
	$(V60_CPU_DIR)/am3.c \
	$(V60_CPU_DIR)/op2.c \
	$(V60_CPU_DIR)/op3.c \
	$(V60_CPU_DIR)/op4.c \
	$(V60_CPU_DIR)/op5.c \
	$(V60_CPU_DIR)/op6.c \
	$(V60_CPU_DIR)/op7a.c \
	$(V60_CPU_DIR)/op12.c \
	$(V60_CPU_DIR)/optable.c \
	$(V60_CPU_DIR)/v60d.c \
	$(V60_CPU_DIR)/v60mem.c \
	$(KONAMI_CPU_DIR)/konamtbl.c \
	$(KONAMI_CPU_DIR)/konamops.c \
	$(M6800_CPU_DIR)/6800ops.c \
	$(M6800_CPU_DIR)/6800tbl.c \
	$(M6805_CPU_DIR)/6805ops.c \
	$(M6809_CPU_DIR)/6809ops.c \
	$(M6809_CPU_DIR)/6809tbl.c \
	$(FBNEO_CPU_DIR)/tms34010_intf.cpp \
	$(I8051_CPU_DIR)/mcs51ops.c \
	$(UPD7810_CPU_DIR)/7810ops.c \
	$(UPD7810_CPU_DIR)/7810tbl.c \
	$(I8X41_CPU_DIR)/8x41dasm.c \
	$(Z180_CPU_DIR)/z180xy.c \
	$(Z180_CPU_DIR)/z180fd.c \
	$(Z180_CPU_DIR)/z180op.c \
	$(Z180_CPU_DIR)/z180ed.c \
	$(Z180_CPU_DIR)/z180dd.c \
	$(Z180_CPU_DIR)/z180cb.c \
	$(T11_CPU_DIR)/t11ops.c \
	$(T11_CPU_DIR)/t11table.c \
	$(TLCS900_CPU_DIR)/900tbl.c \
	$(FBNEO_CPU_DIR)/c68000_intf.cpp \
	$(FBNEO_BURNER_DIR)/wave_writer.cpp \
	$(FBNEO_BURNER_DIR)/sshot.cpp \
	$(FBNEO_BURNER_DIR)/cong.cpp \
	$(FBNEO_BURNER_DIR)/image.cpp \
	$(FBNEO_BURNER_DIR)/misc.cpp \
	$(FBNEO_BURNER_DIR)/state.cpp \
	$(FBNEO_BURNER_DIR)/gami.cpp \
	$(FBNEO_BURNER_DIR)/gamc.cpp \
	$(FBNEO_BURNER_DIR)/dynhuff.cpp \
	$(FBNEO_BURNER_DIR)/luaengine.cpp \
	$(FBNEO_BURNER_DIR)/luasav.cpp \
	$(CAPCOM_DIR)/ctv_make.cpp \
	$(PGM_DIR)/pgm_sprite_create.cpp \
	$(FBNEO_INTERFACE_DIR)/audio/aud_interface.cpp \
	$(ATARI_DIR)/WHATSNEW.txt.cpp \
	$(ATARI_DIR)/d_atari2600.cpp

SOURCES_CXX += $(FBNEO_BURN_DIR)/burn_bitmap.cpp \
	$(FBNEO_BURN_DIR)/burn_led.cpp \
	$(FBNEO_BURN_DIR)/burn_pal.cpp \
	$(FBNEO_BURN_DIR)/burn_sha1.cpp \
	$(FBNEO_BURN_DIR)/burn_shift.cpp \
	$(FBNEO_BURN_DIR)/burn_hdd.cpp \
	$(FBNEO_BURN_DIR)/tilemap_generic.cpp \
	$(FBNEO_BURN_DIR)/tiles_generic.cpp \
	$(FBNEO_BURN_DIR)/vector.cpp \
	$(FBNEO_BURNER_DIR)/cdlist.cpp

FBNEO_SRC_DIRS := $(FBNEO_CPU_DIRS) $(FBNEO_BURN_DIRS)

SOURCES_C   += $(filter-out $(BURN_BLACKLIST),$(foreach dir,$(FBNEO_SRC_DIRS),$(wildcard $(dir)/*.c)))
SOURCES_CXX += $(filter-out $(BURN_BLACKLIST),$(foreach dir,$(FBNEO_SRC_DIRS),$(wildcard $(dir)/*.cpp)))

# Always ensure generated m68kops.c is included even on the first clean build
# (before the wildcard above could see it if generate-files hadn't run yet).
ifeq ($(filter $(M68K_CPU_DIR)/m68kops.c,$(SOURCES_C)),)
SOURCES_C += $(M68K_CPU_DIR)/m68kops.c
endif

FBNEO_ARCADE_DEFINES := \
	-DSUPPORT_SPLIT_DRIVER \
	-DBUILD_ASTROHOME \
	-DBUILD_ATARI \
	-DBUILD_CAPCOM \
	-DBUILD_CAVE \
	-DBUILD_CPS3 \
	-DBUILD_DATAEAST \
	-DBUILD_GALAXIAN \
	-DBUILD_IREM \
	-DBUILD_KONAMI \
	-DBUILD_MIDWAY \
	-DBUILD_NEOGEO \
	-DBUILD_PGM \
	-DBUILD_PGM2 \
	-DBUILD_PRE90S \
	-DBUILD_PSIKYO \
	-DBUILD_PST90S \
	-DBUILD_SEGA \
	-DBUILD_TAITO \
	-DBUILD_TOAPLAN
