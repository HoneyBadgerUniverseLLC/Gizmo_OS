"""All six directions, room isolation, bounds and non-destructive reads."""
import pathlib,sys,secrets,threading,urllib.request,urllib.error
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_relay import Relay,NODES
with Relay(("127.0.0.1",0),secrets.token_hex(8)) as s:
    t=threading.Thread(target=s.serve_forever,daemon=True);t.start()
    base=f"http://127.0.0.1:{s.server_port}/h/{s.room}"
    def get(path):
        with urllib.request.urlopen(base+path,timeout=2) as r:return r.read().decode().strip()
    try:
        for src in NODES:
            for dst in NODES:
                if src==dst:continue
                assert get(f"/{src}/{dst}/hello%20world")=="HB LINK OK"
                assert get(f"/{dst}")==f"{src}: hello world"
                assert get(f"/{dst}")==f"{src}: hello world"
        for path in ("/pico/pico/no","/pico/gizmo/%1b","/pico/gizmo/"+"a"*49,"/unknown"):
            try:get(path);raise AssertionError("invalid accepted")
            except urllib.error.HTTPError as e:assert e.code==400
        try:
            urllib.request.urlopen(base.replace(s.room,"0000000000000000")+"/mac",timeout=2)
            raise AssertionError("wrong room accepted")
        except urllib.error.HTTPError as e:assert e.code==404
        print("PASS all six peer directions, repeat reads, room isolation and text bounds")
    finally:s.shutdown();t.join()
