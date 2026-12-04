#!/bin/sh
# Host test for the RIA firmware core. Compiles firmware/common/ria_core.c
# unchanged and drives it the way the PIO/DMA bus layer will, asserting the
# safe-startup ordering, register-window semantics and FIFO bounds.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/ria_core_test.c firmware/common/ria_core.c \
    -o "$tmp/ria_core_test"
"$tmp/ria_core_test"
