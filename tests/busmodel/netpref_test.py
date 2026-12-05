from pathlib import Path
import sys
from storage_test import Session,run_until,PROMPT
from storage_model import StorageModel,make_volume
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools"))
from gizmo_pkg import read_package
_,image=read_package(ROOT/"build/sdk/netpref.gpk")
for action,expected in [(b"vn\x1b",[]),(b"vyfixture\rfixture-pass\r\x1b",[0x3a]),(b"fn\x1b",[]),(b"fy\x1b",[0x3b]),(b"u\x1b",[0x3c])]:
    storage=StorageModel(make_volume(app=image))
    class Mailbox:
        calls=[]
        def execute(self,ram,cmd):
            if cmd<0x30:return storage.execute(ram,cmd)
            self.calls.append(cmd);ram[0xf100]=0
            if cmd==0x3a:
                assert bytes(ram[0xf000:0xf015])==bytes([7,12])+b"fixturefixture-pass"
            return 0
    try:
        s=Session(storage);m=Mailbox();s.machine.ria.storage=m;sp=s.cpu.sp;before=len(s.machine.ria.tx)
        s.machine.ria.feed_rx(b"run APP.BIN\r")
        assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(b"c connect s send r read x close Esc exit: "))
        s.machine.ria.feed_rx(action)
        assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(PROMPT))
        out=bytes(s.machine.ria.tx[before:])
        assert b"fixture-pass" not in out,out
        assert m.calls==expected+[0x36],m.calls
        assert bytes(s.machine.ria.xram[0xf000:0xf100])==bytes(256)
        assert s.cpu.sp==sp
        print("PASS NETPREF",action[:2],m.calls)
    finally:storage.close()
