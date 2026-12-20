# SPDX-License-Identifier: GPL-3.0-only
"""Original HB_BADGE graphical emulator console (Tk, no third-party UI packages)."""
import argparse
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

from .console import BadgeMachine, SEGMENTS

PAPER = "#ebe8dc"
BOARD = "#20483d"
TRACE = "#416c55"
INK = "#182922"
GOLD = "#d2b16d"
LED = "#ff4b38"
DIM = "#35211e"

# Seven-segment polygons, ordered A through G.
SHAPES = (
    (7,3, 31,3, 36,8, 31,13, 7,13, 2,8),
    (33,12, 38,8, 43,13, 43,35, 38,40, 33,35),
    (33,45, 38,40, 43,45, 43,67, 38,72, 33,67),
    (7,67, 31,67, 36,72, 31,77, 7,77, 2,72),
    (0,45, 5,40, 10,45, 10,67, 5,72, 0,67),
    (0,13, 5,8, 10,13, 10,35, 5,40, 0,35),
    (7,35, 31,35, 36,40, 31,45, 7,45, 2,40),
)


class BadgePanel(tk.Canvas):
    def __init__(self, master):
        super().__init__(master, width=460, height=440, bg=PAPER, highlightthickness=0)
        self.digits = []
        self.ann = []
        self.create_oval(15,5,445,435,fill=BOARD,outline="#122f27",width=5)
        for x,y in ((68,111),(392,111),(68,329),(392,329)):
            self.create_oval(x-8,y-8,x+8,y+8,fill=GOLD,outline="#a68345")
            self.create_oval(x-4,y-4,x+4,y+4,fill=PAPER,outline="")
        for i in range(7):
            x=88+i*46
            self.create_line(x,175,x,195,100+i*38,222,100+i*38,275,
                             fill=TRACE,width=2)
            for y in (195,275):
                self.create_oval(x-2,y-2,x+2,y+2,fill=GOLD,outline="")
        self.create_text(230,51,text="HONEY BADGER",fill="#e4e6c9",font=("Helvetica",19,"bold"))
        self.create_text(230,76,text="HB_BADGE  /  65C02",fill=GOLD,font=("Menlo",12))
        self.create_rectangle(65,99,395,192,fill="#1a1817",outline=GOLD,width=2)
        for i in range(7):
            x=72+i*46
            digit=[]
            for shape in SHAPES:
                coords=[v+(x if j%2==0 else 106) for j,v in enumerate(shape)]
                digit.append(self.create_polygon(*coords,fill=DIM,outline="#271916"))
            self.digits.append(digit)
        for i,bit in enumerate((3,2,1,0,4)):
            x=148+i*41
            self.ann.append((bit,self.create_oval(x-5,210,x+5,220,fill=DIM,outline="")))
            self.create_text(x,232,text="D"+str(bit),fill="#bdc8a5",font=("Menlo",9))
        self._chip(101,257,359,308,"W65C02S  /  CPU")
        self._chip(137,326,323,364,"ROM  /  FIRMWARE")
        self.create_text(230,394,text="GIZMO / OS   ·   EMULATOR",fill="#e4e6c9",font=("Helvetica",12,"bold"))

    def _chip(self,x1,y1,x2,y2,label):
        for x in range(x1+9,x2,12):
            self.create_rectangle(x,y1-6,x+4,y1,fill="#c6c9a4",outline="")
            self.create_rectangle(x,y2,x+4,y2+6,fill="#c6c9a4",outline="")
        self.create_rectangle(x1,y1,x2,y2,fill="#202724",outline="#101914",width=2)
        self.create_text((x1+x2)/2,(y1+y2)/2,text=label,fill="#d8dfcd",font=("Menlo",12))

    def paint(self, lights=None):
        for bank,digit in enumerate(self.digits,1):
            for bit,item in zip(SEGMENTS,digit):
                self.itemconfigure(item,fill=LED if lights and lights[bank][bit] else DIM)
        for bit,item in self.ann:
            self.itemconfigure(item,fill=LED if lights and lights[0][bit] else DIM)


class BadgeApp:
    def __init__(self, root, rom, library, ram_size):
        self.root=root
        self.rom_path=Path(rom)
        self.library=library
        self.machine=BadgeMachine(self.rom_path.read_bytes(),library,ram_size)
        self.power=True
        self.paused=False
        root.title("HB_BADGE • Gizmo/OS")
        root.minsize(1060,690)
        root.geometry("1100x690")
        root.configure(bg=PAPER)
        header=tk.Frame(root,bg=PAPER,padx=20,pady=12)
        header.pack(fill="x")
        tk.Label(header,text="HB_BADGE",font=("Helvetica",25,"bold"),bg=PAPER,fg=INK).pack(side="left")
        tk.Label(header,text="Gizmo/OS  •  native 65C02",font=("Helvetica",13),bg=PAPER,fg="#527163").pack(side="right")
        main=tk.Frame(root,bg=PAPER,padx=16)
        main.pack(fill="both",expand=True)
        left=tk.Frame(main,bg=PAPER)
        left.pack(side="left",fill="y")
        self.panel=BadgePanel(left)
        self.panel.pack()
        controls=ttk.Frame(left)
        controls.pack(fill="x",pady=5)
        self.power_button=ttk.Button(controls,text="Power off",command=self.toggle_power)
        self.power_button.pack(side="left",expand=True,fill="x")
        ttk.Button(controls,text="Reset",command=self.reset).pack(side="left",expand=True,fill="x")
        self.pause_button=ttk.Button(controls,text="Pause",command=self.toggle_pause)
        self.pause_button.pack(side="left",expand=True,fill="x")
        ttk.Button(controls,text="Step",command=self.step).pack(side="left",expand=True,fill="x")
        self.registers=tk.StringVar()
        tk.Label(left,textvariable=self.registers,bg=PAPER,fg=INK,font=("Menlo",12),
                 justify="left").pack(anchor="w",padx=14,pady=8)
        tk.Label(left,text="LEDs reflect ROM-space latch writes. Serial TX blanks digits.",
                 bg=PAPER,fg="#527163",wraplength=400,justify="left").pack(anchor="w",padx=14)
        right=tk.Frame(main,bg=PAPER,padx=12)
        right.pack(side="left",fill="both",expand=True)
        right.grid_columnconfigure(0,weight=1)
        right.grid_rowconfigure(2,weight=1)
        tk.Label(right,text="Serial console",bg=PAPER,fg=INK,font=("Helvetica",16,"bold")).grid(row=0,column=0,sticky="w")
        tk.Label(right,text="9600 baud / 8N1 · simulated IRQ input",bg=PAPER,fg="#527163").grid(row=1,column=0,sticky="w")
        terminal_frame=tk.Frame(right,bg="#f8f7ef")
        terminal_frame.grid(row=2,column=0,sticky="nsew",pady=6)
        scrollbar=ttk.Scrollbar(terminal_frame)
        scrollbar.pack(side="right",fill="y")
        self.terminal=tk.Text(terminal_frame,bg="#f8f7ef",fg="#183629",font=("Menlo",12),
                             wrap="char",relief="flat",width=46,height=14,padx=10,pady=10,
                             yscrollcommand=scrollbar.set,state="disabled")
        self.terminal.pack(fill="both",expand=True)
        scrollbar.config(command=self.terminal.yview)
        bar=ttk.Frame(right)
        bar.grid(row=3,column=0,sticky="ew")
        self.entry=ttk.Entry(bar)
        self.entry.pack(side="left",fill="x",expand=True)
        self.entry.bind("<Return>",lambda event:self.send_entry(True))
        ttk.Button(bar,text="Send line",command=lambda:self.send_entry(True)).pack(side="left")
        ttk.Button(bar,text="Raw key",command=lambda:self.send_entry(False)).pack(side="left")
        tk.Label(right,text="Monitor shortcuts (send actual serial bytes)",bg=PAPER,fg=INK).grid(row=4,column=0,sticky="w",pady=(10,2))
        buttons=ttk.Frame(right)
        buttons.grid(row=5,column=0,sticky="ew")
        for label,data in (("Help",b"?"),("HB BASIC",b"B"),("HB PILOT",b"P"),("TesseraGrid",b"T"),("Ctrl-C",b"\x03")):
            ttk.Button(buttons,text=label,command=lambda value=data:self.send(value)).pack(side="left",expand=True,fill="x")
        config=ttk.Frame(right)
        config.grid(row=6,column=0,sticky="ew",pady=6)
        ttk.Button(config,text="Load ROM…",command=self.load_rom).pack(side="left")
        tk.Label(config,text="RAM",bg=PAPER,fg=INK).pack(side="left",padx=(8,2))
        self.ram=tk.StringVar(value=str(ram_size//1024)+" KiB")
        ramselect=ttk.Combobox(config,textvariable=self.ram,values=("2 KiB","16 KiB","32 KiB"),width=8,state="readonly")
        ramselect.pack(side="left")
        ramselect.bind("<<ComboboxSelected>>",self.set_ram)
        ttk.Button(config,text="Clear terminal",command=self.clear).pack(side="right")
        self.status=tk.StringVar(value="Running")
        tk.Label(right,textvariable=self.status,bg=PAPER,fg="#527163",anchor="w").grid(row=7,column=0,sticky="ew")
        self.entry.focus_set()
        self.tick()

    def append(self,data):
        if not data:
            return
        self.terminal.config(state="normal")
        self.terminal.insert("end",data.decode("ascii","replace").replace("\r",""))
        lines=int(self.terminal.index("end-1c").split(".")[0])
        if lines>3500:
            self.terminal.delete("1.0",f"{lines-3000}.0")
        self.terminal.see("end")
        self.terminal.config(state="disabled")

    def clear(self):
        self.terminal.config(state="normal")
        self.terminal.delete("1.0","end")
        self.terminal.config(state="disabled")

    def refresh(self):
        s=self.machine.state
        self.panel.paint(self.machine.bus.lights(s.cycles) if self.power else None)
        self.registers.set(f"PC {s.pc:04X}   A {s.a:02X}   X {s.x:02X}   Y {s.y:02X}\n"
                           f"SP {s.sp:02X}   P {s.p:02X}   cycles {s.cycles:,}\n"
                           f"CPU: {'STP (reset to resume)' if s.stopped else 'WAI' if s.waiting else 'Running' if self.power and not self.paused else 'Paused' if self.power else 'Off'}")
        if self.status.get()=="Serial input queued" and self.machine.bus.rx_cycle==len(self.machine.bus.rx_schedule):
            self.status.set("Running")

    def tick(self):
        if self.power and not self.paused:
            try:
                self.append(self.machine.advance())
            except NotImplementedError as exc:
                self.paused=True
                self.pause_button.config(text="Resume")
                self.status.set(str(exc))
        self.refresh()
        self.root.after(8,self.tick)

    def send(self,data):
        if not self.power:
            self.status.set("Turn power on to send serial input")
            return False
        try:
            self.machine.send(data)
        except ValueError as exc:
            self.status.set(str(exc))
            return False
        self.status.set("Serial input queued" if not self.paused else "Input queued; resume CPU")
        return True

    def send_entry(self,line):
        try:
            data=self.entry.get().encode("ascii")+(b"\r" if line else b"")
        except UnicodeEncodeError:
            self.status.set("The badge serial console accepts ASCII")
            return
        if self.send(data):
            self.entry.delete(0,"end")

    def reset(self):
        self.machine.reset()
        self.paused=False
        self.pause_button.config(text="Pause")
        self.clear()
        self.status.set("Reset" if self.power else "Power off")
        self.refresh()

    def toggle_power(self):
        self.power=not self.power
        self.power_button.config(text="Power off" if self.power else "Power on")
        if self.power:
            self.reset()
        else:
            self.status.set("Power off")
            self.refresh()

    def toggle_pause(self):
        if self.power:
            self.paused=not self.paused
            self.pause_button.config(text="Resume" if self.paused else "Pause")
            self.status.set("Paused" if self.paused else "Running")

    def step(self):
        if self.power:
            self.paused=True
            self.pause_button.config(text="Resume")
            try:
                self.append(self.machine.advance(single=True))
                self.status.set("Single instruction")
            except NotImplementedError as exc:
                self.status.set(str(exc))
            self.refresh()

    def set_ram(self,_event=None):
        size=int(self.ram.get().split()[0])*1024
        if size!=self.machine.ram_size:
            if not messagebox.askyesno("Change RAM", "Changing RAM resets the badge and clears its memory. Continue?"):
                self.ram.set(str(self.machine.ram_size//1024)+" KiB")
                return
            self.machine.ram_size=size
            self.reset()

    def load_rom(self):
        path=filedialog.askopenfilename(filetypes=(("Badge ROM","*.rom"),("All files","*")))
        if not path:
            return
        try:
            candidate=BadgeMachine(Path(path).read_bytes(),self.library,self.machine.ram_size)
        except (OSError,ValueError) as exc:
            messagebox.showerror("Cannot load ROM",str(exc))
            return
        if not messagebox.askyesno("Load ROM","Loading another ROM resets the badge and clears RAM. Continue?"):
            return
        self.machine=candidate
        self.rom_path=Path(path)
        self.reset()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom",required=True,type=Path)
    parser.add_argument("--library",required=True,type=Path)
    parser.add_argument("--ram",type=int,choices=(2,16,32),default=32)
    args=parser.parse_args()
    root=tk.Tk()
    BadgeApp(root,args.rom.resolve(),args.library.resolve(),args.ram*1024)
    root.mainloop()


if __name__=="__main__":
    main()
