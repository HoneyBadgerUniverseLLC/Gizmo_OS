#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror tests/fat_ro_test.c firmware/common/fat_ro.c -o "$tmp/fat_ro_test"
"$tmp/fat_ro_test"
