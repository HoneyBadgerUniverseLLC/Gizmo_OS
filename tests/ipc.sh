#!/bin/sh
# Host test for the RIA<->VGA interprocessor protocol. Compiles
# firmware/common/ipc.c unchanged and asserts framing, checksum, stream
# resync, version negotiation, mismatch failure and timeout behavior.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror \
    -I firmware/common \
    tests/ipc_test.c firmware/common/ipc.c \
    -o "$tmp/ipc_test"
"$tmp/ipc_test"
