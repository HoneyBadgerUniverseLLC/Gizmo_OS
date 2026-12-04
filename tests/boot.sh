#!/bin/sh
# Host test for the RIA boot orchestrator. Compiles firmware/common/boot.c
# and ria_core.c unchanged and asserts the safe startup ordering: wait for
# board verification, load+verify the image, set the vector, release reset,
# and never start the CPU on bad memory.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/boot_test.c firmware/common/boot.c firmware/common/ria_core.c \
    -o "$tmp/boot_test"
"$tmp/boot_test"
