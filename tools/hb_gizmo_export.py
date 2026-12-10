#!/usr/bin/env python3
"""Read an explicitly selected small file from Gizmo/OS link2, without writes."""
import argparse
import hashlib
import re
import subprocess
from pathlib import Path

def read_file(host,path):
    # Current od prints at most 256 bytes. Reject larger files, and compare
    # two independent reads to catch accidental changes; not a snapshot.
    if not re.fullmatch(r"/[A-Za-z0-9_./~-]{1,32}",path) or any(part in (".","..","") for part in path[1:].split("/")):
        raise ValueError("use an explicit absolute 8.3 path")
    root=Path(__file__).resolve().parents[1]
    def shell(line):
        return subprocess.run(["python3",str(root/"tools/gizmo_manage.py"),"--host",host,"shell",line],
                              check=True,text=True,capture_output=True,timeout=60).stdout
    status=shell("stat "+path)
    match=re.search(r": (\d+) bytes, file, attr [0-9A-Fa-f]{2}",status)
    if not match or not 1<=int(match[1])<=256:
        raise ValueError("file unavailable or outside 1–256 byte export limit")
    size=int(match[1])
    def read():
        out=bytearray()
        for line in shell("od "+path).splitlines():
            m=re.fullmatch(r"([0-9A-F]{4}):((?: [0-9A-F]{2}){1,16})",line)
            if m:
                if int(m[1],16)!=len(out):raise ValueError("discontinuous dump")
                out.extend(bytes.fromhex(m[2]))
        if len(out)!=size:raise ValueError("incomplete file dump")
        return bytes(out)
    data=read()
    if read()!=data:raise ValueError("file changed between reads")
    return data

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host",required=True);p.add_argument("path");p.add_argument("destination",type=Path)
    a=p.parse_args()
    if a.destination.exists():p.error("destination already exists")
    data=read_file(a.host,a.path)
    with a.destination.open("xb") as f:f.write(data)
    print(f"Exported {len(data)} bytes; SHA-256 {hashlib.sha256(data).hexdigest()}")
if __name__=="__main__":main()
