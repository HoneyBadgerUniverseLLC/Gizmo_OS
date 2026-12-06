import pathlib,sys,secrets,threading,urllib.request,urllib.error
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_relay import Relay
from hb_life import step
with Relay(("127.0.0.1",0),secrets.token_hex(8)) as relay:
    t=threading.Thread(target=relay.serve_forever,daemon=True);t.start()
    base=f"http://127.0.0.1:{relay.server_port}/h/{relay.room}/l/pico/"
    def req(path):
        with urllib.request.urlopen(base+path,timeout=2) as r:return r.read().decode().strip()
    try:
        assert req("work")=="LIFE IDLE"
        data=bytes.fromhex("000e0000")
        token=relay.life_jobs.begin(data)
        assert req("work")==f"LIFE JOB {token} {data.hex()}"
        result=step(data)
        assert req(f"done/{token}/{result.hex()}")=="LIFE ACCEPTED"
        assert relay.life_jobs.result(token)==result
        assert req(f"done/{token}/{result.hex()}")=="LIFE ACCEPTED"
        relay.life_jobs.clear(token)
        try:req(f"done/{token}/{result.hex()}")
        except urllib.error.HTTPError as e:assert e.code==400
        else:raise AssertionError("stale submission accepted")
        assert req("work")=="LIFE IDLE"
    finally:relay.shutdown();t.join()
print("PASS Wi-Fi work protocol, exact result, duplicate and stale response handling")
