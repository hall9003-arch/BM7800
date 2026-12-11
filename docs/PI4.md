# Raspberry Pi 4 B and Pi 400

BM7800 runs on the Raspberry Pi 4 B and Pi 400 as a 64-bit kernel, `kernel8-rpi4.img`, booted with Circle's `armstub8-rpi4.bin`.

## Display & Exact Refresh Rate

BM7800 uses the direct BCM2711 HVS/KMS display driver (`src/kms/pi4/`) adapted from BMA800XL:
- **`video_driver=kms` (default):** Takes over the active HDMI port (HDMI0 if both are connected), scales cleanly via the HVS hardware scaler, and programs the exact Atari 7800 refresh rate (**59.92 Hz NTSC** / **49.86 Hz PAL**) automatically when switching between NTSC and PAL games.
- **`video_driver=hvs`:** Uses the HVS scaler while keeping the resolution and refresh rate set by `hdmi_mode` in `config.txt`.
- **`video_driver=firmware`:** Falls back to the firmware framebuffer scaled on the ARM cores.

### V3D 4.2 GPU CRT Shaders

With `crt_shader=1` (and optional `crt_curvature=1` / `smooth=1`), BM7800 drives the Pi 4's V3D 4.2 3D GPU directly (`src/v3d/`) to run the `crt-pi` shader at up to 1080p. Set `hdmi_mode=16` (1080p 60 Hz) in `config.txt` for the crispest CRT scanlines. If `crt_gpu=0` is set (or GPU init fails), ARM cores 1–3 draw the shader automatically.

## Audio

- `audio_out=auto` (default): HDMI on the active port, falling back to the 3.5 mm headphone jack (Pi 4 B) if the display does not advertise HDMI audio.
- `audio_out=hdmi` or `audio_out=headphones` (Pi 4 B only; Pi 400 has no analog jack).

## Shut Down

*Shut Down Pi* (OSD menu or keyboard power key, `Fn+F10` on Pi 400) notifies the firmware and halts cleanly via watchdog partition 63.
