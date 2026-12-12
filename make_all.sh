#!/bin/bash
#
# make_all.sh - builds circle-stdlib (Circle + newlib + fatfs) and BM7800
# for Raspberry Pi 4 or Raspberry Pi 5 (64-bit).
#
#   ./make_all.sh [pi4|pi5] [--skip-patches]
#
#   pi4 (default)  kernel8-rpi4.img + armstub8-rpi4.bin (Pi 4 B, Pi 400)
#   pi5            kernel_2712.img (Pi 5, Pi 500, Pi 500+)
#

set -e

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
CIRCLE_STDLIB=$SRC_DIR/third_party/circle-stdlib
CIRCLE_HOME=$CIRCLE_STDLIB/libs/circle

BOARD=""
SKIP_PATCHES=0

for arg in "$@"
do
    case "$arg" in
        pi4|pi5) BOARD=$arg ;;
        --skip-patches) SKIP_PATCHES=1 ;;
        *) echo "Usage: $0 [pi4|pi5] [--skip-patches]" >&2; exit 1 ;;
    esac
done
BOARD=${BOARD:-pi4}
RASPI=${BOARD#pi}

case "$RASPI" in
    4) KERNEL=kernel8-rpi4.img; BOOTMENU=bootmenu-rpi4; COLECO=bmcoleco-rpi4; A2600=bm2600-rpi4; FBNEO=bmfbneo-rpi4 ;;
    5) KERNEL=kernel_2712.img;  BOOTMENU=bootmenu-rpi5; COLECO=bmcoleco-rpi5; A2600=bm2600-rpi5; FBNEO=bmfbneo-rpi5 ;;
esac

if [ ! -f "$SRC_DIR/sdcard/config.txt" ]
then
    echo "Must be run from the BM7800 root directory." >&2
    exit 1
fi

for tool in make patch makeinfo git
do
    if ! command -v $tool >/dev/null 2>&1
    then
        echo "Missing $tool. On Debian/Ubuntu: sudo apt-get install build-essential texinfo git" >&2
        exit 1
    fi
done

BUILT_FOR=$(sed -n 's/^RASPPI = //p' "$CIRCLE_HOME/Config.mk" 2>/dev/null || true)
if [ -n "$BUILT_FOR" ] && [ "$BUILT_FOR" != "$RASPI" ]
then
    echo "circle-stdlib is built for Pi $BUILT_FOR. Run ./clean_all.sh first." >&2
    exit 1
fi

source "$SRC_DIR/get_gnu_toolchain.sh"

# Fetch circle-stdlib v21 (Circle Step51.1.1) either via git submodule or direct clone.
if [ ! -f "$CIRCLE_HOME/Rules.mk" ]
then
    echo "Fetching circle-stdlib (v21)..."
    if [ -d "$SRC_DIR/.git" ] && git -C "$SRC_DIR" submodule status third_party/circle-stdlib >/dev/null 2>&1
    then
        git -C "$SRC_DIR" submodule update --init third_party/circle-stdlib
    elif [ ! -f "$CIRCLE_STDLIB/configure" ]
    then
        rm -rf "$CIRCLE_STDLIB"
        git clone --branch v21 --depth 1 https://github.com/smuehlst/circle-stdlib "$CIRCLE_STDLIB"
    fi
    git -C "$CIRCLE_STDLIB" submodule update --init --depth 1 libs/circle libs/circle-newlib
    git -C "$CIRCLE_HOME" submodule update --init --depth 1 addon/wlan/hostap
fi

echo "=============================================================="
echo "APPLY PATCHES"
echo "=============================================================="
if [ "$SKIP_PATCHES" = "1" ]
then
    echo "Skipping patches"
else
    cd "$CIRCLE_HOME"
    git reset -q --hard HEAD
    git clean -q -fd
    for p in "$SRC_DIR"/src/patches/circle_*.diff
    do
        echo "  $(basename "$p")"
        patch -s -p1 < "$p"
    done
fi

echo "=============================================================="
echo "BUILD CIRCLE-STDLIB for Raspberry Pi $RASPI (64-bit)"
echo "=============================================================="
cd "$CIRCLE_STDLIB"
find . -name config.cache -delete
./configure --raspberrypi=$RASPI --kernel-max-size 192 -p aarch64-none-elf-
make -C libs/circle clean >/dev/null 2>&1 || true
make -j"$(nproc)"

echo "=============================================================="
echo "BUILD ADDONS (fatfs)"
echo "=============================================================="
make -C "$CIRCLE_HOME/addon/fatfs" -j"$(nproc)"

if [ "$RASPI" = "4" ]
then
    echo "=============================================================="
    echo "BUILD ARMSTUB64 (Pi 4)"
    echo "=============================================================="
    make -C "$CIRCLE_HOME/boot" armstub64
fi

echo "=============================================================="
echo "BUILD KERNEL ($KERNEL)"
echo "=============================================================="
cd "$SRC_DIR"
make clean >/dev/null
make -j"$(nproc)"

echo "=============================================================="
echo "BUILD BOOT MENU (${BOOTMENU}.img)"
echo "=============================================================="
rm -f src/bootmenu/*.o src/bootmenu/*.d "${BOOTMENU}.img" "${BOOTMENU}.elf" "${BOOTMENU}.lst" "${BOOTMENU}.map"
make -f Makefile.bootmenu TARGET="$BOOTMENU" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BMCOLECO (${COLECO}.img)"
echo "=============================================================="
rm -f src/coleco/*.o src/coleco/*.d build/coleco/kernel.o build/coleco/logging.o "${COLECO}.img" "${COLECO}.elf" "${COLECO}.lst" "${COLECO}.map"
make -f Makefile.coleco TARGET="$COLECO" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BM2600 (${A2600}.img)"
echo "=============================================================="
rm -f src/a2600/*.o src/a2600/*.d build/a2600/kernel.o build/a2600/logging.o "${A2600}.img" "${A2600}.elf" "${A2600}.lst" "${A2600}.map"
make -f Makefile.a2600 TARGET="$A2600" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BMFBNEO (${FBNEO}.img)"
echo "=============================================================="
"$SRC_DIR/get_fbneo.sh"
rm -f src/fbneo/*.o src/fbneo/*.d build/fbneo/kernel.o build/fbneo/logging.o "${FBNEO}.img" "${FBNEO}.elf" "${FBNEO}.lst" "${FBNEO}.map"
make -f Makefile.fbneo TARGET="$FBNEO" -j"$(nproc)"
FBNEO_END_HEX=$(aarch64-none-elf-nm -n "${FBNEO}.elf" | awk '$3 == "_end" { print $1; exit }')
FBNEO_IMG_BYTES=$(wc -c < "${FBNEO}.img")
echo "  ${FBNEO}.img: ${FBNEO_IMG_BYTES} bytes, _end=0x${FBNEO_END_HEX} (limit 0x0C080000)"
if [ -n "$FBNEO_END_HEX" ] && [ $((0x$FBNEO_END_HEX)) -gt $((0x0C080000)) ]
then
    echo "ERROR: ${FBNEO}.elf _end (0x${FBNEO_END_HEX}) exceeds MEM_KERNEL_END (0x0C080000)!" >&2
    exit 1
fi
echo
echo "Built $KERNEL, ${BOOTMENU}.img, ${COLECO}.img, ${A2600}.img, and ${FBNEO}.img for $BOARD"
