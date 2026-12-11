# BM7800 — Bare-Metal Atari 7800 Emulator for Raspberry Pi 4 & 5

**BM7800** is a fast-booting, low-latency, bare-metal **Atari 7800 ProSystem** emulator for **Raspberry Pi 4** (4 B, 400) and **Raspberry Pi 5** (5, 500, 500+).

It is built on the Raspberry Pi 4 & 5 bare-metal display, GPU shader, audio, and Circle engine pioneered by **[aminch/bma800xl](https://github.com/aminch/bma800xl)** (and **BMC64**), paired with an enhanced **ProSystem + BupBoop** Atari 7800 emulation core — with no underlying Linux OS, no networking bloat, and ~1-second boot time.

---

## Features

- **Raspberry Pi 4 & 5 Native 64-bit Bare Metal**
  - `kernel8-rpi4.img` (+ `armstub8-rpi4.bin`) for Pi 4 B / Pi 400
  - `kernel_2712.img` for Pi 5 / Pi 500 / Pi 500+ (with automatic Pi 5 fan control)
- **Exact Refresh-Rate Lock (Zero Stutter)**
  - Direct bare-metal KMS/HVS HDMI driver (`src/kms/pi4/`, `src/kms/pi5/`) sets the display refresh rate to match real Atari 7800 MARIA timing (**59.92 Hz NTSC** / **49.86 Hz PAL**).
  - VSync-locked frame pacing with DC-blocked, drift-compensated 48 kHz HDMI / headphone audio resampling.
- **Hardware-Accelerated V3D GPU CRT Shaders**
  - Bare-metal V3D 4.2 (Pi 4) and V3D 7.1 (Pi 5) `crt-pi` scanline, smooth scaling, and curvature shaders (`src/v3d/`), with multi-core ARM NEON fallback (`src/av/scaler.cpp`).
- **Enhanced ProSystem + BupBoop Atari 7800 Core**
  - Supports `.a78`, `.bin`, and `.cdf` images (including *Rikki & Vikki* SOUPER + BupChip audio).
  - Modern A78 v3/v4 header parsing: **POKEY** at `$4000`, `$0450`, `$0440`, `$0800` (with `RANDOM` register), **SuperGame 256K / 512K**, **Bankset ROMs** (split CPU / MARIA ROM banks), and **XM 128KB banked RAM**.
  - Optional NTSC/PAL 7800 BIOS support (`/bios/`) and 10 save-state slots (`/states/`).
- **Built-in OSD Menu & SD / USB Cartridge Browser**
  - Self-contained 8×8 bitmap OSD rendered directly into the 8-bit framebuffer.
  - Browse `.a78` / `.bin` / `.cdf` games on the SD card (`/roms/`) or up to 3 hot-pluggable FAT32 USB flash drives (`USB:`, `USB2:`, `USB3:`).
  - Optional `cart=/roms/game.a78` auto-boot straight into a single cartridge.
- **Authentic 2-Button Atari 7800 Controls**
  - USB gamepads (up to 4 pads with automatic profile detection, optional **Dual-Stick mode** for *Robotron: 2084*, button/port swapping).
  - USB keyboards (including Logitech Bolt receiver patch).
  - **2-button Atari 7800 ProLine GPIO joysticks** (backwards-compatible with standard 1-button BMC64/BMA800XL GPIO Config 1 wiring).

---

## SD Card Layout

Copy the contents of `build/sdcard/` (produced by `./build_sdcard.sh` or downloaded from GitHub Actions) to the root of a **FAT32-formatted SD card**:

```text
/
├── kernel8-rpi4.img       # Pi 4 B / Pi 400 kernel
├── armstub8-rpi4.bin      # Pi 4 64-bit ARM stub
├── kernel_2712.img        # Pi 5 / Pi 500 / Pi 500+ kernel
├── start4.elf, fixup4.dat, bcm2711-*.dtb, bcm2712-*.dtb, overlays/
├── config.txt             # Pi 4/5 firmware boot configuration
├── cmdline.txt            # Boot options (e.g. fast=true crt_shader=1)
├── bm7800.cfg             # Created automatically when saving from OSD menu
└── atari7800/
    ├── roms/              # Place .a78, .bin, .cdf cartridges here
    ├── bios/              # Optional: 7800 BIOS (U).rom / 7800 BIOS (E).rom
    └── states/            # Save states (.s0 - .s9)
```

---

## 6-System Retro Multi-Boot SD Card (7800 + 800XL + C64 + ColecoVision + 2600 + FBNeo Arcade)

Combine **6 bare-metal retro emulators** onto a single Raspberry Pi 4 & Pi 5 FAT32 SD card with an instant-boot graphical **Retro Bare-Metal Boot Menu**:

1. **Atari 7800 ProSystem (`BM7800`)** — ProSystem + BupChip (`bm7800-rpi4/5.img`) -> `/atari7800/{bios,roms,states}`
2. **Atari 800XL / XE / 5200 (`[BMA800XL](https://github.com/aminch/bma800xl)`)** — atari800 + AltirraOS (`bma800xl-rpi4/5.img`, configured with `root=/atari800`) -> `/atari800/{ROM,disks,programs,carts,tapes,states}`
3. **Commodore 64 (`[BMC64](https://github.com/randyrossi/bmc64)`)** — VICE bare-metal (`bmc64-rpi4/5.img`, configured via `settings.txt` `dir_convention=1`) -> `/C64/{bios,disks,carts,tapes,prg,snapshots}` (place `kernal`, `basic`, `chargen`, and recommended `d1541II` — or VICE 3.x `.bin` names — in `/C64/bios/`; the Boot Menu automatically syncs them for BMC64)
4. **ColecoVision (`BMColeco`)** — **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** Z80 + TMS9918A/F18A + SN76489/SGM (`bmcoleco-rpi4/5.img`) with KMS exact refresh lock, V3D CRT shaders, virtual keypad, and USB mouse spinner -> `/coleco/{bios,roms,states}`
5. **Atari 2600 VCS (`BM2600`)** — **[Stella](https://stella-emu.github.io/)** 6507 + TIA + ARM7TDMI Thumbulator (`bm2600-rpi4/5.img`) with KMS VSync lock, V3D CRT shaders, DC-blocked DRC audio, USB mouse paddles, console switches, and `.a26`/`.bin`/`.rom`/`.zip` support -> `/atari2600/{roms,states}` (no BIOS required)
6. **FinalBurn Neo Arcade (`BMFBNeo`)** — **[FinalBurn Neo](https://github.com/libretro/FBNeo)** libretro arcade core (`bmfbneo-rpi4/5.img`) covering Capcom CPS-1/2/3, SNK Neo Geo, Konami, Sega, Taito, Namco/Galaxian, Atari, Midway, Data East, Irem, Cave, Toaplan, Psikyo, PGM/PGM2, and Pre/Post-90s arcade boards with 16-bit RGB565 + V3D CRT shaders, vertical/TATE rotation, 6-button 4-player USB gamepad support, and DC-blocked DRC audio -> `/fbneo/{bios,roms,states,saves}`

- Normal power-on boots `bootmenu-rpi4.img` (Pi 4) or `bootmenu-rpi5.img` (Pi 5).
- Choose any system via keyboard (`1`–`6` or arrows + Enter), USB gamepad, or GPIO Port 1 joystick (with an optional auto-boot countdown saved in `bootmenu.cfg`).
- Uses Raspberry Pi 4 & 5 native one-shot **`tryboot`** (`0x00038064` + `tryboot.txt`) for a 100% clean bare-metal reset into the selected emulator. Selecting **Reboot** in any emulator automatically returns to the Boot Menu.
- Build locally with `./build_multiboot_sdcard.sh`, or download the **`bm-retro-multiboot-pi4-pi5`** artifact from GitHub Actions.

---

## Quick Build (Linux / WSL2 / GitHub Actions)

See [docs/BUILDING.md](docs/BUILDING.md) for full details.

```bash
# Build both Pi 4 and Pi 5 kernels + stage build/sdcard/
./build_sdcard.sh

# Or build a single board:
./build_sdcard.sh pi4
./build_sdcard.sh pi5
```

Pushing this repository to GitHub automatically runs the PC unit tests and compiles a combined Pi 4 & Pi 5 SD card artifact (`bm7800-sdcard-pi4-pi5`) via [`.github/workflows/build.yml`](.github/workflows/build.yml).

---

## Documentation

- [User Guide & Controls (including GPIO 2-button ProLine wiring)](docs/USER_GUIDE.md)
- [Building BM7800](docs/BUILDING.md)
- [Raspberry Pi 4 B / Pi 400 Notes](docs/PI4.md)
- [Raspberry Pi 5 / Pi 500 / Pi 500+ Notes](docs/PI5.md)

## Credits & Licensing

- Bare-metal Pi 4 & 5 Circle kernel, KMS/HVS driver, V3D CRT shader, and audio engine adapted from **[BMA800XL](https://github.com/aminch/bma800xl)** by aminch and **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi (GPL-3.0 / Apache-2.0).
- Atari 7800 emulation based on **[ProSystem](https://github.com/libretro/prosystem-libretro)** by Greg Stanton and contributors (GPL-2.0), plus **BupBoop / CoreTone**.
- ColecoVision emulation powered by **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** by Ignacio Sanchez (GPL-3.0).
- Atari 2600 emulation powered by **[Stella](https://stella-emu.github.io/)** (`stella2014-libretro`) by Bradford W. Mott, Stephen Anthony, and the Stella Team (GPL-2.0).
- Arcade emulation powered by **[FinalBurn Neo](https://github.com/libretro/FBNeo)** (`libretro/FBNeo`) by the FinalBurn Neo Team (non-commercial FBNeo / MAME license; see `sdcard/licenses/FBNeo.txt`).
- Built on **[Circle](https://github.com/rsta2/circle)** by Rene Stange and **[circle-stdlib](https://github.com/smuehlst/circle-stdlib)** by Stephan Muehlstrasser.
