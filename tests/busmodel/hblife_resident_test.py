import sys
from pathlib import Path
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/"tools"))
from hb_life import step
from storage_test import Session,run_until,PROMPT
from storage_model import StorageModel,make_volume
from coproc_model import CoprocModel
m=CoprocModel(StorageModel(make_volume(app=(root/"build/sdk/hblife-resident.bin").read_bytes())),graphics=True)
try:
    s=Session(m)
    tx=s.machine.ria.tx
    s.machine.ria.feed_rx(b"run APP.BIN\r")
    assert run_until(s.cpu,s.machine,lambda:tx.endswith(b"HBREADY\r\n"))
    for data in (bytes.fromhex("000e0000"),bytes.fromhex("00ff8100"),bytes.fromhex("00000408")):
        start=len(tx)
        s.machine.ria.feed_rx(data.hex().encode())
        assert run_until(s.cpu,s.machine,lambda:len(tx)>start and tx.endswith(b"HBREADY\r\n"))
        assert bytes(tx[start:])==b"HBLIFE "+step(data).hex().encode()+b"\r\nHBREADY\r\n",bytes(tx[start:])
    s.machine.ria.feed_rx(b"q")
    assert run_until(s.cpu,s.machine,lambda:tx.endswith(PROMPT))
    assert b"HBBYE\r\n" in tx
finally:m.close()
print("PASS resident native worker: 3 work units, one launch, clean quit")
