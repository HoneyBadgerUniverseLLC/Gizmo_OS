"""TesseraGrid distributed fixed-edge Life work units, eight columns, LSB first."""
import re

def step(rows):
    if not 3<=len(rows)<=10:raise ValueError("work unit needs two halo rows and 1..8 output rows")
    def cell(x,y):
        return (rows[y]>>x)&1 if 0<=x<8 and 0<=y<len(rows) else 0
    return bytes(sum((int((n:=sum(cell(x+dx,y+dy) for dy in (-1,0,1) for dx in (-1,0,1) if dx or dy))==3 or (n==2 and cell(x,y)))<<x) for x in range(8)) for y in range(1,len(rows)-1))

def units(board):
    if len(board)!=8:raise ValueError("expected 8x8 packed board")
    padded=b"\0"+board+b"\0"
    return {"mac":padded[:5],"pico":padded[3:8],"gizmo":padded[6:]}

def join(parts):
    if set(parts)!={"mac","pico","gizmo"} or [len(parts[n]) for n in ("mac","pico","gizmo")]!=[3,3,2]:
        raise ValueError("incomplete generation")
    return b"".join(parts[n] for n in ("mac","pico","gizmo"))

def parse(text, count):
    m=re.findall(r"(?m)^HBLIFE ([0-9a-fA-F]+)\r?$",text)
    if len(m)!=1 or len(m[0])!=count*2:raise ValueError("invalid worker result")
    return bytes.fromhex(m[0])
