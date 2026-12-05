"""Stage native binaries without accessing removable media."""
from pathlib import Path
import hashlib
import json

root=Path(__file__).resolve().parents[1]
stage=root/"build"/"extended-apps-v2"
mapping={"ttt":"GAMES/TTT.BIN","frog":"GAMES/FROG.BIN",
         "rule90":"DEMOS/RULE90.BIN","paint":"APPS/PAINT.BIN",
         "tessera":"APPS/TESSERA.BIN","tally":"UTILS/TALLY.BIN","bytevm":"LANG/BYTEVM.BIN",
         "netctl":"NET/NETCTL.BIN","httpget":"NET/HTTPGET.BIN","httpsget":"NET/HTTPSGET.BIN"}
records=[]
for name,path in mapping.items():
    src=root/"build"/"sdk"/(name+".bin")
    b=src.read_bytes()
    dst=stage/path
    dst.parent.mkdir(parents=True,exist_ok=True)
    if dst.exists() and dst.read_bytes()!=b:
        raise SystemExit("Existing staging binary differs: "+str(dst))
    if not dst.exists():
        with dst.open("xb") as f: f.write(b)
    records.append({"path":path,"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),
                    "requires":"tls4 firmware (recommended)" if name=="httpsget" else "netclient1 firmware" if name in ("netctl","httpget") else "native ABI 1"})
(stage/"MANIFEST.json").write_text(json.dumps(records,indent=2)+"\n")
print(json.dumps(records,indent=2))
