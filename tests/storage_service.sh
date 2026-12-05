#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Ifirmware/common \
  tests/storage_service_test.c firmware/common/storage_service.c \
  firmware/common/fat_ro.c -o "$tmp/storage_service_test"
"$tmp/storage_service_test"
