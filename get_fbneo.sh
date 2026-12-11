#!/bin/bash
#
# get_fbneo.sh - downloads and caches a pinned snapshot of libretro/FBNeo
# into third_party/fbneo/ (not checked into git because upstream is ~450 MB).
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
FBNEO_COMMIT="9ca62cec02f6b9a59213bfb510ab42951c1d27a3"
FBNEO_DIR="$SRC_DIR/third_party/fbneo"
CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/bm7800/fbneo"
TARBALL="$CACHE_DIR/FBNeo-${FBNEO_COMMIT}.tar.gz"
STAMP="$FBNEO_DIR/.bmfbneo_commit"

if [ -f "$STAMP" ] && [ "$(cat "$STAMP")" = "$FBNEO_COMMIT" ] && [ -f "$FBNEO_DIR/src/burner/libretro/libretro.cpp" ]
then
    exit 0
fi

mkdir -p "$CACHE_DIR"
if [ ! -s "$TARBALL" ]
then
    echo "Downloading libretro/FBNeo (${FBNEO_COMMIT:0:10})..."
    URL="https://github.com/libretro/FBNeo/archive/${FBNEO_COMMIT}.tar.gz"
    if command -v curl >/dev/null 2>&1
    then
        curl -fsSL --retry 3 -o "${TARBALL}.tmp" "$URL"
    else
        wget -q -O "${TARBALL}.tmp" "$URL"
    fi
    mv "${TARBALL}.tmp" "$TARBALL"
else
    echo "Using cached FBNeo archive ($TARBALL)"
fi

echo "Extracting libretro/FBNeo into third_party/fbneo..."
rm -rf "$FBNEO_DIR"
mkdir -p "$FBNEO_DIR"
tar -xzf "$TARBALL" --strip-components=1 -C "$FBNEO_DIR"
printf '%s\n' "$FBNEO_COMMIT" > "$STAMP"
