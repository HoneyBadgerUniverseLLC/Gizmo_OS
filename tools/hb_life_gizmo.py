#!/usr/bin/env python3
"""Build and run a native VGA-worker Life stripe via authenticated GizmoLink."""
import argparse
from pathlib import Path
import subprocess
import tempfile
from hb_life import parse

def build_worker(rows):
    if not 3<=len(rows)<=10:raise ValueError("invalid work unit")
    root=Path(__file__).resolve().parents[1]
    src=(root/"apps/native/hblife.s").read_text()
    src=src.replace("    ; HB_LIFE_INPUT", "    .byte "+",".join(str(b) for b in rows))
    src=src.replace("HB_HEIGHT",str(len(rows))).replace("HB_COUNT",str(len(rows)-2))
    with tempfile.TemporaryDirectory(prefix="hblife-") as d:
        path=Path(d)/"hblife.s";path.write_text(src)
        subprocess.run(["sh","sdk/build-app.sh",str(path),"hblife-worker","0.1.0"],cwd=root,check=True,capture_output=True)
    return root/"build/sdk/hblife-worker.bin"

def compute(host, rows):
    root=Path(__file__).resolve().parents[1]
    build_worker(rows)
    cp=subprocess.run(["python3","tools/gizmo_manage.py","--host",host,"--timeout","8","run",
                           "build/sdk/hblife-worker.bin","--expect","HBLIFE "],
                          cwd=root,capture_output=True,text=True,timeout=120)
    if cp.returncode:raise RuntimeError(cp.stderr.strip() or cp.stdout.strip() or "worker refused")
    if "Application returned to shell." not in cp.stdout:raise ValueError("worker did not return")
    return parse(cp.stdout,len(rows)-2)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--host",required=True);p.add_argument("rows")
    a=p.parse_args();print("HBLIFE "+compute(a.host,bytes.fromhex(a.rows)).hex())
