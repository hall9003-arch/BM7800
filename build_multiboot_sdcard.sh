#!/bin/bash
#
# build_multiboot_sdcard.sh - stages a combined 6-system Retro Bare-Metal
# multi-boot FAT32 SD card image for Raspberry Pi 4 & Pi 5 in
# build/sdcard-multiboot/:
#   1. Atari 7800 ProSystem   (BM7800)    -> /atari7800/{bios,roms,states}
#   2. Atari 800XL / XE/5200  (BMA800XL)  -> /atari800/{ROM,disks,programs,carts,tapes,states}
#   3. Commodore 64           (BMC64)     -> /C64/{bios,disks,carts,tapes,prg,snapshots}
#   4. ColecoVision           (BMColeco)  -> /coleco/{bios,roms,states}
#   5. Atari 2600 VCS         (BM2600)    -> /atari2600/{roms,states}
#   6. FinalBurn Neo Arcade   (BMFBNeo)   -> /fbneo/{bios,roms,states,saves}
#
# Usage:
#   ./build_multiboot_sdcard.sh [--from-staged DIR] [--bootmenu-dir DIR] \
#                               [--coleco-dir DIR] [--a2600-dir DIR] \
#                               [--fbneo-dir DIR] [--bma800xl-zip FILE] \
#                               [--bmc64-zip FILE] [--out DIR]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
STAGED_BM7800=""
BOOTMENU_DIR="$SRC_DIR/build/bootmenu"
COLECO_DIR="$SRC_DIR/build/coleco-kernels"
A2600_DIR="$SRC_DIR/build/a2600-kernels"
FBNEO_DIR="$SRC_DIR/build/fbneo-kernels"
BMA800XL_ZIP=""
BMC64_ZIP=""
OUT_DIR="$SRC_DIR/build/sdcard-multiboot"

while [ "$#" -gt 0 ]
do
    case "$1" in
        --from-staged)  STAGED_BM7800="$2"; shift 2 ;;
        --bootmenu-dir) BOOTMENU_DIR="$2"; shift 2 ;;
        --coleco-dir)   COLECO_DIR="$2"; shift 2 ;;
        --a2600-dir)    A2600_DIR="$2"; shift 2 ;;
        --fbneo-dir)    FBNEO_DIR="$2"; shift 2 ;;
        --bma800xl-zip) BMA800XL_ZIP="$2"; shift 2 ;;
        --bmc64-zip)    BMC64_ZIP="$2"; shift 2 ;;
        --out)          OUT_DIR="$2"; shift 2 ;;
        *) echo "Usage: $0 [--from-staged DIR] [--bootmenu-dir DIR] [--coleco-dir DIR] [--a2600-dir DIR] [--fbneo-dir DIR] [--bma800xl-zip FILE] [--bmc64-zip FILE] [--out DIR]" >&2; exit 1 ;;
    esac
done

cd "$SRC_DIR"

if [ -z "$STAGED_BM7800" ]
then
    ./build_sdcard.sh pi4 pi5
    STAGED_BM7800="$SRC_DIR/build/sdcard"
fi

fetch_latest_zip() {
    local repo="$1"
    local cache_sub="$2"
    local pattern="$3"
    local cache_dir="${XDG_CACHE_HOME:-$HOME/.cache}/bm7800/$cache_sub"
    mkdir -p "$cache_dir"
    local release_json zip_url zip_name zip_path
    local auth_token="${GITHUB_TOKEN:-${GH_TOKEN:-}}"
    local curl_args=(-fsSL --retry 3 -H "Accept: application/vnd.github+json")
    if [ -n "$auth_token" ]
    then
        curl_args+=(-H "Authorization: Bearer $auth_token")
    fi
    release_json=$(curl "${curl_args[@]}" "https://api.github.com/repos/$repo/releases/latest")
    zip_url=$(printf '%s' "$release_json" | python3 -c "
import sys, json, fnmatch
r = json.load(sys.stdin)
pat = sys.argv[1]
for a in r['assets']:
    if fnmatch.fnmatch(a['name'], pat):
        print(a['browser_download_url'])
        sys.exit(0)
sys.exit(1)
" "$pattern")
    zip_name=$(basename "$zip_url")
    zip_path="$cache_dir/$zip_name"
    if [ ! -s "$zip_path" ]
    then
        echo "Downloading $zip_name from $repo..." >&2
        curl -fsSL --retry 3 -o "$zip_path" "$zip_url"
    else
        echo "Using cached $zip_name" >&2
    fi
    printf '%s\n' "$zip_path"
}

if [ -z "$BMA800XL_ZIP" ]
then
    BMA800XL_ZIP=$(fetch_latest_zip "aminch/bma800xl" "bma800xl" "*.zip")
fi

if [ -z "$BMC64_ZIP" ]
then
    BMC64_ZIP=$(fetch_latest_zip "randyrossi/bmc64" "bmc64" "bmc64-*.files.zip")
fi

TMP_WORK=$(mktemp -d)
trap 'rm -rf "$TMP_WORK"' EXIT
TMP_A800="$TMP_WORK/bma800xl"
TMP_C64="$TMP_WORK/bmc64"
mkdir -p "$TMP_A800" "$TMP_C64"

echo "Extracting $(basename "$BMA800XL_ZIP")..."
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BMA800XL_ZIP" "$TMP_A800"

echo "Extracting $(basename "$BMC64_ZIP")..."
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BMC64_ZIP" "$TMP_C64"

# Locate archive roots (handle either flat zip or single top-level folder).
A800_ROOT="$TMP_A800"
if [ ! -f "$A800_ROOT/kernel8-rpi4.img" ]
then
    FOUND=$(find "$TMP_A800" -maxdepth 2 -name "kernel8-rpi4.img" -print -quit)
    [ -n "$FOUND" ] && A800_ROOT=$(dirname "$FOUND")
fi

C64_ROOT="$TMP_C64"
if [ ! -f "$C64_ROOT/kernel8.img" ]
then
    FOUND=$(find "$TMP_C64" -maxdepth 2 -name "kernel8.img" -print -quit)
    [ -n "$FOUND" ] && C64_ROOT=$(dirname "$FOUND")
fi

if [ ! -s "$A800_ROOT/kernel8-rpi4.img" ] || [ ! -s "$A800_ROOT/kernel_2712.img" ]
then
    echo "BMA800XL release archive is missing Pi 4 or Pi 5 kernels." >&2
    exit 1
fi

if [ ! -s "$C64_ROOT/kernel8.img" ] || [ ! -s "$C64_ROOT/kernel_2712.img" ]
then
    echo "BMC64 release archive is missing Pi 4 (kernel8.img) or Pi 5 (kernel_2712.img) kernels." >&2
    exit 1
fi

if [ ! -s "$BOOTMENU_DIR/bootmenu-rpi4.img" ] || [ ! -s "$BOOTMENU_DIR/bootmenu-rpi5.img" ]
then
    echo "Missing bootmenu-rpi4.img or bootmenu-rpi5.img in $BOOTMENU_DIR" >&2
    exit 1
fi

if [ ! -s "$COLECO_DIR/bmcoleco-rpi4.img" ] || [ ! -s "$COLECO_DIR/bmcoleco-rpi5.img" ]
then
    echo "Missing bmcoleco-rpi4.img or bmcoleco-rpi5.img in $COLECO_DIR" >&2
    exit 1
fi

if [ ! -s "$A2600_DIR/bm2600-rpi4.img" ] || [ ! -s "$A2600_DIR/bm2600-rpi5.img" ]
then
    echo "Missing bm2600-rpi4.img or bm2600-rpi5.img in $A2600_DIR" >&2
    exit 1
fi

if [ ! -s "$FBNEO_DIR/bmfbneo-rpi4.img" ] || [ ! -s "$FBNEO_DIR/bmfbneo-rpi5.img" ]
then
    echo "Missing bmfbneo-rpi4.img or bmfbneo-rpi5.img in $FBNEO_DIR" >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR" "$OUT_DIR/firmware" "$OUT_DIR/licenses"

# 1. Raspberry Pi 4 & 5 shared firmware, DTBs, overlays, and armstub.
cp -r "$SRC_DIR"/sdcard/firmware/* "$OUT_DIR/"
cp "$STAGED_BM7800/armstub8-rpi4.bin" "$OUT_DIR/armstub8-rpi4.bin"
if [ -d "$A800_ROOT/firmware" ]
then
    cp -r "$A800_ROOT"/firmware/* "$OUT_DIR/firmware/"
fi
if [ -d "$C64_ROOT/firmware" ]
then
    cp -rn "$C64_ROOT"/firmware/* "$OUT_DIR/firmware/" 2>/dev/null || cp -r "$C64_ROOT"/firmware/* "$OUT_DIR/firmware/"
fi
[ -f "$A800_ROOT/wpa_supplicant.conf.example" ] && cp "$A800_ROOT/wpa_supplicant.conf.example" "$OUT_DIR/"

# 2. System 1: Atari 7800 (BM7800) -> /atari7800/{bios,roms,states}
cp "$STAGED_BM7800/kernel8-rpi4.img" "$OUT_DIR/bm7800-rpi4.img"
cp "$STAGED_BM7800/kernel_2712.img"  "$OUT_DIR/bm7800-rpi5.img"
mkdir -p "$OUT_DIR/atari7800/bios" "$OUT_DIR/atari7800/roms" "$OUT_DIR/atari7800/states"
cp "$STAGED_BM7800/atari7800/bios/README.txt"   "$OUT_DIR/atari7800/bios/README.txt"
cp "$STAGED_BM7800/atari7800/roms/README.txt"   "$OUT_DIR/atari7800/roms/README.txt"
cp "$STAGED_BM7800/atari7800/states/README.txt" "$OUT_DIR/atari7800/states/README.txt"

# 3. System 2: Atari 800XL / XE / 5200 (BMA800XL) -> /atari800/{ROM,disks,programs,carts,tapes,states}
#    (BMA800XL uses root=/atari800 in cmdline-bma800xl.txt)
cp "$A800_ROOT/kernel8-rpi4.img" "$OUT_DIR/bma800xl-rpi4.img"
cp "$A800_ROOT/kernel_2712.img"  "$OUT_DIR/bma800xl-rpi5.img"
mkdir -p "$OUT_DIR/atari800"
for item in ROM disks programs carts tapes states
do
    if [ -e "$A800_ROOT/$item" ]
    then
        cp -r "$A800_ROOT/$item" "$OUT_DIR/atari800/"
    else
        mkdir -p "$OUT_DIR/atari800/$item"
    fi
done

# 4. System 3: Commodore 64 (BMC64) -> unified /C64/{bios,disks,carts,tapes,prg,snapshots}
#    (settings.txt sets dir_convention=1 so BMC64 natively browses /C64/<dir>;
#     the Boot Menu automatically syncs BIOS/drive ROMs from /C64/bios/ into /C64/.)
cp "$C64_ROOT/kernel8.img"     "$OUT_DIR/bmc64-rpi4.img"
cp "$C64_ROOT/kernel_2712.img" "$OUT_DIR/bmc64-rpi5.img"
[ -f "$C64_ROOT/machines.txt" ] && cp "$C64_ROOT/machines.txt" "$OUT_DIR/"
cp "$SRC_DIR/sdcard/multiboot/settings.txt" "$OUT_DIR/settings.txt"
mkdir -p "$OUT_DIR/C64" "$OUT_DIR/tmp"
if [ -d "$C64_ROOT/C64" ]
then
    cp -r "$C64_ROOT/C64/." "$OUT_DIR/C64/"
fi
rm -f "$OUT_DIR/C64/PUT_ROMS_HERE"
mkdir -p "$OUT_DIR/C64/bios" "$OUT_DIR/C64/disks" "$OUT_DIR/C64/carts" \
         "$OUT_DIR/C64/tapes" "$OUT_DIR/C64/prg" "$OUT_DIR/C64/snapshots"
for item in disks carts tapes snapshots
do
    if [ -d "$C64_ROOT/$item/C64" ]
    then
        cp -r "$C64_ROOT/$item/C64/." "$OUT_DIR/C64/$item/"
    fi
done
if [ -d "$C64_ROOT/prg" ]
then
    cp -r "$C64_ROOT/prg/." "$OUT_DIR/C64/prg/"
fi
cp "$SRC_DIR/docs/C64_ROMS_README.txt" "$OUT_DIR/C64/bios/README.txt"
cp "$SRC_DIR/docs/C64_ROMS_README.txt" "$OUT_DIR/C64/README.txt"
printf '%s\r\n' "Place Commodore 64 disk images (.d64 .g64 .d71 .d81) and .prg files here." > "$OUT_DIR/C64/disks/README.txt"
printf '%s\r\n' "Place Commodore 64 cartridge images here: .crt .bin" > "$OUT_DIR/C64/carts/README.txt"
printf '%s\r\n' "Place Commodore 64 tape images here: .tap .t64" > "$OUT_DIR/C64/tapes/README.txt"
printf '%s\r\n' "Place Commodore 64 program files here: .prg .p00" > "$OUT_DIR/C64/prg/README.txt"
printf '%s\r\n' "BMC64 snapshots are stored here." > "$OUT_DIR/C64/snapshots/README.txt"

# 5. System 4: ColecoVision (BMColeco / Gearcoleco) -> /coleco/{bios,roms,states}
cp "$COLECO_DIR/bmcoleco-rpi4.img" "$OUT_DIR/bmcoleco-rpi4.img"
cp "$COLECO_DIR/bmcoleco-rpi5.img" "$OUT_DIR/bmcoleco-rpi5.img"
mkdir -p "$OUT_DIR/coleco/bios" "$OUT_DIR/coleco/roms" "$OUT_DIR/coleco/states"
cp "$SRC_DIR/docs/COLECO_BIOS_README.txt" "$OUT_DIR/coleco/bios/README.txt"
printf '%s\r\n' "Place ColecoVision cartridge images here: .col .cv .rom .bin .zip" > "$OUT_DIR/coleco/roms/README.txt"
printf '%s\r\n' "BMColeco saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/coleco/states/README.txt"

# 6. System 5: Atari 2600 VCS (BM2600 / Stella) -> /atari2600/{roms,states}
cp "$A2600_DIR/bm2600-rpi4.img" "$OUT_DIR/bm2600-rpi4.img"
cp "$A2600_DIR/bm2600-rpi5.img" "$OUT_DIR/bm2600-rpi5.img"
mkdir -p "$OUT_DIR/atari2600/roms" "$OUT_DIR/atari2600/states"
printf '%s\r\n' "Place Atari 2600 cartridge images here: .a26 .bin .rom .zip (no BIOS required)." > "$OUT_DIR/atari2600/roms/README.txt"
printf '%s\r\n' "BM2600 saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/atari2600/states/README.txt"

# 7. System 6: FinalBurn Neo Arcade (BMFBNeo) -> /fbneo/{bios,roms,states,saves}
cp "$FBNEO_DIR/bmfbneo-rpi4.img" "$OUT_DIR/bmfbneo-rpi4.img"
cp "$FBNEO_DIR/bmfbneo-rpi5.img" "$OUT_DIR/bmfbneo-rpi5.img"
mkdir -p "$OUT_DIR/fbneo/bios" "$OUT_DIR/fbneo/roms" "$OUT_DIR/fbneo/states" "$OUT_DIR/fbneo/saves/fbneo"
cp "$SRC_DIR/docs/FBNEO_BIOS_README.txt" "$OUT_DIR/fbneo/bios/README.txt"
printf '%s\r\n' "Place FinalBurn Neo arcade ROM sets here: .zip .7z (BIOS zips go in /fbneo/bios/)." > "$OUT_DIR/fbneo/roms/README.txt"
printf '%s\r\n' "BMFBNeo saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/fbneo/states/README.txt"
printf '%s\r\n' "BMFBNeo arcade NVRAM, EEPROM, and high-score saves are stored here automatically." > "$OUT_DIR/fbneo/saves/README.txt"

# 8. Merge licenses from all 6 projects.
[ -d "$A800_ROOT/licenses" ] && cp -r "$A800_ROOT"/licenses/* "$OUT_DIR/licenses/"
[ -d "$C64_ROOT/licenses" ]  && cp -r "$C64_ROOT"/licenses/*  "$OUT_DIR/licenses/"
cp -r "$STAGED_BM7800"/licenses/* "$OUT_DIR/licenses/"
cp "$SRC_DIR/LICENSE" "$OUT_DIR/LICENSE.txt"

# 9. Install 6-system Boot Menu kernels and multiboot configs.
cp "$BOOTMENU_DIR/bootmenu-rpi4.img" "$OUT_DIR/bootmenu-rpi4.img"
cp "$BOOTMENU_DIR/bootmenu-rpi5.img" "$OUT_DIR/bootmenu-rpi5.img"
cp "$SRC_DIR/sdcard/multiboot/config.txt"           "$OUT_DIR/config.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline.txt"          "$OUT_DIR/cmdline.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm7800.txt"   "$OUT_DIR/cmdline-bm7800.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bma800xl.txt" "$OUT_DIR/cmdline-bma800xl.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmc64.txt"    "$OUT_DIR/cmdline-bmc64.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmcoleco.txt" "$OUT_DIR/cmdline-bmcoleco.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm2600.txt"   "$OUT_DIR/cmdline-bm2600.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmfbneo.txt"  "$OUT_DIR/cmdline-bmfbneo.txt"
cp "$SRC_DIR/docs/MULTIBOOT_README.txt"             "$OUT_DIR/README.txt"

# 10. Verify every required multiboot file is present and non-empty.
REQUIRED=(
    "bootmenu-rpi4.img"
    "bootmenu-rpi5.img"
    "bm7800-rpi4.img"
    "bm7800-rpi5.img"
    "bma800xl-rpi4.img"
    "bma800xl-rpi5.img"
    "bmc64-rpi4.img"
    "bmc64-rpi5.img"
    "bmcoleco-rpi4.img"
    "bmcoleco-rpi5.img"
    "bm2600-rpi4.img"
    "bm2600-rpi5.img"
    "bmfbneo-rpi4.img"
    "bmfbneo-rpi5.img"
    "armstub8-rpi4.bin"
    "start4.elf"
    "fixup4.dat"
    "bcm2711-rpi-4-b.dtb"
    "bcm2711-rpi-400.dtb"
    "bcm2712-rpi-5-b.dtb"
    "bcm2712d0-rpi-5-b.dtb"
    "bcm2712-rpi-500.dtb"
    "overlays/bcm2712d0.dtbo"
    "config.txt"
    "cmdline.txt"
    "cmdline-bm7800.txt"
    "cmdline-bma800xl.txt"
    "cmdline-bmc64.txt"
    "cmdline-bmcoleco.txt"
    "cmdline-bm2600.txt"
    "cmdline-bmfbneo.txt"
    "settings.txt"
    "README.txt"
    "tmp"
    "atari7800/roms/README.txt"
    "atari7800/bios/README.txt"
    "atari7800/states/README.txt"
    "atari800/disks/README.txt"
    "atari800/carts/README.txt"
    "C64/bootstat.txt"
    "C64/README.txt"
    "C64/bios/README.txt"
    "C64/disks/README.txt"
    "C64/carts/README.txt"
    "C64/tapes/README.txt"
    "C64/prg/README.txt"
    "C64/snapshots/README.txt"
    "coleco/roms/README.txt"
    "coleco/bios/README.txt"
    "coleco/states/README.txt"
    "atari2600/roms/README.txt"
    "atari2600/states/README.txt"
    "fbneo/roms/README.txt"
    "fbneo/bios/README.txt"
    "fbneo/states/README.txt"
    "fbneo/saves/README.txt"
    "licenses/Gearcoleco.txt"
    "licenses/Stella.txt"
    "licenses/FBNeo.txt"
)

problems=0
for f in "${REQUIRED[@]}"
do
    if [ ! -e "$OUT_DIR/$f" ]
    then
        echo "Missing in multiboot SD card: $f" >&2
        problems=1
    elif [ ! -d "$OUT_DIR/$f" ] && [[ "$f" != *PUT_ROMS_HERE ]] && [ ! -s "$OUT_DIR/$f" ]
    then
        echo "Empty in multiboot SD card: $f" >&2
        problems=1
    fi
done
if [ "$problems" -ne 0 ]
then
    exit 1
fi

echo "Staged 6-system Retro Bare-Metal multi-boot SD card in $OUT_DIR"
