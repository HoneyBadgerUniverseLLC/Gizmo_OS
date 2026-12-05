#!/bin/sh
# MSC write path (compiled with GIZMO_STORAGE_WRITE only).
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -DGIZMO_STORAGE_WRITE=1 \
  -Itests/mock_storage -Ifirmware/common -Ifirmware/ria/usb_host \
  tests/storage_host_write_test.c firmware/ria/usb_host/storage_host.c \
  firmware/common/fat_ro.c -o "$tmp/t"
"$tmp/t"
