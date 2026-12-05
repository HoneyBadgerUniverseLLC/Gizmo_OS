"""Optional full instruction-model test of the separate EhBASIC port."""
from pathlib import Path
import os
from py65.devices.mpu65c02 import MPU
from machine import Machine
from storage_model import StorageModel, make_volume
from storage_test import kernel_image, PROMPT

ROOT = Path(__file__).resolve().parents[2]

class Bus:
    def __init__(self, machine):
        self.machine = machine
    def __getitem__(self, address):
        return self.machine.read(address)
    def __setitem__(self, address, value):
        self.machine.write(address, value)

image = Path(os.environ.get("EHBASIC_IMAGE", str(ROOT / "build/ehbasic/EHBASIC.BIN"))).read_bytes()
storage = StorageModel(make_volume(app=image))
m = Machine()
m.load_image(kernel_image())
m.ria.storage = storage
cpu = MPU(memory=Bus(m), pc=None)

def until(predicate, limit=5000000):
    for _ in range(limit):
        cpu.step()
        if predicate():
            return
    raise AssertionError((hex(cpu.pc), bytes(m.ria.tx[-600:])))

try:
    until(lambda: m.ria.tx.endswith(PROMPT))
    sp = cpu.sp
    m.ria.feed_rx(b"run APP.BIN\r")
    until(lambda: cpu.pc == 0x2000)
    cold_start_cycles = cpu.processorCycles
    until(lambda: b"Ready\r\n" in m.ria.tx and cpu.pc == 0x2019)
    print("Cold-start CPU cycles:", cpu.processorCycles - cold_start_cycles)
    assert b"44031 Bytes free" in m.ria.tx
    print("COLD:", repr(bytes(m.ria.tx[-400:])))
    for cmd, result in (
        (b'PRINT 2+3*4\r', b' 14\r\n'),
        (b'10 FOR I=1 TO 3\r', None),
        (b'20 PRINT I\r', None),
        (b'30 NEXT I\r', None),
        (b'RUN\r', b' 1\r\n 2\r\n 3\r\n'),
        (b'PRINT "GIZMO"\r', b'GIZMO\r\n'),
        (b'PRINT FRE(0)\r', b'-21543\r\n'),
        (b'SAVE "TEST.BAS"\r', b'Function call'),
    ):
        start = len(m.ria.tx)
        m.ria.feed_rx(cmd)
        until(lambda: not m.ria.rx and cpu.pc == 0x2019 and (result is None or b"Ready\r\n" in m.ria.tx[start:]))
        out=bytes(m.ria.tx[start:])
        if result:
            assert result.lower() in out[len(cmd)+1:].lower(), (cmd, out)
        print("PASS", repr(cmd), repr(out))
    m.ria.feed_rx(b"\x1b")
    until(lambda: m.ria.tx.endswith(PROMPT))
    assert cpu.sp == sp
    start = len(m.ria.tx)
    m.ria.feed_rx(b"version\r")
    until(lambda: len(m.ria.tx)>start and m.ria.tx.endswith(PROMPT))
    assert b"GizmoOS 0.1.0-dev / ABI 1.0" in m.ria.tx[start:]
    assert cpu.sp == sp
    print("PASS EhBASIC cold start, arithmetic, stored program, strings, FRE, exit and shell recovery")
finally:
    storage.close()
