"""Real C staging service + native kernel loader, without physical I/O."""
import ctypes as c
import hashlib
from pathlib import Path
import subprocess,tempfile
from cpu6502 import Cpu
from machine import Machine
from storage_test import kernel_image,run_until,PROMPT
ROOT=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    lib=Path(tmp)/"mgmt.dylib"
    root=ROOT/"firmware/common"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Werror","-shared","-fPIC","-I",str(root),
                    str(root/"mgmt_stage.c"),str(root/"sha256.c"),"-o",str(lib)],check=True)
    dll=c.CDLL(str(lib))
    class Stage(c.Structure):
        _fields_=[("image",c.c_uint8*8192),("output",c.c_uint8*1024),
                  ("expected",c.c_uint16),("used",c.c_uint16),("output_len",c.c_uint16),
                  ("input_pos",c.c_uint8),("input_len",c.c_uint8),("input",c.c_uint8*64),*[(x,c.c_bool) for x in
                  ("sealed","ready","running","done","interrupted","truncated","prompt_pending","ram_launch")]]
    dll.mgmt_stage_command.argtypes=[c.POINTER(Stage),c.c_char_p,c.c_char_p,c.c_size_t,c.POINTER(c.c_size_t)]
    dll.mgmt_stage_command.restype=c.c_bool
    dll.mgmt_stage_service.argtypes=[c.POINTER(Stage),c.POINTER(c.c_uint8),c.c_uint8]
    dll.mgmt_stage_service.restype=c.c_uint8
    dll.mgmt_stage_input.argtypes=[c.POINTER(Stage),c.POINTER(c.c_uint8)]
    dll.mgmt_stage_input.restype=c.c_bool
    dll.mgmt_stage_output.argtypes=[c.POINTER(Stage),c.c_uint8]
    dll.mgmt_stage_finish_prompt.argtypes=[c.POINTER(Stage)]
    dll.mgmt_stage_local_input.argtypes=[c.POINTER(Stage)]
    class Management:
        def __init__(self):self.stage=Stage()
        def cmd(self,cmd):
            out=c.create_string_buffer(96);n=c.c_size_t()
            ok=dll.mgmt_stage_command(c.byref(self.stage),cmd.encode(),out,len(out),c.byref(n))
            return out.raw[:n.value].decode() if ok else None
        def execute(self,ram,op):
            buf=(c.c_uint8*len(ram)).from_buffer(ram)
            return dll.mgmt_stage_service(c.byref(self.stage),buf,op)
        def finish(self):dll.mgmt_stage_finish_prompt(c.byref(self.stage))
        def output(self,b):dll.mgmt_stage_output(c.byref(self.stage),b)
        def input(self):
            b=c.c_uint8();out=bytearray()
            while dll.mgmt_stage_input(c.byref(self.stage),c.byref(b)):out.append(b.value)
            return bytes(out)
    m=Management()
    machine=Machine();machine.load_image(kernel_image());machine.ria.management=m
    cpu=Cpu(machine.read,machine.write);cpu.reset()
    def tick():
        prev=len(machine.ria.tx)
        cpu.step()
        for b in machine.ria.tx[prev:]:m.output(b)
        m.finish()
    def wait(cond):
        for _ in range(2500000):
            tick()
            if cond():return
        raise AssertionError("timed out")
    wait(lambda:m.stage.ready)
    img=(ROOT/"build/sdk/hello.bin").read_bytes()
    assert m.cmd("launch") is None and m.cmd("begin:2001") is None
    assert m.cmd(f"begin:{len(img):04x}")=="ok"
    assert m.cmd("put:0001:60") is None and m.cmd("put:0000:xx") is None
    assert m.cmd("seal") is None
    for off in range(0,len(img),40):assert m.cmd(f"put:{off:04x}:{img[off:off+40].hex()}")=="ok"
    assert m.cmd("seal")==hashlib.sha256(img).hexdigest()
    assert m.cmd("put:0000:60") is None
    assert m.cmd("launch")=="queued"
    assert m.cmd("begin:0001") is None and m.cmd("launch") is None
    machine.ria.feed_rx(m.input())
    wait(lambda:m.stage.done)
    assert bytes(machine.sram[0x2000:0x2000+len(img)])==img
    result=m.cmd("result").split();assert result[0]=="done"
    out=b"".join(bytes.fromhex(m.cmd(f"out:{i:04x}")) for i in range(0,int(result[1]),44))
    assert b"Hello from a native GizmoOS application!" in out,out
    # The remote shell line is executed by the same physical-style CPU model.
    assert m.cmd("shell:6563686f0d") is None
    assert m.cmd("shell:"+("x"*41).encode().hex()) is None
    assert m.cmd("shell:"+b"echo remote shell".hex())=="queued"
    assert m.cmd("shell:"+b"echo overlap".hex()) is None
    assert m.cmd("key:71") is None  # earlier command not delivered
    machine.ria.feed_rx(m.input())
    wait(lambda:m.stage.done)
    out=b"".join(bytes.fromhex(m.cmd(f"out:{i:04x}")) for i in range(0,m.stage.output_len,44))
    assert b"remote shell\r\n" in out
    # Exercise actual interactive shell Nim: observe prompt before input.
    assert m.cmd("shell:"+b"nim".hex())=="queued"
    machine.ria.feed_rx(m.input())
    wait(lambda:m.stage.output_len>=50)
    assert m.cmd("result").startswith("running")
    out=b"".join(bytes.fromhex(m.cmd(f"out:{i:04x}")) for i in range(0,m.stage.output_len,44))
    assert b"Nim" in out
    assert m.cmd("key:00") is None
    assert m.cmd("key:71")=="queued"
    assert m.cmd("key:71") is None
    machine.ria.feed_rx(m.input())
    wait(lambda:m.stage.done)
    out=b"".join(bytes.fromhex(m.cmd(f"out:{i:04x}")) for i in range(0,m.stage.output_len,44))
    assert b"Game ended." in out
    assert m.cmd("launch")=="queued"
    dll.mgmt_stage_local_input(c.byref(m.stage))
    assert m.cmd("result").startswith("interrupted") and not m.input()
    assert m.cmd("launch") is None
    print("PASS volatile upload, strict offsets, digest, native execution, captured greeting, shell command, interactive key, return and local-input interruption")
