#!/bin/sh
set -eu
cd "$(dirname "$0")"
SDK=${LLVM_MOS_SDK:-$HOME/.local/opt/llvm-mos-v23.4.0}
mkdir -p ../build/kernel
"$SDK/bin/clang" --target=mos -mcpu=mos65c02 -c src/reset.s -o ../build/kernel/reset.o
"$SDK/bin/clang" --target=mos -mcpu=mos65c02 -c src/shell.s -o ../build/kernel/shell.o
"$SDK/bin/ld.lld" -T link.ld ../build/kernel/reset.o ../build/kernel/shell.o -o ../build/kernel/gizmo-kernel.elf
"$SDK/bin/llvm-objcopy" -O binary ../build/kernel/gizmo-kernel.elf ../build/kernel/gizmo-kernel.bin
python3 - <<'PY'
from pathlib import Path
b=Path('../build/kernel/gizmo-kernel.bin').read_bytes()
assert len(b)==0x10000-0x200, len(b)
assert b[-4:-2]==b'\x00\x02', b[-6:]
assert b'GizmoOS native kernel' in b
print('Kernel image and reset vector verified')
PY
