#!/bin/sh
# Real-world FAT32 geometry: 4 KiB clusters, ~977k clusters, multi-cluster
# root directory and a fragmented file. Uses synthesised sectors, so it
# covers the owner drive's dimensions without allocating 4 GiB.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror tests/fat_ro_geometry_test.c \
  firmware/common/fat_ro.c -o "$tmp/fat_ro_geometry_test"
"$tmp/fat_ro_geometry_test"
