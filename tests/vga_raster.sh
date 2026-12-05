#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror tests/vga_raster_test.c firmware/common/vga_raster.c firmware/common/vgatext.c firmware/common/ipc.c -o "$tmp/vga_raster_test"
"$tmp/vga_raster_test"
