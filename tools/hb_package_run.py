#!/usr/bin/env python3
"""Explicitly selected trusted GPK deployment to volatile Gizmo/OS RAM."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from gizmo_pkg import read_package

def inspect(package):
    meta,image=read_package(package)
    if len(image)>8192:
        raise ValueError("package exceeds current 8192-byte RAM staging limit")
    return meta,image

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host",required=True)
    p.add_argument("--expect")
    p.add_argument("--run",action="store_true",help="execute the explicitly selected trusted package")
    p.add_argument("package",type=Path)
    a=p.parse_args()
    meta,image=inspect(a.package)
    print(json.dumps(dict(meta,bytes=len(image)),indent=2),flush=True)
    if not a.run:
        print("Verified manifest and digest; no execution requested.")
        return
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix="gizmo-package-") as directory:
        raw=Path(directory)/"payload.bin"
        raw.write_bytes(image)
        args=["python3",str(root/"tools/gizmo_manage.py"),"--host",a.host,
              "--timeout","8","run",str(raw)]
        if a.expect:args+=["--expect",a.expect]
        subprocess.run(args,check=True,timeout=240)

if __name__=="__main__":main()
