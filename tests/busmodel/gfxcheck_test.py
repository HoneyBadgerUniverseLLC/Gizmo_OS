"""Display bring-up app: reference image, telemetry report and clean exit.

The app draws the firmware's deterministic pattern through the real graphics
service, presents it once, then reads the display counters. Two runs: one
where the worker provides telemetry (as gfx5 does on hardware) and one where
it does not (older firmware), which must be reported rather than misread.
"""
import ctypes as c
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from storage_test import Session, run_until, PROMPT  # noqa: E402
from storage_model import StorageModel, make_volume  # noqa: E402
from coproc_model import CoprocModel  # noqa: E402
from gizmo_pkg import read_package  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
_, image = read_package(ROOT / "build/sdk/gfxcheck.gpk")


def pixel(canvas, x, y):
    return c.cast(canvas, c.POINTER(c.c_uint8))[y * 160 + x // 2] >> (4 if x & 1 else 0) & 15


def run(stats):
    m = CoprocModel(StorageModel(make_volume(app=image)), graphics=True)
    m.stats = stats
    s = Session(m)
    try:
        start = len(s.machine.ria.tx)
        sp = s.cpu.sp
        s.machine.ria.feed_rx(b"run APP.BIN\r")
        assert run_until(s.cpu, s.machine,
                         lambda: any(op == 0x48 for op, _ in m.jobs)), "no PRESENT"
        ops = [op for op, _ in m.jobs]
        assert ops[:3] == [0x41, 0x4a, 0x48], ops
        # The presented buffer holds the reference image.
        assert pixel(m.gfx, 0, 0) == 1 and pixel(m.gfx, 39, 0) == 1
        assert pixel(m.gfx, 40, 0) == 2 and pixel(m.gfx, 280, 0) == 8
        assert pixel(m.gfx, 0, 130) == 8 and pixel(m.gfx, 319, 130) == 10
        assert pixel(m.gfx, 0, 200) == 12 and pixel(m.gfx, 319, 200) == 15
        s.machine.ria.feed_rx(b" ")
        assert run_until(s.cpu, s.machine,
                         lambda: s.machine.ria.tx.endswith(PROMPT))
        assert s.cpu.sp == sp, "stack must balance across the app"
        return [op for op, _ in m.jobs], bytes(s.machine.ria.tx[start:]).decode()
    finally:
        m.close()


ops, out = run({0: 0x12345678, 1: 7, 2: 0, 3: 3})
assert [o for o in ops if o == 0x4b] == [0x4b] * 4, ops
for line in ("presented 12345678", "deferred  00000007",
             "pio stall 00000000", "plane skew 00000003"):
    assert line in out, (line, out)
assert "Display check complete" in out and "n/a" not in out
print("PASS reference image, telemetry report and clean exit")

ops, out = run({})
assert "presented n/a" in out and "plane skew n/a" in out, out
assert "Display check complete" in out
print("PASS telemetry absent on an older worker is reported as n/a")

# A worker that refuses the selftest must exit without corrupting the stack.
m = CoprocModel(StorageModel(make_volume(app=image)), graphics=True)
m.reject.add(0x4a)
s = Session(m)
start = len(s.machine.ria.tx)
sp = s.cpu.sp
s.machine.ria.feed_rx(b"run APP.BIN\r")
assert run_until(s.cpu, s.machine, lambda: any(op == 0x4a for op, _ in m.jobs))
assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(PROMPT))
assert not any(op == 0x48 for op, _ in m.jobs), "must not present a refused frame"
assert s.cpu.sp == sp
assert b"Graphics unavailable" in s.machine.ria.tx[start:]
m.close()
print("PASS refused selftest exits cleanly without presenting")
