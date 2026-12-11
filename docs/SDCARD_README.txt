BM7800 - Bare-Metal Atari 7800 Emulator for Raspberry Pi 4 & 5
==============================================================

Quick Start
-----------
1. Copy all files from this folder to the root of a FAT32-formatted SD card.
2. Place your Atari 7800 ROMs (.a78, .bin, or .cdf) inside /atari7800/roms
   (or on a FAT32 USB flash drive).
3. Optional: place NTSC/PAL Atari 7800 BIOS files inside /atari7800/bios
   ("7800 BIOS (U).rom" and/or "7800 BIOS (E).rom").
4. Insert the SD card into a Raspberry Pi 4 (B/400) or Pi 5 (5/500/500+)
   and power on.

Controls
--------
- Open / Close OSD Menu:  F1 or Esc (Keyboard)  |  Home or Select+Start (Gamepad)
- Player 1:               Arrow keys, Z/Ctrl/Space (Fire 1), X/Alt (Fire 2)
                          Gamepad 1 D-pad/Stick, B/Y (Fire 1), A/X (Fire 2)
- Player 2:               W/A/S/D, F (Fire 1), G (Fire 2)  |  Gamepad 2
- Console Switches:       F2=Reset, F3=Select, F4/P=Pause, F5/F6=Difficulty L/R
- Quick Save / Load:      F7 / F8  |  Select+R / Select+L on Gamepad 1
- Power Off:              Menu -> Shut Down Pi (or keyboard Power key)

Settings
--------
Boot-time options live in cmdline.txt and can be saved from the OSD menu to
bm7800.cfg (which overrides cmdline.txt):
  crt_shader=1       Enable V3D GPU CRT scanline shader
  crt_curvature=1    Enable CRT screen curvature (with crt_shader=1)
  smooth=1           Enable smooth scaling
  video_driver=kms   kms (exact 59.92/49.86 Hz lock), hvs, or firmware
  audio_out=auto     auto, hdmi, or headphones (Pi 4 B only)
  gpio_joysticks=1   Enable 2-button Atari 7800 ProLine GPIO joysticks
  cart=/atari7800/roms/foo.a78 Boot straight into a specific cartridge
