"""All twelve directions, room isolation, bounds and non-destructive reads."""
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
        assert get("/f/begin/mac/pico/test.bin/5")=="FILE id 1 begin"
        assert get("/f/put/mac/pico/1/0/0001ff0d0a")=="FILE received 5"
        assert get("/f/seal/mac/pico/1").startswith("FILE SHA256 ")
        with urllib.request.urlopen(base+"/f/raw/mac/pico/1",timeout=2) as r:
            assert r.headers.get_content_type()=="application/octet-stream"
            assert r.read()==bytes.fromhex("0001ff0d0a")
        print("PASS all twelve peer directions, room isolation, text bounds and raw binary HTTP")
    finally:s.shutdown();t.join()
