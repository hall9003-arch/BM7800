#!/bin/sh
#
# version.sh - prints the BM7800 version from VERSION and git.
#

cd "$(dirname "$0")/.." || exit 1
semver=$(cat VERSION 2>/dev/null) || semver=dev
if git=$(git rev-parse --short HEAD 2>/dev/null); then
    if ! git diff --quiet --ignore-submodules HEAD 2>/dev/null; then
        git="$git-dirty"
    fi
else
    git=unknown
fi
case "$1" in
--semver) echo "$semver" ;;
--git) echo "$git" ;;
*) echo "$semver ($git)" ;;
esac
