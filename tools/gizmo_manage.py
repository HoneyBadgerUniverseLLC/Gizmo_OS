#!/usr/bin/env python3
"""Paired LAN diagnostics and volatile 65C02 application deployment."""
import argparse
import hashlib
from pathlib import Path
import time
from gizmo_diag import Client, DiagError, load_key
CAP=8192
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host",required=True)
    p.add_argument("--key-file",default=str(Path.home()/".gizmo/management.key"))
    p.add_argument("--port",type=int,default=45173)
    p.add_argument("--timeout",type=float,default=10)
    sub=p.add_subparsers(dest="action",required=True)
    sub.add_parser("status")
    shell=sub.add_parser("shell",help="execute a printable shell line (link2)")
    shell.add_argument("command")
    shell.add_argument("--expect")
    shell.add_argument("--detach",action="store_true")
    shell.add_argument("--run-timeout",type=float,default=90)
    key_parser=sub.add_parser("key",help="send one key to a running command (link2)")
    key_parser.add_argument("hexbyte",help="two hexadecimal digits (e.g. 71 = q, 1b = Esc)")
    sub.add_parser("collect",help="read current captured output, including while running on link2")
    run=sub.add_parser("run",help="upload trusted raw .BIN to volatile staging RAM and execute")
    run.add_argument("image",type=Path)
    run.add_argument("--expect",help="required output substring")
    run.add_argument("--run-timeout",type=float,default=90)
    run.add_argument("--detach",action="store_true")
    a=p.parse_args()
    key=load_key(a.key_file)
    def connect():return Client(a.host,a.port,key,timeout=a.timeout)
    if a.action=="status":
        with connect() as c:
            for name in ("version","status","mount","stage","result"):print(f"{name}: {c.command(name)}")
        return
    def read_output(c,count):
        if not 0<=count<=1024:raise DiagError("invalid output length")
        out=bytearray()
        for off in range(0,count,44):
            out.extend(bytes.fromhex(c.command(f"out:{off:04x}")))
        if len(out)<count:raise DiagError("output length mismatch")
        return "".join(chr(b) if b in (10,13,9) or 32<=b<127 else f"\\x{b:02x}" for b in out[:count])
    if a.action=="collect":
        with connect() as c:
            status=c.command("result").split()
            print(" ".join(status))
            print(read_output(c,int(status[1])))
        return
    if a.action=="key":
        if len(a.hexbyte)!=2:p.error("one hexadecimal byte required")
        value=int(a.hexbyte,16)
        if not 0<=value<=255:p.error("one hexadecimal byte required")
        with connect() as c:
            if c.command(f"key:{value:02x}")!="queued":raise DiagError("key refused")
        print("Key queued")
        return
    if a.action=="shell":
        raw=a.command.encode("ascii")
        if not 1<=len(raw)<=40 or any(b<32 or b>126 for b in raw):p.error("shell line must be 1..40 printable ASCII bytes")
        with connect() as c:
            if c.command("shell:"+raw.hex(),extended=True)!="queued":raise DiagError("shell not ready")
    else:
        image=a.image.read_bytes()
        if not 0<len(image)<=CAP:p.error(f"image must be 1..{CAP} bytes")
        # Chunk batches preserve the existing protocol session command budget.
        with connect() as c:
            if c.command("begin:%04x"%len(image),extended=True)!="ok":raise DiagError("begin refused")
        for batch in range(0,len(image),4000):
            with connect() as c:
                for off in range(batch,min(batch+4000,len(image)),40):
                    msg=f"put:{off:04x}:{image[off:off+40].hex()}"
                    if c.command(msg,extended=True)!="ok":raise DiagError("upload refused")
        with connect() as c:
            actual=c.command("seal")
            expected=hashlib.sha256(image).hexdigest()
            if actual!=expected:raise DiagError("device SHA-256 mismatch; not launched")
            print(f"Verified {len(image)} bytes; SHA-256 {actual}")
            if c.command("launch")!="queued":raise DiagError("shell not ready")
    if a.detach:
        print("Execution queued; use collect and key.")
        return
    deadline=time.monotonic()+a.run_timeout
    while time.monotonic()<deadline:
        with connect() as c:
            status=c.command("result").split()
            if status[0]=="running":pass
            elif status[0]=="done":
                text=read_output(c,int(status[1]))
                print(text,end="\n")
                if status[2]=="truncated":raise DiagError("output truncated")
                if a.expect and a.expect not in text:raise DiagError("expected output missing")
                print("Application returned to shell.")
                return
            else:raise DiagError("run "+status[0])
        time.sleep(.4)
    raise DiagError("execution deadline reached; local keyboard/reset recovery may be needed")
if __name__=="__main__":
    try:main()
    except (OSError,ValueError,DiagError) as e:raise SystemExit(str(e))
