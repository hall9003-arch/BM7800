#!/bin/bash
#
# build_multiboot_sdcard.sh - stages a combined BM7800 + BMA800XL multi-boot
# FAT32 SD card image for Raspberry Pi 4 & Pi 5 in build/sdcard-multiboot/.
#
# Usage:
#   ./build_multiboot_sdcard.sh [--from-staged DIR] [--bootmenu-dir DIR] \
#                               [--bma800xl-zip FILE] [--out DIR]
#
# When --from-staged is omitted, builds BM7800 + Boot Menu for Pi 4 and Pi 5
# first via ./build_sdcard.sh.
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
STAGED_BM7800=""
BOOTMENU_DIR="$SRC_DIR/build/bootmenu"
BMA800XL_ZIP=""
OUT_DIR="$SRC_DIR/build/sdcard-multiboot"

while [ "$#" -gt 0 ]
do
    case "$1" in
        --from-staged) STAGED_BM7800="$2"; shift 2 ;;
        --bootmenu-dir) BOOTMENU_DIR="$2"; shift 2 ;;
        --bma800xl-zip) BMA800XL_ZIP="$2"; shift 2 ;;
        --out) OUT_DIR="$2"; shift 2 ;;
        *) echo "Usage: $0 [--from-staged DIR] [--bootmenu-dir DIR] [--bma800xl-zip FILE] [--out DIR]" >&2; exit 1 ;;
    esac
done

cd "$SRC_DIR"

if [ -z "$STAGED_BM7800" ]
then
    ./build_sdcard.sh pi4 pi5
    STAGED_BM7800="$SRC_DIR/build/sdcard"
fi

# Fetch official aminch/bma800xl release zip if not provided.
if [ -z "$BMA800XL_ZIP" ]
then
    CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/bm7800/bma800xl"
    mkdir -p "$CACHE_DIR"
    RELEASE_JSON=$(curl -fsSL https://api.github.com/repos/aminch/bma800xl/releases/latest)
    ZIP_URL=$(printf '%s' "$RELEASE_JSON" | python3 -c "import sys,json; r=json.load(sys.stdin); print(next(a['browser_download_url'] for a in r['assets'] if a['name'].endswith('.zip')))")
    ZIP_NAME=$(basename "$ZIP_URL")
    BMA800XL_ZIP="$CACHE_DIR/$ZIP_NAME"
    if [ ! -s "$BMA800XL_ZIP" ]
    then
        echo "Downloading $ZIP_NAME from aminch/bma800xl..."
        curl -fsSL --retry 3 -o "$BMA800XL_ZIP" "$ZIP_URL"
    else
        echo "Using cached $ZIP_NAME"
    fi
fi

TMP_A800=$(mktemp -d)
trap 'rm -rf "$TMP_A800"' EXIT

echo "Extracting $(basename "$BMA800XL_ZIP")..."
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BMA800XL_ZIP" "$TMP_A800"

# Handle zip with either root files directly or a single top-level directory.
A800_ROOT="$TMP_A800"
if [ ! -f "$A800_ROOT/kernel8-rpi4.img" ]
then
    FOUND=$(find "$TMP_A800" -maxdepth 2 -name "kernel8-rpi4.img" -print -quit)
    if [ -n "$FOUND" ]
    then
        A800_ROOT=$(dirname "$FOUND")
    fi
fi

if [ ! -s "$A800_ROOT/kernel8-rpi4.img" ] || [ ! -s "$A800_ROOT/kernel_2712.img" ]
then
    echo "BMA800XL release archive is missing Pi 4 or Pi 5 kernels." >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"

# 1. Start with BMA800XL's Pi 4 & Pi 5 assets (Wi-Fi firmware, DTBs, folders, licenses).
for item in firmware disks programs carts tapes ROM states licenses wpa_supplicant.conf.example
do
    if [ -e "$A800_ROOT/$item" ]
    then
        cp -r "$A800_ROOT/$item" "$OUT_DIR/"
    fi
done
cp "$A800_ROOT/kernel8-rpi4.img" "$OUT_DIR/bma800xl-rpi4.img"
cp "$A800_ROOT/kernel_2712.img"  "$OUT_DIR/bma800xl-rpi5.img"

# 2. Layer BM7800 firmware, kernels, folders, and licenses.
cp -r "$SRC_DIR"/sdcard/firmware/* "$OUT_DIR/"
cp "$STAGED_BM7800/kernel8-rpi4.img" "$OUT_DIR/bm7800-rpi4.img"
cp "$STAGED_BM7800/kernel_2712.img"  "$OUT_DIR/bm7800-rpi5.img"
cp "$STAGED_BM7800/armstub8-rpi4.bin" "$OUT_DIR/armstub8-rpi4.bin"
mkdir -p "$OUT_DIR/roms" "$OUT_DIR/bios" "$OUT_DIR/states" "$OUT_DIR/licenses"
cp "$STAGED_BM7800/roms/README.txt"   "$OUT_DIR/roms/README.txt"
cp "$STAGED_BM7800/bios/README.txt"   "$OUT_DIR/bios/README.txt"
cp "$STAGED_BM7800/states/README.txt" "$OUT_DIR/states/README-BM7800.txt"
cp -r "$STAGED_BM7800"/licenses/* "$OUT_DIR/licenses/"
cp "$SRC_DIR/LICENSE" "$OUT_DIR/LICENSE.txt"

# 3. Install BM-Atari Boot Menu kernels and multiboot configs.
if [ ! -s "$BOOTMENU_DIR/bootmenu-rpi4.img" ] || [ ! -s "$BOOTMENU_DIR/bootmenu-rpi5.img" ]
then
    echo "Missing bootmenu-rpi4.img or bootmenu-rpi5.img in $BOOTMENU_DIR" >&2
    exit 1
fi
cp "$BOOTMENU_DIR/bootmenu-rpi4.img" "$OUT_DIR/bootmenu-rpi4.img"
cp "$BOOTMENU_DIR/bootmenu-rpi5.img" "$OUT_DIR/bootmenu-rpi5.img"
cp "$SRC_DIR/sdcard/multiboot/config.txt"           "$OUT_DIR/config.txt"
cp "$SRC_DIR/sdcard/multiboot/config-common.txt"    "$OUT_DIR/config-common.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline.txt"          "$OUT_DIR/cmdline.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm7800.txt"   "$OUT_DIR/cmdline-bm7800.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bma800xl.txt" "$OUT_DIR/cmdline-bma800xl.txt"
cp "$SRC_DIR/docs/MULTIBOOT_README.txt"             "$OUT_DIR/README.txt"

# 4. Verify every required multiboot file is present and non-empty.
REQUIRED=(
    "bootmenu-rpi4.img"
    "bootmenu-rpi5.img"
    "bm7800-rpi4.img"
    "bm7800-rpi5.img"
    "bma800xl-rpi4.img"
    "bma800xl-rpi5.img"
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
    "config-common.txt"
    "cmdline.txt"
    "cmdline-bm7800.txt"
    "cmdline-bma800xl.txt"
    "README.txt"
    "roms/README.txt"
    "bios/README.txt"
    "disks/README.txt"
    "carts/README.txt"
)

problems=0
for f in "${REQUIRED[@]}"
do
    if [ ! -s "$OUT_DIR/$f" ]
    then
        echo "Missing or empty in multiboot SD card: $f" >&2
        problems=1
    fi
done
if [ "$problems" -ne 0 ]
then
    exit 1
fi

echo "Staged combined BM7800 + BMA800XL multi-boot SD card in $OUT_DIR"
