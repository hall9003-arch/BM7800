# Raspberry Pi 5, Pi 500 and Pi 500+

BM7800 runs on the Raspberry Pi 5, Pi 500, and Pi 500+ as a 64-bit kernel, `kernel_2712.img`. The Pi 5 bootloader resides in its EEPROM, so the SD card only needs the BCM2712 device trees and `overlays/bcm2712d0.dtbo`.

## Display & Resolution

BM7800 drives the BCM2712 HVS and HDMI PHY directly (`src/kms/pi5/`) to lock the display refresh rate to real Atari 7800 timing (**59.92 Hz NTSC** / **49.86 Hz PAL**).

Because the Pi 5 firmware ignores `hdmi_mode` in `config.txt`, choose your resolution from the OSD menu (*Video & CRT Settings → Pi 5 Resolution*) or `cmdline.txt`:
- `resolution=auto` (firmware preferred mode)
- `resolution=1920x1080` (recommended for `crt_shader=1` and curvature)
- `resolution=1280x720` (fills more of the screen with integer-scaled sharp pixels)

## V3D 7.1 GPU CRT Shaders & Fan Control

- BM7800 drives the Pi 5's **V3D 7.1** GPU directly (`src/v3d/shader71_*.h`) for hardware-accelerated `crt-pi` scanlines, smooth scaling, and curvature, with automatic ARM fallback (`crt_gpu=0`).
- Active Pi 5 fan control and power-button polling are handled automatically on core 0 (`src/pi45/`).

## Audio & Shut Down

- Audio outputs over HDMI on the active port (HDMI0 if both are connected). The Pi 5 / 500 have no 3.5 mm headphone jack.
- *Shut Down Pi* (OSD menu, keyboard power key, or a short press of the Pi 5 power button) halts the board cleanly; pressing the power button wakes it again.
