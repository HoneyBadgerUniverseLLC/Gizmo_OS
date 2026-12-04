#!/bin/sh
# Host test for the RIA bus decode layer. Compiles firmware/ria/bus_decode.c
# unchanged and asserts the CS/RWB/D0-D7/A0-A4 extraction from a captured
# pin word.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/ria \
    tests/bus_decode_test.c firmware/ria/bus_decode.c \
    -o "$tmp/bus_decode_test"
"$tmp/bus_decode_test"
