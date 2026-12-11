#!/bin/bash
#
# clean_all.sh - cleans BM7800 kernel, ProSystem objects, and circle-stdlib.
#
#   ./clean_all.sh [--keep-sdcard]
#

if [ ! -f sdcard/config.txt ]
then
    echo "Must be run from the BM7800 root directory." >&2
    exit 1
fi

KEEP_SDCARD=0
case "${1:-}" in
    "") ;;
    --keep-sdcard) KEEP_SDCARD=1 ;;
    *) echo "Usage: $0 [--keep-sdcard]" >&2; exit 1 ;;
esac

echo "Cleaning..."
SRC_DIR=$(pwd)

if [ -f third_party/circle-stdlib/Config.mk ]
then
    make clean >/dev/null 2>&1
    make -f Makefile.bootmenu clean >/dev/null 2>&1
fi
if [ "$KEEP_SDCARD" -eq 1 ]
then
    find build -mindepth 1 -maxdepth 1 ! -name sdcard ! -name bootmenu ! -name coleco-kernels ! -name a2600-kernels ! -name fbneo-kernels -exec rm -rf {} + 2>/dev/null
else
    rm -rf build
fi
rm -f kernel*.img kernel*.elf kernel*.lst kernel*.map \
      bootmenu-*.img bootmenu-*.elf bootmenu-*.lst bootmenu-*.map \
      bmcoleco-*.img bmcoleco-*.elf bmcoleco-*.lst bmcoleco-*.map \
      bm2600-*.img bm2600-*.elf bm2600-*.lst bm2600-*.map \
      bmfbneo-*.img bmfbneo-*.elf bmfbneo-*.lst bmfbneo-*.map \
      src/coleco/*.o src/coleco/*.d \
      src/a2600/*.o src/a2600/*.d \
      src/fbneo/*.o src/fbneo/*.d

if [ -d "$SRC_DIR/third_party/circle-stdlib/.git" ] || [ -f "$SRC_DIR/third_party/circle-stdlib/.git" ]
then
    cd "$SRC_DIR/third_party/circle-stdlib" || exit 1
    find . -name config.cache -exec rm -f {} \;
    make clean >/dev/null 2>&1
    make mrproper >/dev/null 2>&1
    rm -rf build install
    git reset -q --hard
    git clean -q -fdx

    for lib in libs/circle libs/circle-newlib
    do
        if [ -e "$lib/.git" ]
        then
            (cd "$lib" && git reset -q --hard && git clean -q -fdx)
        fi
    done
    if [ -e "libs/circle/addon/wlan/hostap/.git" ]
    then
        (cd libs/circle/addon/wlan/hostap && git reset -q --hard && git clean -q -fdx)
    fi
fi

echo "Clean."
