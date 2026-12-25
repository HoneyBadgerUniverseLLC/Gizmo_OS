# SPDX-License-Identifier: GPL-3.0-only
"""Real Tk widgets driving the native CPU and serial firmware; requires display."""
import sys,time
from pathlib import Path
import tkinter as tk
from hb_ldx.gui import LDXApp,LED,DIM
from hb_ldx.console import LDXMachine

rom,lib,diagnostic=map(lambda p:Path(p).resolve(),sys.argv[1:4])
root=tk.Tk()
app=LDXApp(root,rom,lib,32768)

def terminal():
    return app.terminal.get("1.0","end-1c")
def wait(predicate,description,timeout=60):
    deadline=time.monotonic()+timeout
    while not predicate():
        root.update()
        time.sleep(.002)
        if time.monotonic()>deadline:
            raise AssertionError((description,terminal()[-400:],app.registers.get(),app.status.get()))
def until(cycles):
    wait(lambda:app.machine.state.cycles>=cycles,"cycles")
def button(label):
    def search(widget):
        for child in widget.winfo_children():
            try:
                if child.winfo_class()=="TButton" and child.cget("text")==label:
                    return child
            except tk.TclError: pass
            found=search(child)
            if found: return found
    result=search(root)
    assert result is not None,label
    root.update_idletasks()
    x,y=root.winfo_rootx(),root.winfo_rooty()
    assert result.winfo_ismapped(),label
    assert result.winfo_rootx()>=x and result.winfo_rootx()+result.winfo_width()<=x+root.winfo_width(),label
    assert result.winfo_rooty()>=y and result.winfo_rooty()+result.winfo_height()<=y+root.winfo_height(),label
    result.invoke()
def line(text,raw=False):
    app.entry.delete(0,"end")
    app.entry.insert(0,text)
    button("Raw key" if raw else "Send line")

try:
    # Test at the minimum supported window size, not just widget existence.
    root.geometry("1060x690")
    root.update()
    assert root.title() == "HB LDX • Gizmo/OS", root.title()
    assert any(app.panel.itemcget(i,"text") == "HB LDX  /  65C02" for i in app.panel.find_all() if app.panel.type(i)=="text")
    wait(lambda:"HB LDX\n" in terminal(),"boot")
    until(app.machine.state.cycles+100000)
    button("Help")
    wait(lambda:"T: TesseraGrid" in terminal(),"monitor")
    until(app.machine.state.cycles+100000)
    button("HB BASIC")
    wait(lambda:"HONEY BADGER BASIC" in terminal(),"BASIC launch")
    until(app.machine.state.cycles+3000000)
    line("PRINT 7*6")
    wait(lambda:" 42 \n" in terminal(),"BASIC print")
    until(app.machine.state.cycles+150000)
    button("Ctrl-C")
    wait(lambda:terminal().count("HB LDX")==2,"BASIC return")
    until(app.machine.state.cycles+100000)
    button("HB PILOT")
    wait(lambda:"PILOT> " in terminal(),"PILOT launch")
    for value in ("T:GUI TEST","E:"):
        until(app.machine.state.cycles+100000)
        count=terminal().count("PILOT> ")
        line(value)
        wait(lambda:terminal().count("PILOT> ")>count,"PILOT editor")
    until(app.machine.state.cycles+100000)
    line("/RUN")
    wait(lambda:"GUI TEST\n[END]" in terminal(),"PILOT execution")
    until(app.machine.state.cycles+100000)
    line("/QUIT")
    wait(lambda:"PILOT> /QUIT\n" in terminal(),"PILOT quit echo")
    until(app.machine.state.cycles+100000)
    button("Help")
    wait(lambda:terminal().count("T: TesseraGrid")>=2,"PILOT return to monitor")
    until(app.machine.state.cycles+100000)
    button("TesseraGrid")
    wait(lambda:"TesseraGrid\n00 00\n" in terminal(),"TesseraGrid launch")
    until(app.machine.state.cycles+300000)
    line("8",True)
    wait(lambda:"01 00\n" in terminal(),"TesseraGrid generation")
    until(app.machine.state.cycles+300000)
    line("Q",True)
    until(app.machine.state.cycles+100000)
    button("Help")
    wait(lambda:terminal().count("T: TesseraGrid")>=3,"TesseraGrid return")
    assert app.machine.collector.errors==0
    print("PASS: GUI buttons and text input ran BASIC, PILOT and TesseraGrid in actual 65C02, no serial framing errors")
    button("Pause")
    before=app.machine.state.cycles
    root.update()
    assert app.machine.state.cycles==before
    button("Step")
    assert app.machine.state.cycles>before and app.paused
    button("Power off")
    before=app.machine.state.cycles
    root.update()
    assert app.machine.state.cycles==before and not app.power
    assert all(app.panel.itemcget(i,"fill")==DIM for digit in app.panel.digits for i in digit)
    button("Power on")
    wait(lambda:"HB LDX" in terminal(),"power-cycle reboot")
    # Use a separate real firmware diagnostic, not host-injected latch values.
    app.machine=LDXMachine(diagnostic.read_bytes(),lib)
    app.reset()
    until(30000)
    assert app.panel.itemcget(app.panel.digits[0][0],"fill")==LED
    assert app.panel.itemcget(app.panel.digits[4][0],"fill")==DIM
    assert app.panel.itemcget(app.panel.digits[6][0],"fill")==LED
    print("PASS: GUI pause, single step, power/reset, live multiplexed LED polygons")
finally:
    root.destroy()
