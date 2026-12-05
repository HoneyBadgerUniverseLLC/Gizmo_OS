#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror tests/keyboard_test.c firmware/common/keyboard.c firmware/common/ria_core.c firmware/common/ria_console.c -o "$tmp/keyboard_test"
"$tmp/keyboard_test"
