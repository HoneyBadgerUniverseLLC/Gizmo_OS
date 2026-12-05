#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I firmware/common tests/net_client_test.c firmware/common/net_client_protocol.c -o "$tmp/test"
"$tmp/test"
