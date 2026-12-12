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

if [ -f "$STAMP" ] && [ "$(cat "$STAMP")" = "${FBNEO_COMMIT}-p1" ] && [ -f "$FBNEO_DIR/src/burner/libretro/libretro.cpp" ]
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

# Patch burn/snd/mpeg_audio.{h,cpp} to use setjmp/longjmp instead of C++
# throw/try/catch so FBNeo compiles cleanly under bare-metal -fno-exceptions.
python3 - "$FBNEO_DIR/src/burn/snd/mpeg_audio.h" "$FBNEO_DIR/src/burn/snd/mpeg_audio.cpp" <<'PYEOF'
import sys

h_path, cpp_path = sys.argv[1], sys.argv[2]

with open(h_path, "r", encoding="utf-8") as f:
    h = f.read()
if "setjmp.h" not in h:
    h = h.replace("#pragma once\n", "#pragma once\n#include <setjmp.h>\n", 1)
    h = h.replace("struct limit_hit {};", "struct limit_hit {};\n\tjmp_buf limit_jmp;", 1)
    h = h.replace("throw limit_hit();", "longjmp(limit_jmp, 1);")
    with open(h_path, "w", encoding="utf-8") as f:
        f.write(h)

with open(cpp_path, "r", encoding="utf-8") as f:
    c = f.read()
c = c.replace("try {", "if (setjmp(limit_jmp) == 0) {")
c = c.replace("} catch(limit_hit) {", "} else {")
with open(cpp_path, "w", encoding="utf-8") as f:
    f.write(c)
PYEOF

printf '%s\n' "${FBNEO_COMMIT}-p1" > "$STAMP"
