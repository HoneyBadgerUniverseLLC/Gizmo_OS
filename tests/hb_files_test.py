import hashlib,pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_files import Files,CHUNK
from hb_apps import NODES
f=Files();data=bytes(range(256))*2
def refuse(a):
    try:f.handle(a)
    except ValueError:return
    raise AssertionError(a)
for src in NODES:
    for dst in NODES:
        if src==dst:continue
        a=[src,dst]
        id=f.handle(["begin",*a,"test.bin",str(len(data))]).split()[2]
        refuse(["begin",*a,"test.bin","1"])
        refuse(["get",*a,id,"0"])
        refuse(["put",*a,id,"1","ff"])
        refuse(["seal",*a,id])
        for off in range(0,len(data),CHUNK):
            f.handle(["put",*a,id,str(off),data[off:off+CHUNK].hex()])
        digest=f.handle(["seal",*a,id]).split()[-1]
        assert digest==hashlib.sha256(data).hexdigest()
        actual=b"".join(bytes.fromhex(f.handle(["get",*a,id,str(off)]).split()[-1]) for off in range(0,len(data),CHUNK))
        assert data==actual
        assert f.handle(["raw",*a,id])==data
        refuse(["put",*a,id,"0","00"])
        f.handle(["discard",*a,id]);refuse(["get",*a,id,"0"])
refuse(["begin","mac","pico","../secret","4"])
refuse(["begin","mac","pico","big.bin","4097"])
print("PASS file integrity all twelve directions, staging bounds, conflicts, premature read, discard")
