"""Bounded in-memory file exchange. No remote-controlled filesystem paths."""
import hashlib
import re
from hb_apps import NODES

MAX_BYTES=4096
CHUNK=24
class Files:
    def __init__(self):
        self.slots={}
        self.serial=0
    def handle(self,a):
        if not a:raise ValueError("missing file operation")
        op,*p=a
        if op=="begin" and len(p)==4:
            src,dst,name,size=p
            if src not in NODES or dst not in NODES or src==dst or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,23}",name) or not re.fullmatch(r"[0-9]{1,4}",size) or not 1<=int(size)<=MAX_BYTES:
                raise ValueError("invalid file metadata")
            if (src,dst) in self.slots:raise ValueError("slot occupied; discard explicitly")
            self.serial+=1
            self.slots[src,dst]=[self.serial,name,int(size),bytearray(),None]
            return f"FILE id {self.serial} begin"
        if len(p)<2 or p[0] not in NODES or p[1] not in NODES or p[0]==p[1]:raise ValueError("invalid file peers")
        src,dst=p[:2]
        s=self.slots.get((src,dst))
        if op=="status" and len(p)==2:
            if not s:return "FILE EMPTY"
            return f"FILE id {s[0]} name {s[1]} size {s[2]} received {len(s[3])} "+("sealed "+s[4] if s[4] else "open")
        if not s or len(p)<3 or not re.fullmatch(r"[0-9]{1,12}",p[2]) or int(p[2])!=s[0]:raise ValueError("invalid file id")
        if op=="discard" and len(p)==3:
            del self.slots[src,dst];return "FILE DISCARDED"
        if op=="put" and len(p)==5 and not s[4]:
            off,raw=p[3:]
            if not re.fullmatch(r"[0-9]{1,4}",off) or int(off)!=len(s[3]) or not re.fullmatch(r"(?:[a-f0-9]{2}){1,24}",raw):raise ValueError("invalid chunk")
            b=bytes.fromhex(raw)
            if len(s[3])+len(b)>s[2]:raise ValueError("oversized chunk")
            s[3].extend(b);return f"FILE received {len(s[3])}"
        if op=="seal" and len(p)==3 and len(s[3])==s[2]:
            s[4]=hashlib.sha256(s[3]).hexdigest();return "FILE SHA256 "+s[4]
        if op=="raw" and len(p)==3 and s[4]:
            return bytes(s[3])
        if op=="get" and len(p)==4 and s[4] and re.fullmatch(r"[0-9]{1,4}",p[3]):
            off=int(p[3])
            if off>=s[2] or off%CHUNK:raise ValueError("invalid offset")
            return f"FILE DATA {off} "+s[3][off:off+CHUNK].hex()
        raise ValueError("invalid file operation")
