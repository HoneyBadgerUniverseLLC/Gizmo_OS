#!/bin/sh
# Direct-connection diagnostics: crypto vectors, protocol state machine and
# the Mac client against the real firmware protocol code on loopback.
# Nothing leaves the loopback interface and no device is contacted.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Ifirmware/common \
  tests/sha256_test.c firmware/common/sha256.c -o "$tmp/sha256_test"
"$tmp/sha256_test"

"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Ifirmware/common \
  tests/net_diag_test.c firmware/common/net_diag.c firmware/common/sha256.c \
  -o "$tmp/net_diag_test"
"$tmp/net_diag_test"

python3 tools/gizmo_diag.py --selftest
