from pathlib import Path
import sys
from storage_test import Session,run_until,PROMPT
from storage_model import StorageModel,make_volume
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools"))
from gizmo_pkg import read_package
_,image=read_package(ROOT/"build/sdk/sound.gpk")
for supported in (False,True):
    storage=StorageModel(make_volume(app=image))
    class Mailbox:
        calls=[]
        def execute(self,ram,cmd):
            if cmd<0x50:return storage.execute(ram,cmd)
            self.calls.append(cmd);ram[0xf100]=0
            if cmd==0x51:
                q=bytes(ram[0xf000:0xf00f]);assert q[0]==14 and q[1] in (0,1,2) and q[2]==1
                assert int.from_bytes(q[3:7],"little") in (261626,329628,391995)
                assert int.from_bytes(q[9:11],"little")==1800
            return 0 if supported else 7
    try:
        s=Session(storage);m=Mailbox();s.machine.ria.storage=m;sp=s.cpu.sp;before=len(s.machine.ria.tx)
        s.machine.ria.feed_rx(b"run APP.BIN\r")
        if supported:
            assert run_until(s.cpu,s.machine,lambda:m.calls==[0x50,0x51,0x51,0x51])
            s.machine.ria.feed_rx(b"q")
        assert run_until(s.cpu,s.machine,lambda:len(s.machine.ria.tx)>before and s.machine.ria.tx.endswith(PROMPT))
        assert s.cpu.sp==sp
        assert m.calls==([0x50,0x51,0x51,0x51,0x52] if supported else [0x50,0x52]),m.calls
        print("PASS SOUND native note/mute" if supported else "PASS SOUND unsupported RIA")
    finally:storage.close()
