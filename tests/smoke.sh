#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Iinclude src/main.c src/shell.c src/platform.c -o "$tmp/gizmo"

# A line longer than GIZMO_LINE_MAX-1 characters, to exercise overflow
# detection and recovery.
long=$(printf '%090d' 0)

{
    printf 'help \r\n'
    printf 'version\n'
    printf 'about\r'
    printf 'sysinfo\n'
    printf 'pwd\n'
    printf 'ls\n'
    printf 'unknown\n'
    printf '   \t \n'
    printf '  help  \n'
    printf '%s\n' "$long"
    printf 'help'
} | "$tmp/gizmo" > "$tmp/out"

grep -q 'Show commands' "$tmp/out"
grep -q 'Gizmo OS 0.1.0-dev' "$tmp/out"
grep -q 'native RP6502 shell' "$tmp/out"
grep -q 'Platform: host test' "$tmp/out"
grep -q 'pwd: native target only' "$tmp/out"
grep -q 'ls: native target only' "$tmp/out"
[ "$(grep -c 'Unknown command' "$tmp/out")" -eq 1 ]
[ "$(grep -c 'Command too long' "$tmp/out")" -eq 1 ]
echo 'Host smoke test passed'
