BM-Atari Multi-Boot SD Card (BM7800 + BMA800XL) for Raspberry Pi 4 & 5
======================================================================

This SD card combines two bare-metal Raspberry Pi 4 & 5 Atari emulators
behind an instant-boot graphical Boot Menu:

  1. Atari 7800 ProSystem         (BM7800)
  2. Atari 800XL / 130XE / 5200   (BMA800XL)

Quick Start
-----------
1. Copy all files from this folder to the root of a FAT32-formatted SD card.
2. Place your Atari 7800 ROMs (.a78, .bin, .cdf) in /roms/
   (optional 7800 BIOS files in /bios/).
3. Place your Atari 800XL / 5200 media in /disks/, /programs/, /carts/,
   and /tapes/ (optional OS/BASIC ROMs in /ROM/).
4. Insert into a Raspberry Pi 4 (B/400) or Pi 5 (5/500/500+) and power on.

Using the Boot Menu
-------------------
- Navigate with Arrow keys, USB Gamepad D-Pad/Stick, or GPIO Port 1 Joystick.
- Press Enter / Space / Gamepad A / Fire (or keys 1 / 2) to launch.
- Optional Auto-Boot Timer (Off / 3s / 5s / 10s) boots your last selected
  system automatically unless interrupted; saved in /bootmenu.cfg.
- Returning to the Boot Menu: select "Reboot Pi" inside either BM7800 or
  BMA800XL (or power-cycle the Pi) — the one-shot tryboot flag clears
  automatically and brings you right back to the Boot Menu!

Per-Emulator Boot Options
-------------------------
- cmdline.txt           Boot Menu options (add gpio_joysticks=1 for GPIO nav)
- cmdline-bm7800.txt    BM7800 options (overridden by /bm7800.cfg)
- cmdline-bma800xl.txt  BMA800XL options (overridden by /bma800xl.cfg)
- config-common.txt     Shared HDMI / firmware settings for all kernels
