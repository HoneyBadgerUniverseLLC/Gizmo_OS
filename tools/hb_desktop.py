#!/usr/bin/env python3
"""HB Link Desktop: optional local control center, no internet dependency."""
import argparse
import ipaddress
import secrets
import threading
import tkinter as tk
from tkinter import ttk, filedialog
import urllib.request
import urllib.error
import urllib.parse
import re
from hb_relay import Relay
from hb_apps import NODES
from hb_files import MAX_BYTES, CHUNK
import hashlib
from pathlib import Path

class Client:
    def __init__(self, base):
        self.base=base
        self.opener=urllib.request.build_opener(urllib.request.ProxyHandler({}))
    def get(self,path):
        with self.opener.open(self.base+"/"+path,timeout=3) as r:
            return r.read(2048).decode("ascii").strip()
    def app(self,*parts):
        return self.get("a/"+"/".join(map(str,parts)))
    def revision(self,*parts):
        response=self.app(*parts)
        match=re.search(r"\br(\d+)\b",response)
        if not match: raise ValueError("Missing revision")
        return int(match[1])

class Desktop:
    def __init__(self, root, client, stop):
        self.root=root; self.c=client; self.stop=stop
        root.title("HB Link Desktop")
        root.minsize(670,540)
        root.protocol("WM_DELETE_WINDOW",self.close)
        style=ttk.Style(root)
        style.configure("TNotebook.Tab",padding=(12,7))
        frame=ttk.Frame(root,padding=14);frame.pack(fill="both",expand=True)
        ttk.Label(frame,text="HB Link Desktop",font=("TkDefaultFont",19,"bold")).pack(anchor="w")
        ttk.Label(frame,text="Honey Badger Universe LLC · Local room · No cloud").pack(anchor="w",pady=(0,8))
        row=ttk.Frame(frame);row.pack(fill="x")
        self.url=tk.StringVar(value=client.base)
        ttk.Entry(row,textvariable=self.url,state="readonly").pack(side="left",fill="x",expand=True)
        ttk.Button(row,text="Copy room URL",command=self.copy).pack(side="left",padx=6)
        self.status=tk.StringVar(value="Ready — node labels are not verified identities")
        self.tabs=ttk.Notebook(frame);self.tabs.pack(fill="both",expand=True,pady=10)
        self.make_messages();self.make_ttt();self.make_nim();self.make_life();self.make_tools();self.make_files()
        ttk.Label(frame,textvariable=self.status,wraplength=650).pack(anchor="w")
        self.refresh()
        self.timer=root.after(2000,self.tick)
    def tab(self,name):
        f=ttk.Frame(self.tabs,padding=12);self.tabs.add(f,text=name);return f
    def copy(self):
        self.root.clipboard_clear();self.root.clipboard_append(self.c.base)
    def invoke(self,fn):
        try:fn();self.refresh();self.status.set("Request accepted")
        except (OSError,ValueError) as e:self.status.set("Request refused or unavailable: "+str(e))
    def make_messages(self):
        f=self.tab("Messages")
        self.to=tk.StringVar(value="pico");self.msg=tk.StringVar();self.inbox=tk.StringVar()
        ttk.Label(f,text="Send a short non-sensitive message").pack(anchor="w")
        ttk.Combobox(f,textvariable=self.to,values=tuple(n for n in NODES if n!="mac"),state="readonly").pack(anchor="w",pady=4)
        ttk.Entry(f,textvariable=self.msg,width=48).pack(fill="x",pady=4)
        ttk.Button(f,text="Send",command=lambda:self.invoke(self.send)).pack(anchor="w")
        ttk.Separator(f).pack(fill="x",pady=15)
        ttk.Label(f,text="Latest incoming message").pack(anchor="w")
        ttk.Label(f,textvariable=self.inbox,wraplength=580).pack(anchor="w",pady=8)
    def send(self):
        s=self.msg.get()
        if not 1<=len(s)<=48 or any(not 32<=ord(c)<=126 for c in s):raise ValueError("1–48 printable ASCII characters required")
        self.c.get("mac/"+self.to.get()+"/"+urllib.parse.quote(s,safe=""))
        self.msg.set("")
    def make_ttt(self):
        f=self.tab("Tic-tac-toe");self.pair=tk.StringVar(value="mac/pico")
        box=ttk.Combobox(f,textvariable=self.pair,values=tuple(a+"/"+b for i,a in enumerate(NODES) for b in NODES[i+1:]),state="readonly")
        box.pack(anchor="w");box.bind("<<ComboboxSelected>>",lambda _:self.refresh())
        self.ttt_status=tk.StringVar();ttk.Label(f,textvariable=self.ttt_status).pack(anchor="w",pady=8)
        board=ttk.Frame(f);board.pack()
        self.ttt_buttons=[]
        for i in range(9):
            b=ttk.Button(board,text=" ",width=8,command=lambda j=i:self.invoke(lambda:self.move(j)))
            b.grid(row=i//3,column=i%3,padx=3,pady=3,ipady=15)
            self.ttt_buttons.append(b)
    def move(self,i):
        p=self.pair.get().split("/")
        rev=self.ttt_revision
        self.c.app("ttt",*p,"mac",rev,i+1)
    def make_nim(self):
        f=self.tab("Nim");self.nim_status=tk.StringVar()
        ttk.Label(f,text="Three players · Take 1–3 stones · Last stone wins").pack(anchor="w")
        ttk.Label(f,textvariable=self.nim_status,font=("TkDefaultFont",16)).pack(anchor="w",pady=16)
        for n in (1,2,3):
            ttk.Button(f,text=f"Take {n}",command=lambda n=n:self.invoke(lambda:self.c.app("nim","mac",self.c.revision("nim"),n))).pack(side="left",padx=4)
    def make_life(self):
        f=self.tab("Life");self.life_status=tk.StringVar()
        ttk.Label(f,textvariable=self.life_status).pack(anchor="w",pady=4)
        board=ttk.Frame(f);board.pack()
        self.cells=[]
        for y in range(8):
            for x in range(8):
                b=ttk.Button(board,text="·",width=3,command=lambda x=x,y=y:self.invoke(lambda:self.life("toggle",str(x)+str(y))))
                b.grid(row=y,column=x,padx=1,pady=1,ipady=3);self.cells.append(b)
        ttk.Button(f,text="Next generation",command=lambda:self.invoke(lambda:self.life("step"))).pack(pady=8)
    def life(self,*parts):
        self.c.app("life","mac",self.c.revision("life"),*parts)
    def make_tools(self):
        f=self.tab("Utilities");self.tally=tk.StringVar();self.note=tk.StringVar();self.notes=tk.StringVar()
        ttk.Label(f,textvariable=self.tally,font=("TkDefaultFont",16)).pack(anchor="w")
        row=ttk.Frame(f);row.pack(anchor="w",pady=8)
        for op,label in (("plus","+1"),("minus","−1")):
            ttk.Button(row,text=label,command=lambda op=op:self.invoke(lambda:self.c.app("tally","mac",self.c.revision("tally"),op))).pack(side="left",padx=4)
        ttk.Separator(f).pack(fill="x",pady=8)
        ttk.Label(f,text="Mac note (1–32 URL-safe ASCII characters)").pack(anchor="w")
        ttk.Entry(f,textvariable=self.note).pack(fill="x",pady=4)
        ttk.Button(f,text="Save note",command=lambda:self.invoke(self.save_note)).pack(anchor="w")
        ttk.Label(f,textvariable=self.notes,justify="left",wraplength=600).pack(anchor="w",pady=8)
    def save_note(self):
        text=self.note.get()
        if not re.fullmatch(r"[A-Za-z0-9_.~-]{1,32}",text):raise ValueError("Use 1–32 URL-safe characters")
        self.c.app("note","mac",self.c.revision("note","mac"),text)
    def make_files(self):
        f=self.tab("Files")
        ttk.Label(f,text="Temporary binary exchange (1–4096 bytes, trusted LAN only)").pack(anchor="w")
        self.file_peer=tk.StringVar(value="pico");self.file_status=tk.StringVar()
        ttk.Combobox(f,textvariable=self.file_peer,values=tuple(n for n in NODES if n!="mac"),state="readonly").pack(anchor="w",pady=8)
        ttk.Button(f,text="Offer file from Mac",command=lambda:self.invoke(self.offer)).pack(anchor="w",pady=4)
        ttk.Button(f,text="Save verified incoming file",command=lambda:self.invoke(self.receive)).pack(anchor="w",pady=4)
        ttk.Button(f,text="Discard outgoing offer",command=lambda:self.invoke(self.discard)).pack(anchor="w",pady=4)
        ttk.Label(f,textvariable=self.file_status,wraplength=580,justify="left").pack(anchor="w",pady=8)
    def file(self,*parts):
        return self.c.get("f/"+"/".join(map(str,parts)))
    def offer(self):
        selected=filedialog.askopenfilename()
        if not selected:return
        p=Path(selected)
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,23}",p.name):raise ValueError("Use a simple filename, max 24 characters")
        with p.open("rb") as f:data=f.read(MAX_BYTES+1)
        if not 1<=len(data)<=MAX_BYTES:raise ValueError("File must be 1–4096 bytes")
        peer=self.file_peer.get()
        result=self.file("begin","mac",peer,p.name,len(data))
        ident=int(result.split()[2])
        for off in range(0,len(data),CHUNK):
            self.file("put","mac",peer,ident,off,data[off:off+CHUNK].hex())
        result=self.file("seal","mac",peer,ident)
        if result!="FILE SHA256 "+hashlib.sha256(data).hexdigest():raise ValueError("Digest mismatch")
    def receive(self):
        peer=self.file_peer.get()
        status=self.file("status",peer,"mac")
        m=re.fullmatch(r"FILE id (\d+) name ([A-Za-z0-9_.-]+) size (\d+) received (\d+) sealed ([a-f0-9]{64})",status)
        if not m:raise ValueError("No sealed incoming offer")
        ident,name,size,received,digest=m.groups();size=int(size)
        if not 1<=size<=MAX_BYTES or int(received)!=size:raise ValueError("Bad file metadata")
        chunks=[]
        for off in range(0,size,CHUNK):
            line=self.file("get",peer,"mac",ident,off)
            prefix=f"FILE DATA {off} "
            if not line.startswith(prefix):raise ValueError("Bad chunk")
            chunks.append(bytes.fromhex(line[len(prefix):]))
        data=b"".join(chunks)
        if len(data)!=size or hashlib.sha256(data).hexdigest()!=digest:raise ValueError("Digest mismatch")
        path=filedialog.asksaveasfilename(initialfile=name)
        if path:
            with open(path,"xb") as f:f.write(data)
    def discard(self):
        peer=self.file_peer.get()
        status=self.file("status","mac",peer)
        if status!="FILE EMPTY":self.file("discard","mac",peer,int(status.split()[2]))
    def refresh(self):
        try:
            self.inbox.set(self.c.get("mac"))
            p=self.pair.get().split("/")
            out=self.c.app("ttt",*p).splitlines()
            self.ttt_status.set(out[0]+" · "+out[-1])
            self.ttt_revision=int(re.search(r"\br(\d+)\b",out[0])[1])
            for b,ch in zip(self.ttt_buttons,"".join(out[1:4])):
                b.configure(text=" " if ch=="." else ch,state="normal" if ch=="." and out[-1]=="turn mac" else "disabled")
            self.nim_status.set(self.c.app("nim"))
            life=self.c.app("life").splitlines();self.life_status.set(life[0])
            for b,ch in zip(self.cells,"".join(life[1:])):b.configure(text="■" if ch=="#" else "·")
            self.tally.set(self.c.app("tally"))
            self.notes.set("\n".join(self.c.app("note",n) for n in NODES))
            peer=self.file_peer.get()
            self.file_status.set("Outgoing: "+self.file("status","mac",peer)+"\nIncoming: "+self.file("status",peer,"mac"))
        except (OSError,ValueError,IndexError) as e:self.status.set("Room unavailable: "+str(e))
    def tick(self):
        self.refresh();self.timer=self.root.after(2000,self.tick)
    def close(self):
        self.root.after_cancel(self.timer);self.stop();self.root.destroy()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bind",required=True);p.add_argument("--port",type=int,default=8766)
    p.add_argument("--smoke",action="store_true",help="construct GUI, exercise local state, close")
    a=p.parse_args();ip=ipaddress.IPv4Address(a.bind)
    if not (ip.is_private or ip.is_loopback) or ip.is_unspecified or ip.is_link_local:p.error("private IPv4 only")
    with Relay((a.bind,a.port),secrets.token_hex(8)) as relay:
        thread=threading.Thread(target=relay.serve_forever,daemon=True);thread.start()
        try:
            root=tk.Tk();c=Client(f"http://{a.bind}:{relay.server_port}/h/{relay.room}")
            ui=Desktop(root,c,relay.shutdown)
            if a.smoke:
                ui.msg.set("smoke-test");ui.send()
                assert relay.latest("pico")=="mac: smoke-test"
                ui.move(0);assert relay.apps.games[("mac","pico")][0][0]=="X"
                ui.life("toggle","33");assert (3,3) in relay.apps.life[0]
                # Exercise the actual desktop upload/download methods with synthetic
                # files and temporary chooser substitutions; never use user files.
                import tempfile
                with tempfile.TemporaryDirectory() as directory:
                    src=Path(directory)/"test.bin"
                    data=bytes(range(256))*2
                    src.write_bytes(data)
                    original_open,original_save=filedialog.askopenfilename,filedialog.asksaveasfilename
                    try:
                        filedialog.askopenfilename=lambda **_:str(src)
                        ui.offer()
                        offered=relay.files.slots["mac","pico"]
                        assert bytes(offered[3])==data
                        ui.file("begin","pico","mac","test.bin",len(data))
                        ident=relay.files.slots["pico","mac"][0]
                        for off in range(0,len(data),CHUNK):
                            ui.file("put","pico","mac",ident,off,data[off:off+CHUNK].hex())
                        ui.file("seal","pico","mac",ident)
                        dest=Path(directory)/"received.bin"
                        filedialog.asksaveasfilename=lambda **_:str(dest)
                        ui.receive()
                        assert dest.read_bytes()==data
                        try:ui.receive()
                        except FileExistsError:pass
                        else:raise AssertionError("download overwrote destination")
                        ui.discard()
                        assert ("mac","pico") not in relay.files.slots
                    finally:
                        filedialog.askopenfilename, filedialog.asksaveasfilename=original_open,original_save
                ui.refresh();root.update();root.after(500,ui.close)
            root.mainloop()
            if a.smoke:print("PASS Desktop GUI, message, game move, Life edit, verified binary exchange, overwrite refusal and clean shutdown")
        finally:relay.shutdown();thread.join()
if __name__=="__main__":main()
