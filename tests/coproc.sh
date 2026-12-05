#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I firmware/common \
  tests/coproc_test.c firmware/common/coproc.c firmware/common/sha256.c \
  firmware/common/ipc.c -o "$tmp/coproc_test"
"$tmp/coproc_test"
