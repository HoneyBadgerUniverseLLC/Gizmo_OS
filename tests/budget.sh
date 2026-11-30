#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

elf=build/llvm-mos/release/gizmo/gizmo.elf
rom=build/llvm-mos/release/gizmo/gizmo.rp6502

if [ ! -f "$elf" ] || [ ! -f "$rom" ]; then
    echo "Release build missing; run: cmake --build --preset llvm-mos/Release" >&2
    exit 1
fi

prefix="${LLVM_MOS_PREFIX:-$HOME/.local/opt/llvm-mos-v23.4.0}"
llvm_size="${LLVM_MOS_BIN:-$prefix/bin}/llvm-size"

if [ ! -x "$llvm_size" ]; then
    echo "llvm-size not found at $llvm_size; set LLVM_MOS_BIN." >&2
    exit 1
fi

exec python3 tools/gizmo_size.py "$elf" "$rom" \
    --llvm-size "$llvm_size" --check
