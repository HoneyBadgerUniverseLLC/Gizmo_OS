from pathlib import Path
import sys
from cpu6502 import Cpu
from machine import Machine
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from gizmo_pkg import read_package
meta, image = read_package(ROOT / "build/sdk/hello.gpk")
machine = Machine()
machine.load_image((ROOT / "build/kernel/gizmo-kernel.bin").read_bytes())
base = meta["load"]
machine.sram[base:base+len(image)] = image
# Model-only loader trampoline: JSR $2000 followed by a return marker.
machine.sram[0x1000:0x1006] = bytes.fromhex("20 00 20 8d 00 0f")
machine.sram[0x0f00] = 0xff
machine.ria.set_reset_vector(0x1000)
cpu = Cpu(machine.read, machine.write)
cpu.reset()
for _ in range(10000):
    cpu.step()
    if machine.sram[0x0f00] == 0:
        break
else:
    raise AssertionError("SDK application did not return")
assert cpu.sp == 0xff
assert machine.ria.tx == b"Hello from a native GizmoOS application!\r\n"
print("PASS native SDK application, package validation, BRK console, RTS return")
