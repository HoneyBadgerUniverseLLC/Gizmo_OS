#!/bin/sh
# Host test for the VGA text console buffer. Compiles firmware/common/vgatext.c
# unchanged and asserts clear/write, CR/LF, line wrap, scrolling and backspace.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/vgatext_test.c firmware/common/vgatext.c \
    -o "$tmp/vgatext_test"
"$tmp/vgatext_test"
