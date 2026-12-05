#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Ifirmware/common \
  tests/sha256_test.c firmware/common/sha256.c -o "$tmp/sha256_test"
"$tmp/sha256_test"
