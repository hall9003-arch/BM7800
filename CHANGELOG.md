# Changelog

## 0.1.0
- Initial release of BM7800 for Raspberry Pi 4 (B/400) and Raspberry Pi 5 (5/500/500+).
- Lean offline 64-bit bare-metal Circle kernel adapted from `aminch/bma800xl` with KMS exact refresh-rate locking (59.92 Hz NTSC / 49.86 Hz PAL), V3D 4.2 & 7.1 GPU CRT shaders, ARM NEON fallback, HDMI/headphone audio, and Pi 5 fan control.
- Integrated ProSystem + BupBoop Atari 7800 core with A78 v3/v4 header parsing, SuperGame 256K/512K bankswitching, Bankset split CPU/MARIA ROM support, XM 128KB banked RAM, POKEY (`$4000`/`$0450`/`$0440`/`$0800`) + `RANDOM`, and BIOS save-state bounds fix.
- Added embedded 8x8 bitmap OSD menu, SD + USB stick cartridge browser, 10 save-state slots, DC-blocked VSync-locked audio resampler, and 2-button ProLine GPIO joystick support.
- Added GitHub Actions CI workflow and PC host/KMS/scaler unit tests.
