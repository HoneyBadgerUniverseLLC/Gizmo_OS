#!/bin/sh
# Host test for the memory-load action loop state machine. Compiles
# firmware/common/action.c and memload.c unchanged and asserts the operand
# patch sequence the firmware applies as the 65C02 runs the copy loop.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/action_test.c firmware/common/action.c firmware/common/memload.c \
    -o "$tmp/action_test"
"$tmp/action_test"
