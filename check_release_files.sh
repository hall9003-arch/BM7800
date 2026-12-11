#!/bin/bash
#
# check_release_files.sh - verifies staged SD card files for BM7800 (Pi 4 & Pi 5).
#
#   ./check_release_files.sh [--release] [RELEASE_DIRECTORY]
#

SRC_DIR=$(cd "$(dirname "$0")" && pwd)

KERNELS=(
    "kernel8-rpi4.img"  # Pi 4 B, Pi 400 (64-bit)
    "kernel_2712.img"   # Pi 5, Pi 500, Pi 500+ (64-bit)
)

PI4_FILES=(
    "start4.elf"
    "fixup4.dat"
    "bcm2711-rpi-4-b.dtb"
    "bcm2711-rpi-400.dtb"
    "armstub8-rpi4.bin"
    "COPYING.linux"
    "LICENCE.broadcom"
)

PI5_FILES=(
    "bcm2712-rpi-5-b.dtb"
    "bcm2712d0-rpi-5-b.dtb"
    "bcm2712-rpi-500.dtb"
    "overlays/bcm2712d0.dtbo"
    "COPYING.linux"
)

REQUIRED_FILES=(
    "config.txt"
    "cmdline.txt"
    "LICENSE.txt"
    "README.txt"
    "licenses/README.txt"
    "licenses/ProSystem.txt"
    "licenses/BupBoop.txt"
    "licenses/Apache-2.0.txt"
    "licenses/crt-pi.txt"
    "licenses/GPL-2.0.txt"
    "licenses/Linux-V3D.txt"
    "licenses/Mesa-MIT.txt"
    "licenses/newlib.txt"
    "licenses/libgloss.txt"
    "licenses/GCC-Runtime.txt"
    "licenses/Gearcoleco.txt"
    "atari7800/roms/README.txt"
    "atari7800/states/README.txt"
    "atari7800/bios/README.txt"
)

RELEASE=0
if [ "${1:-}" = "--release" ]
then
    RELEASE=1
    shift
fi

RELEASE_DIRECTORY=${1:-$SRC_DIR/build/sdcard}
RELEASE_DIRECTORY=${RELEASE_DIRECTORY%/}

if [ ! -d "$RELEASE_DIRECTORY" ]
then
    echo "Release directory does not exist: $RELEASE_DIRECTORY" >&2
    exit 2
fi

problems=0

for required_file in "${REQUIRED_FILES[@]}"
do
    if [ ! -f "$RELEASE_DIRECTORY/$required_file" ]
    then
        echo "Missing: $required_file"
        problems=1
    elif [ ! -s "$RELEASE_DIRECTORY/$required_file" ]
    then
        echo "Empty: $required_file"
        problems=1
    fi
done

version="BM7800 $(sh "$SRC_DIR/tools/version.sh" --semver) ($(sh "$SRC_DIR/tools/version.sh" --git),"
kernels_found=0
for kernel in "${KERNELS[@]}"
do
    path="$RELEASE_DIRECTORY/$kernel"
    if [ ! -s "$path" ]
    then
        if [ "$RELEASE" -eq 1 ]
        then
            echo "Missing or empty: $kernel"
            problems=1
        fi
        continue
    fi
    kernels_found=$((kernels_found + 1))
    if ! grep -qaF "$version" "$path"
    then
        echo "$kernel is not \"$version ...\": rebuild it"
        problems=1
    fi
done

if [ -s "$RELEASE_DIRECTORY/kernel8-rpi4.img" ]
then
    for pi4_file in "${PI4_FILES[@]}"
    do
        if [ ! -s "$RELEASE_DIRECTORY/$pi4_file" ]
        then
            echo "Missing or empty (needed by Pi 4): $pi4_file"
            problems=1
        fi
    done
fi

if [ -s "$RELEASE_DIRECTORY/kernel_2712.img" ]
then
    for pi5_file in "${PI5_FILES[@]}"
    do
        if [ ! -s "$RELEASE_DIRECTORY/$pi5_file" ]
        then
            echo "Missing or empty (needed by Pi 5): $pi5_file"
            problems=1
        fi
    done
fi

if [ "$kernels_found" -eq 0 ]
then
    echo "Missing: a kernel (${KERNELS[*]})"
    problems=1
fi

if [ "$problems" -ne 0 ]
then
    echo "Release files in $RELEASE_DIRECTORY are not complete." >&2
    exit 1
fi

echo "Release files in $RELEASE_DIRECTORY are complete."
