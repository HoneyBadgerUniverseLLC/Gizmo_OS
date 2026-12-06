import pathlib,sys,random
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_life_cluster import Cluster
from hb_life import step,units
r=random.Random(6502)
cluster=Cluster(dict.fromkeys(("mac","pico","gizmo"),step))
for _ in range(32):
    board=bytes(r.randrange(256) for _ in range(8))
    for _ in range(8):
        expected=step(b"\0"+board+b"\0")
        board,_=cluster.advance(board)
        assert board==expected
def fail(rows):raise TimeoutError("test")
for bad in (lambda rows:b"\xff"*len(rows),fail):
    workers=dict.fromkeys(("mac","pico","gizmo"),step);workers["pico"]=bad
    try:Cluster(workers).advance(bytes(8))
    except (ValueError,TimeoutError):pass
    else:raise AssertionError("bad generation accepted")
print("PASS 256 generations, worker failures rejected without committing")
