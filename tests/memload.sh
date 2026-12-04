#!/bin/sh
# Host test for the memory-load bootstrap loop encoder. Compiles
# firmware/common/memload.c unchanged and asserts the loop machine code and
# the operand offsets the RIA patches while the 65C02 runs it.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/memload_test.c firmware/common/memload.c \
    -o "$tmp/memload_test"
"$tmp/memload_test"
