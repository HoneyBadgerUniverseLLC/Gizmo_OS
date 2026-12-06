import sys,pathlib
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_apps import Apps,NODES
from itertools import combinations
a=Apps()
def refuse(args):
    try:a.handle(args)
    except ValueError:return
    raise AssertionError(args)
for x,y in combinations(NODES,2):
    base=["ttt",x,y]
    assert "turn "+x in a.handle(base)
    refuse(base+[y,"0","1"])
    for r,(actor,cell) in enumerate(zip((x,y,x,y,x),("1","4","2","5","3"))):
        result=a.handle(base+[actor,str(r),cell])
        refuse(base+[actor,str(r),cell])
    assert "result X" in result
    refuse(base+[y,"5","9"])
for r in range(5):
    out=a.handle(["nim",NODES[r%3],str(r),"3"])
assert "winner pico" in out
refuse(["nim","gizmo","5","1"])
for r,cell in enumerate(("23","33","43")):
    a.handle(["life",NODES[r],str(r),"toggle",cell])
out=a.handle(["life","mac","3","step"])
assert "g1 pop 3" in out and a.life[0]=={(3,2),(3,3),(3,4)}
refuse(["life","pico","3","step"])
assert "value 1" in a.handle(["tally","gizmo","0","plus"])
assert "value 0" in a.handle(["tally","mac","1","minus"])
refuse(["tally","pico","1","plus"])
assert "hello" in a.handle(["note","pico","0","hello"])
refuse(["note","pico","0","overwritten"])
print("PASS all three TTT pairings, three-player Nim, shared Life, tally, notes, stale/illegal moves")
