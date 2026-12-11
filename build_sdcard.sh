#!/bin/bash
#
# build_sdcard.sh - runs PC tests, builds Pi 4 and/or Pi 5 kernels, and stages
# a ready-to-copy FAT32 SD card layout in build/sdcard/.
#
#   ./build_sdcard.sh [pi4|pi5 ...] [--skip-patches] [--skip-tests]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
BUILD_DIR="$SRC_DIR/build"
STAGING_DIR="$BUILD_DIR/sdcard"
CIRCLE_CONFIG="$SRC_DIR/third_party/circle-stdlib/libs/circle/Config.mk"
ALL_BOARDS=(pi4 pi5)
BOARDS=()
SKIP_PATCHES=0
SKIP_TESTS=0

for arg in "$@"
do
    case "$arg" in
        pi4|pi5)
            if [[ " ${BOARDS[*]} " != *" $arg "* ]]
            then
                BOARDS+=("$arg")
            fi
            ;;
        --skip-patches) SKIP_PATCHES=1 ;;
        --skip-tests) SKIP_TESTS=1 ;;
        *) echo "Usage: $0 [pi4|pi5 ...] [--skip-patches] [--skip-tests]" >&2; exit 1 ;;
    esac
done

cd "$SRC_DIR"

built_board() {
    local raspi
    raspi=$(sed -n 's/^RASPPI = //p' "$CIRCLE_CONFIG" 2>/dev/null || true)
    if [ -n "$raspi" ]
    then
        echo "pi$raspi"
    fi
}

kernel_name() {
    case "$1" in
        pi4) echo kernel8-rpi4.img ;;
        pi5) echo kernel_2712.img ;;
    esac
}

if [ "${#BOARDS[@]}" -eq 0 ]
then
    if [ "$SKIP_PATCHES" -eq 1 ] && [ -n "$(built_board)" ]
    then
        BOARDS=("$(built_board)")
    else
        BOARDS=("${ALL_BOARDS[@]}")
    fi
fi

if [ "$SKIP_PATCHES" -eq 1 ] && [ -n "$(built_board)" ]
then
    first=$(built_board)
    if [[ " ${BOARDS[*]} " == *" $first "* ]]
    then
        rest=()
        for board in "${BOARDS[@]}"
        do
            if [ "$board" != "$first" ]
            then
                rest+=("$board")
            fi
        done
        BOARDS=("$first" ${rest[@]+"${rest[@]}"})
    fi
fi

if [ "$SKIP_TESTS" -eq 0 ]
then
    echo "=============================================================="
    echo "RUNNING PC TESTS"
    echo "=============================================================="
    "$SRC_DIR/tools/hostsim/run_tests.sh"
    "$SRC_DIR/tools/pi4kms/run_tests.sh"
    "$SRC_DIR/tools/pi4scaler/run_tests.sh"
fi

rm -rf "$STAGING_DIR" "$BUILD_DIR/bootmenu" "$BUILD_DIR/coleco-kernels" "$BUILD_DIR/a2600-kernels" "$BUILD_DIR/fbneo-kernels"
mkdir -p "$STAGING_DIR" "$BUILD_DIR/bootmenu" "$BUILD_DIR/coleco-kernels" "$BUILD_DIR/a2600-kernels" "$BUILD_DIR/fbneo-kernels"

# Raspberry Pi 4 & 5 firmware, DTBs, overlays, configs, licenses
cp -r "$SRC_DIR"/sdcard/firmware/* "$STAGING_DIR/"
cp "$SRC_DIR/sdcard/config.txt" "$SRC_DIR/sdcard/cmdline.txt" "$STAGING_DIR/"
cp "$SRC_DIR/LICENSE" "$STAGING_DIR/LICENSE.txt"
cp -r "$SRC_DIR/sdcard/licenses" "$STAGING_DIR/"
cp "$SRC_DIR/docs/SDCARD_README.txt" "$STAGING_DIR/README.txt"

# User folders on SD card (organized under /atari7800/ subdirectory)
folder_readme() {
    mkdir -p "$STAGING_DIR/$1"
    printf '%s\r\n' "$2" > "$STAGING_DIR/$1/README.txt"
}
folder_readme atari7800/roms   "Place Atari 7800 cartridge images here: .a78 .bin .cdf"
folder_readme atari7800/states "Saved states (.s0 - .s9) are stored here automatically."
mkdir -p "$STAGING_DIR/atari7800/bios"
cp "$SRC_DIR/docs/ROM_README.txt" "$STAGING_DIR/atari7800/bios/README.txt"

for board in "${BOARDS[@]}"
do
    kernel=$(kernel_name "$board")
    echo "=============================================================="
    echo "BUILDING $board ($kernel)"
    echo "=============================================================="
    if [ "$SKIP_PATCHES" -eq 1 ] && [ "$(built_board)" = "$board" ]
    then
        source "$SRC_DIR/get_gnu_toolchain.sh"
        make -j"$(nproc)"
        make -f Makefile.bootmenu TARGET="bootmenu-r${board}" -j"$(nproc)"
        make -f Makefile.coleco TARGET="bmcoleco-r${board}" -j"$(nproc)"
        make -f Makefile.a2600 TARGET="bm2600-r${board}" -j"$(nproc)"
        "$SRC_DIR/get_fbneo.sh"
        make -f Makefile.fbneo TARGET="bmfbneo-r${board}" -j"$(nproc)"
    else
        ./clean_all.sh --keep-sdcard
        ./make_all.sh "$board"
    fi

    if [ ! -f "$SRC_DIR/$kernel" ]
    then
        echo "Expected kernel was not created: $kernel" >&2
        exit 1
    fi
    cp "$SRC_DIR/$kernel" "$STAGING_DIR/"
    if [ -f "$SRC_DIR/bootmenu-r${board}.img" ]
    then
        cp "$SRC_DIR/bootmenu-r${board}.img" "$BUILD_DIR/bootmenu/"
    fi
    if [ -f "$SRC_DIR/bmcoleco-r${board}.img" ]
    then
        cp "$SRC_DIR/bmcoleco-r${board}.img" "$BUILD_DIR/coleco-kernels/"
    fi
    if [ -f "$SRC_DIR/bm2600-r${board}.img" ]
    then
        cp "$SRC_DIR/bm2600-r${board}.img" "$BUILD_DIR/a2600-kernels/"
    fi
    if [ -f "$SRC_DIR/bmfbneo-r${board}.img" ]
    then
        cp "$SRC_DIR/bmfbneo-r${board}.img" "$BUILD_DIR/fbneo-kernels/"
    fi
    if [ "$board" = "pi4" ]
    then
        cp "$SRC_DIR/third_party/circle-stdlib/libs/circle/boot/armstub8-rpi4.bin" "$STAGING_DIR/"
    fi
done

if ! "$SRC_DIR/check_release_files.sh" "$STAGING_DIR"
then
    echo "BUILD FAILED: SD card files in $STAGING_DIR are not complete." >&2
    exit 1
fi

echo "Staged boot partition files for ${BOARDS[*]} in $STAGING_DIR ($(sh tools/version.sh))"
