#!/usr/bin/env python3
"""Explicit three-worker Life coordinator; no silent fallback on device failure."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import time
from hb_life import units,step,join,parse

class Cluster:
    def __init__(self, workers):
        if set(workers)!={"mac","pico","gizmo"}:raise ValueError("three workers required")
        self.workers=workers
    def advance(self, board):
        jobs=units(board)
        started=time.monotonic()
        with ThreadPoolExecutor(max_workers=3) as pool:
            futures={node:pool.submit(self.workers[node],rows) for node,rows in jobs.items()}
            parts={node:f.result() for node,f in futures.items()}
        # Initial qualification verifies every independent stripe. Do not
        # silently substitute a Mac result for missing or incorrect hardware.
        for node,result in parts.items():
            if result!=step(jobs[node]):
                raise ValueError(f"{node}: incorrect stripe; generation not committed")
        return join(parts),time.monotonic()-started

def pico_serial(port, relay=None, room=None):
    import serial
    from serial.tools.list_ports import comports
    if not any(p.device==port and (p.vid,p.pid)==(0x1a86,0x7523) for p in comports()):
        raise ValueError("selected port is not the expected USB serial adapter")
    def compute(rows):
        with serial.Serial(port,115200,timeout=.1,write_timeout=3,exclusive=True) as s:
            time.sleep(2)
            s.reset_input_buffer()
            def cmd(line):
                for b in (line+"\r").encode("ascii"):
                    s.write(bytes([b]));time.sleep(.05)
                deadline=time.monotonic()+45;out=bytearray()
                while time.monotonic()<deadline:
                    out.extend(s.read(s.in_waiting or 1))
                    if out.rstrip().endswith(b">") and b"\n" in out:return out.decode("ascii","replace")
                raise TimeoutError("Pico/OS did not return to prompt")
            # Check the existing shell without interrupting a running app.
            # Explicit operator selection of the port and idle shell required.
            if "Pico/OS" not in cmd("version"):raise ValueError("Pico/OS shell not confirmed")
            if relay is None:
                return parse(cmd("hblife "+rows.hex()),len(rows)-2)
            token=relay.life_jobs.begin(rows)
            try:
                out=cmd("hblifework "+room)
                if "HBLIFE WIFI PASS" not in out:raise ValueError("Pico Wi-Fi worker failed")
                result=relay.life_jobs.result(token)
                if result is None:raise ValueError("Pico did not submit a Wi-Fi result")
                return result
            finally:relay.life_jobs.clear(token)
    return compute

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--board",default="0004080e00000000",help="8 packed rows, LSB first")
    p.add_argument("--generations",type=int,default=1)
    p.add_argument("--model",action="store_true",help="all workers use local reference (not hardware)")
    p.add_argument("--gizmo-host");p.add_argument("--pico-port")
    p.add_argument("--bind",help="private IPv4 for Pico Wi-Fi work/result transport; USB only triggers worker")
    a=p.parse_args()
    if not 1<=a.generations<=32:p.error("generations must be 1..32")
    board=bytes.fromhex(a.board)
    units(board)
    relay=thread=None
    if a.model:
        if a.gizmo_host or a.pico_port or a.bind:p.error("model and hardware are mutually exclusive")
        workers=dict.fromkeys(("mac","pico","gizmo"),step)
    else:
        if not a.gizmo_host or not a.pico_port:p.error("explicit Gizmo host and idle Pico serial port required")
        from hb_life_gizmo import compute
        if a.bind:
            from hb_relay import Relay
            import threading,secrets,ipaddress
            ip=ipaddress.IPv4Address(a.bind)
            if not any(ip in ipaddress.IPv4Network(net) for net in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16")):p.error("private LAN only")
            relay=Relay((a.bind,0),secrets.token_hex(8))
            thread=threading.Thread(target=relay.serve_forever,daemon=True);thread.start()
            room=f"{a.bind}:{relay.server_port}/h/{relay.room}"
        else:room=None
        workers={"mac":step,"gizmo":lambda rows:compute(a.gizmo_host,rows),"pico":pico_serial(a.pico_port,relay,room)}
    try:
        print("MODEL ONLY" if a.model else ("PHYSICAL: Pico Wi-Fi (USB trigger), Gizmo Wi-Fi/VGA, Mac" if relay else "PHYSICAL: Mac + Pico serial + Gizmo Wi-Fi/VGA"))
        cluster=Cluster(workers)
        for g in range(1,a.generations+1):
            board,elapsed=cluster.advance(board)
            print(f"generation {g} {board.hex()} {elapsed:.3f}s verified",flush=True)
    finally:
        if relay:relay.shutdown();thread.join();relay.server_close()
if __name__=="__main__":main()
