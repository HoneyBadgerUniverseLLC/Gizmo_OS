#!/bin/sh
# Safe FAT write layer: create/delete/rename with fault injection.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Ifirmware/common \
  tests/fat_rw_test.c firmware/common/fat_rw.c firmware/common/fat_ro.c \
  -o "$tmp/fat_rw_test"
"$tmp/fat_rw_test"
