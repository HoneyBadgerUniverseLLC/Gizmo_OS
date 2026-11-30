#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Iinclude src/main.c src/shell.c src/platform.c -o "$tmp/gizmo"
printf 'help\nversion\nabout\nsysinfo\npwd\nls\nunknown\nexit\n' | "$tmp/gizmo" > "$tmp/out"
grep -q 'Show commands' "$tmp/out"
grep -q 'Gizmo OS 0.1.0-dev' "$tmp/out"
grep -q 'native RP6502 shell' "$tmp/out"
grep -q 'Unknown command' "$tmp/out"
grep -q 'Platform: host test' "$tmp/out"
grep -q 'pwd: native target only' "$tmp/out"
grep -q 'ls: native target only' "$tmp/out"
echo 'Host smoke test passed'
