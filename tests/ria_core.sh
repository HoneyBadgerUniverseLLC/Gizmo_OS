#!/bin/sh
# Host tests for the RIA firmware core and console task. Compiles
# firmware/common sources unchanged and drives them the way the PIO/DMA bus
# layer and USB CDC will, asserting the safe-startup ordering,
# register-window semantics, FIFO bounds and console data movement.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/ria_core_test.c firmware/common/ria_core.c \
    -o "$tmp/ria_core_test"
"$tmp/ria_core_test"

"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/ria_console_test.c firmware/common/ria_core.c firmware/common/ria_console.c \
    -o "$tmp/ria_console_test"
"$tmp/ria_console_test"
