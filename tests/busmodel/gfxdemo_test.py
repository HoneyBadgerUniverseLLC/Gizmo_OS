"""Exercise native drawing protocol through the kernel and the C graphics service."""
from pathlib import Path
import sys
from storage_test import Session, run_until, PROMPT
from storage_model import StorageModel, make_volume
from coproc_model import CoprocModel
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools"))
from gizmo_pkg import read_package
_,image=read_package(ROOT/"build/sdk/gfxdemo.gpk")
for supported in (False,True):
    m=CoprocModel(StorageModel(make_volume(app=image)),graphics=supported)
    try:
        s=Session(m);s.machine.ria.storage=m;sp=s.cpu.sp
        start=len(s.machine.ria.tx);s.machine.ria.feed_rx(b"run APP.BIN\r")
        if supported:
            assert run_until(s.cpu,s.machine,lambda:len(m.jobs)==18 and m.result is None)
            s.machine.ria.feed_rx(b"q")
        assert run_until(s.cpu,s.machine,lambda:len(s.machine.ria.tx)>start and s.machine.ria.tx.endswith(PROMPT))
        out=bytes(s.machine.ria.tx)
        assert (b"Graphics demo complete." if supported else b"Graphics unavailable") in out,out
        assert s.cpu.sp==sp
        if supported: assert m.jobs[-1]==(0x41,b"\0") and m.completed==19,m.jobs
        else: assert len(m.jobs)==1,m.jobs
        print("PASS GFXDEMO", "native drawing and text restoration" if supported else "old VGA refusal")
    finally:m.close()
