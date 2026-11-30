#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$(pwd)
target="$root/build/llvm-mos/release/gizmo"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
printf 'synthetic test data\n' > fixture.txt
mkdir sample
printf 'help\nversion\nsysinfo\npwd\nls\nls /no-such-gizmo-directory\nexit\n' | "$target/rp6502-emu" "$target/gizmo.rp6502" --headless --phi2 0 --save-dir "$tmp/save" > out
grep -q 'Platform: RP6502 / 65C02' out
grep -q 'CPU clock: 8000 kHz' out
grep -q 'fixture.txt' out
grep -q '\[DIR\] sample' out
grep -q 'ls: /no-such-gizmo-directory: not found' out
echo 'Native emulator smoke test passed'
