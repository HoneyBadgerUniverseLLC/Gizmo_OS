"""Run TesseraGrid binary through native FAT loader and check Life evolution."""
from pathlib import Path
import sys
from storage_test import Session, run_until, PROMPT
from storage_model import StorageModel, make_volume
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from gizmo_pkg import read_package
_, image = read_package(ROOT / "build/sdk/tessera.gpk")
storage = StorageModel(make_volume(app=image))
try:
    s = Session(storage)
    sp = s.cpu.sp
    s.machine.ria.feed_rx(b"run APP.BIN\r")
    assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(b"........\r\n"))
    start=len(s.machine.ria.tx)
    s.machine.ria.feed_rx(b"n\x1b")
    assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(PROMPT))
    out=bytes(s.machine.ria.tx[start:])
    assert b"+.......\r\n#.#.....\r\n.##.....\r\n.#......\r\n" in out, out
    assert s.cpu.sp==sp
    print("PASS TesseraGrid native glider evolution and shell return")
finally:
    storage.close()
