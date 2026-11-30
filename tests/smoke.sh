#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Iinclude src/main.c src/shell.c -o "$tmp/gizmo"
printf 'help\nversion\nabout\nunknown\nexit\n' | "$tmp/gizmo" > "$tmp/out"
grep -q 'help  version  about  exit' "$tmp/out"
grep -q 'Gizmo 0.1.0-dev' "$tmp/out"
grep -q 'native RP6502 shell' "$tmp/out"
grep -q 'Unknown command' "$tmp/out"
echo 'Host smoke test passed'
