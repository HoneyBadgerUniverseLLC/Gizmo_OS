"""Test the generated native stripe through the real CPU and C coprocessor model."""
import sys,random
from pathlib import Path
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/"tools"))
from hb_life import step,units,join
from hb_life_gizmo import build_worker
from storage_test import Session
from storage_model import StorageModel,make_volume
from coproc_model import CoprocModel
rng=random.Random(6502)
for data in (bytes.fromhex("000e0000"),bytes.fromhex("00ff8100ff00"),bytes(rng.randrange(256) for _ in range(10))):
    path=build_worker(data)
    m=CoprocModel(StorageModel(make_volume(app=path.read_bytes())),graphics=True)
    try:
        s=Session(m)
        s.command(b"run APP.BIN\r",b"HBLIFE "+step(data).hex().encode()+b"\r\n\r\n")
    finally:m.close()
for i in range(1000):
    board=bytes(rng.randrange(256) for _ in range(8))
    assert join({k:step(v) for k,v in units(board).items()})==step(b"\0"+board+b"\0")
print("PASS native VGA stripe model and 1000 generation partition cases")
