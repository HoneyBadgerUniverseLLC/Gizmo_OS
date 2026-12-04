#!/bin/sh
# Host test for the RIA PHI2 divider math. Compiles firmware/ria/phi2.c
# unchanged and asserts the divider quantization and range clamping.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/ria \
    tests/phi2_test.c firmware/ria/phi2.c \
    -o "$tmp/phi2_test"
"$tmp/phi2_test"
