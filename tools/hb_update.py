#!/usr/bin/env python3
"""Explicit paired RIA BOOTSEL control; never flashes or selects another device."""
import argparse
from pathlib import Path
from gizmo_diag import Client,load_key
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host",required=True)
    p.add_argument("--key-file",default=str(Path.home()/".gizmo/management.key"))
    p.add_argument("action",choices=("status","prepare","cancel"))
    p.add_argument("--confirm-ria",action="store_true",help="explicitly authorize RIA reboot, NOT firmware writing")
    a=p.parse_args()
    if a.action=="prepare" and not a.confirm_ria:p.error("confirm safe USB role change first, then use --confirm-ria")
    with Client(a.host,45173,load_key(a.key_file),timeout=8) as c:
        if "link3" not in c.command("version"):raise ValueError("RIA link3 required")
        if a.action=="status":print(c.command("update-status"));return
        if a.action=="cancel":print(c.command("update-cancel"));return
        if c.command("update-arm")!="ria armed 30s":raise ValueError("arming failed")
        print(c.command("update-confirm"))
        print("No firmware has been written. Disconnect USB host equipment before attaching the Mac.")
if __name__=="__main__":main()
