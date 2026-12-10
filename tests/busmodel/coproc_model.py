"""Actual C worker, with simulated mailbox transport latency."""
import ctypes as c
import subprocess
import tempfile
from pathlib import Path

class Job(c.Structure):
    _fields_=[("id",c.c_uint16),("op",c.c_uint8),("len",c.c_uint8),("args",c.c_uint8*61)]
class Result(c.Structure):
    _fields_=[("id",c.c_uint16),("op",c.c_uint8),("status",c.c_uint8),("len",c.c_uint8),("data",c.c_uint8*32)]

class CoprocModel:
    def __init__(self, storage, graphics=False):
        self.storage=storage
        self.graphics=graphics
        self.tmp=tempfile.TemporaryDirectory()
        root=Path(__file__).resolve().parents[2]/"firmware/common"
        lib=Path(self.tmp.name)/"worker.so"
        subprocess.run(["cc","-shared","-fPIC","-std=c11","-I",str(root),
                        str(root/"coproc.c"),str(root/"sha256.c"),str(root/"gfx_service.c"),str(root/"gfx_canvas.c"),"-o",str(lib)],check=True)
        self.lib=c.CDLL(str(lib))
        self.lib.cp_execute.argtypes=[c.c_void_p,c.POINTER(Job),c.POINTER(Result)]
        self.lib.cp_execute.restype=None
        self.worker=(c.c_uint8*65536)()
        self.gfx=(c.c_uint32*20000)()
        self.lib.gfx_service_init.argtypes=[c.c_void_p]
        self.lib.gfx_service_job.argtypes=[c.c_void_p,c.POINTER(Job),c.POINTER(Result)]
        self.lib.gfx_service_job.restype=c.c_bool
        self.lib.gfx_service_init(self.gfx)
        self.jobs=[]
        self.result=None
        self.id=0
        self.completed=0
        self.fail=False
        self.wait=False
        # Simulate a VGA worker flashed before the Life op existed: unknown
        # operations answer status 2 so a client must fall back to its CPU.
        self.legacy=False
        # Ops answered with a fast refusal (status 1), as a worker with an
        # unavailable service would. Set of opcodes.
        self.reject=set()
        # Corrupt the population field of Life results to exercise the
        # client's result validation.
        self.corrupt_pop=False
        # Simulated display telemetry for GFX_STATS, as a gfx5 VGA would
        # report it. Empty by default so the "no provider" path is exercised.
        self.stats={}
    def execute(self,ram,cmd):
        if cmd not in (0x20,0x21): return self.storage.execute(ram,cmd)
        ram[0xf100]=0
        if cmd==0x20:
            if self.result is not None: return 15
            op,n=ram[0xf000:0xf002]
            assert n<=61
            self.id=(self.id+1)&65535
            j=Job(id=self.id,op=op,len=n)
            j.args[:n]=ram[0xf002:0xf002+n]
            r=Result()
            self.jobs.append((op,bytes(j.args[:n])))
            if j.op in self.reject:
                r.id=j.id; r.op=j.op; r.status=1; r.len=0
            elif self.graphics and j.op==0x4b and j.len==1 and j.args[0] in self.stats:
                r.id=j.id; r.op=j.op; r.status=0; r.len=4
                v=self.stats[j.args[0]]
                r.data[0]=v&255; r.data[1]=(v>>8)&255
                r.data[2]=(v>>16)&255; r.data[3]=(v>>24)&255
            elif not self.graphics or not self.lib.gfx_service_job(self.gfx,c.byref(j),c.byref(r)):
                if self.legacy and j.op>8:
                    r.id=j.id; r.op=j.op; r.status=2; r.len=0
                else:
                    self.lib.cp_execute(self.worker,c.byref(j),c.byref(r))
                    if self.corrupt_pop and j.op==9 and r.status==0:
                        r.data[0]=(r.data[0]+1)&0xFF
            self.result=r; self.wait=True
            ram[0xf100:0xf103]=bytes([2,self.id&255,self.id>>8])
            return 0
        if self.result is None: return 16
        if self.wait: self.wait=False; return 13
        r=self.result; self.result=None
        if self.fail: return 14
        self.completed+=1
        data=bytes([r.id&255,r.id>>8,r.op,r.status])+bytes(r.data[:r.len])
        ram[0xf100:0xf101+len(data)]=bytes([len(data)])+data
        return 0
    def close(self):
        self.storage.close()
        self.tmp.cleanup()
