#!/bin/sh
# Storage ABI write commands (built with GIZMO_STORAGE_WRITE).
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -DGIZMO_STORAGE_WRITE=1 \
  -Ifirmware/common tests/storage_service_write_test.c \
  firmware/common/storage_service.c firmware/common/fat_rw.c \
  firmware/common/fat_ro.c -o "$tmp/t"
"$tmp/t"
