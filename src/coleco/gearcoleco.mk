#
# gearcoleco.mk - Gearcoleco C++11 core source list for BMColeco.
#

GEARCOLECO_C_SRCS := \
	miniz/miniz.c

GEARCOLECO_CXX_SRCS := \
	src/Adam.cpp \
	src/AdamMedia.cpp \
	src/AdamNet.cpp \
	src/GearcolecoCore.cpp \
	src/Memory.cpp \
	src/Processor.cpp \
	src/TMS9918A.cpp \
	src/F18A.cpp \
	src/F18A_enhancements.cpp \
	src/F18AGPU.cpp \
	src/Audio.cpp \
	src/AY8910.cpp \
	src/Input.cpp \
	src/KeyMap.cpp \
	src/KeyMapper.cpp \
	src/OsdCanvas.cpp \
	src/Cartridge.cpp \
	src/ColecoVisionIOPorts.cpp \
	src/opcodes.cpp \
	src/opcodes_cb.cpp \
	src/opcodes_ed.cpp \
	src/TraceLogger.cpp \
	src/Profiler.cpp \
	src/VgmRecorder.cpp \
	src/audio/Blip_Buffer.cpp \
	src/audio/Effects_Buffer.cpp \
	src/audio/Sms_Apu.cpp \
	src/audio/Multi_Buffer.cpp
