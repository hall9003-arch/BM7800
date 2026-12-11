# BM7800 User Guide

## Controls

### Keyboard

| Function | Keys |
| --- | --- |
| Open / Close OSD Menu | `F1` or `Esc` |
| Player 1 Directions | Arrow keys |
| Player 1 Button 1 (Left / Fire 1) | `Z`, `Left Ctrl`, or `Space` |
| Player 1 Button 2 (Right / Fire 2) | `X` or `Left Alt` |
| Player 2 Directions | `W` / `A` / `S` / `D` |
| Player 2 Button 1 / Button 2 | `F` / `G` |
| Console Reset / Select / Pause | `F2` / `F3` / `F4` (or `P`, `Pause`) |
| Toggle Left / Right Difficulty (B/A) | `F5` / `F6` |
| Quick Save / Quick Load (active slot) | `F7` / `F8` |
| Hard Reset Cartridge | `F12` |
| Shut Down Pi | Keyboard `Power` key (or Menu → Shut Down Pi) |

### USB Gamepads

Up to 4 USB gamepads are detected automatically (Gamepad 1 → Port 1, Gamepad 2 → Port 2).

| Function | Gamepad Button |
| --- | --- |
| Directions | D-Pad or Left Stick |
| Atari 7800 Button 1 | `B` or `Y` (swappable in OSD) |
| Atari 7800 Button 2 | `A` or `X` (swappable in OSD) |
| Console Pause | `Start` |
| Console Select | `Select` |
| Console Reset | `Select + X` |
| Open / Close OSD Menu | `Home` / `Guide` or `Select + Start` |
| Quick Save / Quick Load | `Select + R` / `Select + L` |
| Dual-Stick Mode (*Robotron: 2084*) | Right Stick on Pad 1 → Player 2 directions (enable in *Audio & Controls*) |

### 2-Button Atari 7800 ProLine GPIO Joysticks

Enable `gpio_joysticks=1` in `cmdline.txt` or in the OSD (*Audio & Controls → GPIO Joysticks*, save & reboot). All pins are active-low with internal pull-ups enabled (switch connects pin to `GND`).

This extends BMC64/BMA800XL "GPIO Config 1" by adding a 6th pin per port for the Atari 7800's second fire button; classic 1-button Atari 2600/800 joysticks remain 100% compatible.

| Signal | Port 1 (BCM GPIO / Header Pin) | Port 2 (BCM GPIO / Header Pin) |
| --- | --- | --- |
| Up | GPIO 17 (Pin 11) | GPIO 5 (Pin 29) |
| Down | GPIO 18 (Pin 12) | GPIO 6 (Pin 31) |
| Left | GPIO 27 (Pin 13) | GPIO 12 (Pin 32) |
| Right | GPIO 22 (Pin 15) | GPIO 13 (Pin 33) |
| Button 1 (Fire 1) | GPIO 23 (Pin 16) | GPIO 19 (Pin 35) |
| Button 2 (Fire 2) | GPIO 24 (Pin 18) | GPIO 26 (Pin 37) |
| Common Ground | Any GND pin (e.g. Pin 9, 14, 34, 39) | Any GND pin |

*(Note: original Atari 7800 ProLine joysticks use 620 Ω resistors on pins 5 & 9 for dual-button sensing on real 7800 analog inputs. When wiring directly to Pi GPIO digital inputs, use a standard active-low dual-button harness such as a modified ProLine, Sega Master System/Mega Drive pad adapter, or arcade stick with independent Button 1 & Button 2 switches to GND.)*

## Configuration Options (`cmdline.txt` & `bm7800.cfg`)

Settings saved from the OSD menu are stored in `SD:/bm7800.cfg` and override `cmdline.txt`.

| Option | Values (default first) | Description |
| --- | --- | --- |
| `cart` | *(empty)* or path (e.g. `/roms/galaga.a78`) | Auto-boot directly into a cartridge |
| `region` | `auto`, `ntsc`, `pal` | TV standard (auto uses A78 header/database) |
| `palette` | `prosystem`, `warm` | Color palette preset |
| `border` | `normal`, `full` | Visible area vs full MARIA overscan |
| `vsync` | `auto`, `on`, `off` | Frame pacing mode |
| `video_driver` | `kms`, `hvs`, `firmware` | Pi 4/5 display driver (reboot) |
| `resolution` | `auto`, `1920x1080`, `1280x720` | Pi 5 KMS output resolution |
| `crt_shader` | `0`, `1` | Enable V3D GPU `crt-pi` scanline shader (reboot) |
| `crt_curvature` | `0`, `1` | Enable CRT barrel curvature (reboot) |
| `smooth` | `0`, `1` | Enable smooth scaling (reboot) |
| `crt_gpu` | `1`, `0` | Use V3D GPU (1) or multi-core ARM fallback (0) |
| `audio_out` | `auto`, `hdmi`, `headphones` | Audio output device (reboot) |
| `volume` | `100` (`0`..`100`) | Master output volume percent (reboot) |
| `low_pass` | `0`, `1` | Single-pole audio low-pass filter |
| `audio_buffer_ms` | `40` | Audio buffer latency in milliseconds |
| `dual_stick` | `0`, `1` | Map Pad 1 right stick to P2 directions |
| `swap_buttons` | `0`, `1` | Swap Fire 1 and Fire 2 on gamepads |
| `swap_ports` | `0`, `1` | Swap Player 1 and Player 2 ports |
| `gpio_joysticks` | `0`, `1` | Enable 2-button GPIO joysticks (reboot) |
| `use_bios` | `0`, `1` | Boot with optional 7800 BIOS from `/bios/` |
| `enable_logging` | `off`, `uart`, `file` | Diagnostic log destination (`/bm7800.log`) |
