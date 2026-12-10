#!/usr/bin/env python3
"""Build an unattended native HB Link client for an explicit local test."""
import argparse
import ipaddress
from pathlib import Path
import re
import subprocess
def build(host, port, path, name):
    ip = ipaddress.IPv4Address(host)
    if not ip.is_private or ip.is_unspecified or ip.is_link_local:
        raise ValueError("local IPv4 address required")
    if not 1 <= port <= 65535 or not re.fullmatch(r"/[!-~]{1,95}", path):
        raise ValueError("invalid port or path")
    root = Path(__file__).resolve().parents[1]
    src = (root/"apps/native/hblink.s").read_text()
    def fill(data):
        return "    lda #"+str(len(data))+"\n    sta length\n"+"".join(f"    lda #{b}\n    sta buffer+{i}\n" for i,b in enumerate(data.encode("ascii")))
    config = fill(host)+"    jsr stash\n"+fill(str(port))+"    jsr pack_two\n"
    src = re.sub(r"    ; HB_LINK_CONFIG_BEGIN.*?    ; HB_LINK_CONFIG_END",lambda _:config,src,flags=re.S)
    src = re.sub(r"    ; HB_LINK_PATH_BEGIN.*?    ; HB_LINK_PATH_END",lambda _:fill(path),src,flags=re.S)
    out = root/"build"/"sdk"/(name+".s")
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(src)
    subprocess.run(["sh","sdk/build-app.sh",str(out),name,"0.1.0"],cwd=root,check=True)
    return root/"build"/"sdk"/(name+".bin")
if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("host");p.add_argument("port",type=int);p.add_argument("path")
    p.add_argument("--name",default="hblink-probe")
    a=p.parse_args()
    if not re.fullmatch(r"[a-z][a-z0-9-]{0,31}",a.name):p.error("invalid name")
    print(build(a.host,a.port,a.path,a.name))
