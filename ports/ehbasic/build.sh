#!/bin/sh
# Build the separately licensed interpreter from a local upstream checkout.
set -eu
cd "$(dirname "$0")/../.."
src=${EHBASIC_SRC:-$HOME/Gizmo-upstream/ehbasic}
cc=${CC65_BIN:-$HOME/Gizmo-upstream/cc65/bin}
[ "$(git -C "$src" rev-parse HEAD)" = 703b053786158da4c2a79b653bf5f7d86f81724e ] || { echo 'Unsupported EhBASIC revision'; exit 1; }
mkdir -p build/ehbasic
git -C "$src" show HEAD:src/basic.s > build/ehbasic/upstream.s
python3 - <<'PY'
from pathlib import Path
import os
p=Path("build/ehbasic/upstream.s")
s=p.read_text()
old='Ram_base          = $0200'
assert s.count(old)==1
s=s.replace(old,'Ram_base          = $5000')
# Native boot already verifies SRAM through $FEFF. Avoid a second destructive
# RAM sizing pass within the fixed interpreter arena; retain diagnostic option.
mode=os.environ.get("EHBASIC_FULL_SCAN","0")
assert mode in ("0","1")
if mode=="0":
    old='      LDY   #$00              ; else clear Y\n                              ; character was null so get memory size the hard way'
    assert s.count(old)==1
    s=s.replace(old, '''      LDA   #<Ram_top
      STA   Itempl
      LDA   #>Ram_top
      STA   Itemph
      JMP   LAB_2DB6
''' + old)
p.with_name("basic.s").write_text(s)
PY
"$cc/ca65" --cpu 65c02 build/ehbasic/basic.s -o build/ehbasic/basic.o
"$cc/ca65" --cpu 65c02 ports/ehbasic/monitor.s -o build/ehbasic/monitor.o
"$cc/ld65" -C ports/ehbasic/gizmo.cfg -m build/ehbasic/ehbasic.map -Ln build/ehbasic/ehbasic.lbl -o build/ehbasic/EHBASIC.BIN build/ehbasic/monitor.o build/ehbasic/basic.o
python3 - <<'PY'
from pathlib import Path
p=Path("build/ehbasic/EHBASIC.BIN")
b=p.read_bytes()
assert 4096<len(b)<=0x3000
assert b"Derived from EhBASIC" in b
print(f"EhBASIC binary: {len(b)} bytes")
PY
