"""Exercise native application packages through the real FAT loader."""
from pathlib import Path
import sys
from storage_test import Session, run_until, PROMPT
from storage_model import StorageModel, make_volume
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from gizmo_pkg import read_package

def test_app(name, prompt, keys, expected):
    _, image = read_package(ROOT / "build/sdk" / (name + ".gpk"))
    storage = StorageModel(make_volume(app=image))
    try:
        s = Session(storage)
        before = len(s.machine.ria.tx)
        sp = s.cpu.sp
        s.machine.ria.feed_rx(b"run APP.BIN\r")
        if keys:
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(prompt)), name
            s.machine.ria.feed_rx(keys)
        assert run_until(s.cpu, s.machine, lambda: len(s.machine.ria.tx)>before and s.machine.ria.tx.endswith(PROMPT)), name
        out = bytes(s.machine.ria.tx[before:])
        for part in expected:
            assert part in out, (name, part, out)
        assert s.cpu.sp == sp, name
        s.command(b"version\r", b"GizmoOS 0.1.0-dev / ABI 1.0\r\n")
        print("PASS", name, len(image), "bytes; shell restored")
    finally:
        storage.close()

def test_menu():
    _, image = read_package(ROOT / "build/sdk/hello.gpk")
    storage = StorageModel(make_volume(app=image, app_name="HELLO   BIN"))
    try:
        s = Session(storage)
        for keys, expected in ((b"91", b"Hello from a native GizmoOS application!"),
                               (b"7", b"run EDITOR.BIN: not found"),
                               (b"\x1b", b"Choose 1-8 or Esc: ")):
            before = len(s.machine.ria.tx)
            sp = s.cpu.sp
            s.machine.ria.feed_rx(b"apps\r")
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(b"Choose 1-8 or Esc: "))
            s.machine.ria.feed_rx(keys)
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(PROMPT))
            assert expected in s.machine.ria.tx[before:]
            assert s.cpu.sp == sp
        s.command(b"pkg list\r", b"Starter package inventory (USB root)\r\n" +
                  f"HELLO.BIN: {len(image)} bytes, file, attr 20\r\n".encode() +
                  b"pkg CATALOG.BIN: not found\r\npkg HEX.BIN: not found\r\npkg NIM.BIN: not found\r\npkg NOTES.BIN: not found\r\npkg FORTH.BIN: not found\r\npkg EDITOR.BIN: not found\r\npkg PEDIT.BIN: not found\r\n")
        print("PASS application menu and starter package inventory")
    finally:
        storage.close()

test_menu()
test_app("catalog", b"", b"", [b"HEX.BIN", b"NIM.BIN", b"NOTES.BIN"])
test_app("hex", b"Esc exits): ", b"0aF?\x1b", [b"0000\r\n", b"1010\r\n", b"1111\r\n", b"?\r\n"])
test_app("nim", b"Esc exits): ", b"33", [b"Computer takes 1", b"You win!"])
test_app("nim", b"Esc exits): ", b"91\x1b", [b"?\r\n", b"Computer takes 2"])
test_app("forth", b"Esc exits\r\n", b"23+.01-.d\x1b", [b"05\r\n", b"FF\r\n", b"?\r\n"])
test_app("editor", b"RAM only\r\n\r\n", b"abc\rde\x08f\x1b", [b"abc\r\ndf"])
test_app("editor", b"RAM only\r\n\r\n", b"abc\x03", [b"abc\r\n"])
test_app("forth", b"Esc exits\r\n", b"23+.\x03", [b"05\r\n"])
test_app("hex", b"Esc exits): ", b"F\x03", [b"1111\r\n"])
test_app("nim", b"Esc exits): ", b"\x03", [b"7 left."])
test_app("notes", b"exits).\r\n", b"abc\x03", [b"abc\r\n"])
test_app("notes", b"exits).\r\n", b"abc\x08d\x1b", [b"abc\x08 \x08d", b"\r\nabd\r\n"])

def test_pedit():
    _, image = read_package(ROOT / "build/sdk/pedit.gpk")
    for writable in (False, True):
        storage = StorageModel(make_volume(app=image), writable=writable)
        try:
            s = Session(storage)
            start = len(s.machine.ria.tx)
            sp = s.cpu.sp
            s.machine.ria.feed_rx(b"run APP.BIN\r")
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(b"Esc/Ctrl-C exits\r\n\r\n"))
            s.machine.ria.feed_rx(b"hello\rworld\x131\x131\x1b")
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(PROMPT))
            out = bytes(s.machine.ria.tx[start:])
            if writable:
                assert b"Saved." in out and b"File exists; not overwritten." in out, out
                s.command(b"cat NOTE1.TXT\r", b"hello\rworld")
                s.command(b"stat NOTE1.TXT\r", b"NOTE1.TXT: 11 bytes, file, attr 20\r\n")
            else:
                assert b"Save unavailable" in out and b"Saved." not in out, out
                s.command(b"stat NOTE1.TXT\r", b"stat NOTE1.TXT: not found\r\n")
            assert s.cpu.sp == sp
            print("PASS persistent editor", "write-enabled" if writable else "read-only refusal")
        finally:
            storage.close()

def test_create_range():
    # LDX ptr low; LDY ptr high; BRK 4; STA $2fff; RTS.
    for ptr in (0x1fff, 0xfe2a, 0xff00):
        app = bytes((0xa2,ptr&255,0xa0,ptr>>8,0xa9,4,0,0,0x8d,0xff,0x2f,0x60))
        storage = StorageModel(make_volume(app=app), writable=True)
        try:
            s = Session(storage)
            s.command(b"run APP.BIN\r", b"\r\n")
            assert s.machine.sram[0x2fff] == 5, ptr
        finally:
            storage.close()
    print("PASS file-create ABI rejects pointers outside app slot")

test_pedit()
test_create_range()

test_app('ttt',b' move 1-9 (Esc exits): ',b'14253',[b'X wins!'])
test_app('ttt',b' move 1-9 (Esc exits): ',b'11\x1b',[b'O move'])
test_app('frog',b'WASD/Space, Esc exits: ',b'w\x1b',[b'Frog crossing'])
test_app('rule90',b'Step (any key) or Esc: ',b'xx\x1b',[b'....#...',b'...#.#..'])
test_app('paint',b'........\r\n',b' d\x1b',[b'@.......',b'#@......'])
test_app('tally',b'0-9 add, c clear, Esc exits: ',b'985\x1b',[b'Total (hex): 0016 Count (hex): 03'])
test_app('bytevm',b'VM> ',b'34*.\r+\r\x1b',[b'0C\r\n',b'Invalid token or stack range.'])

test_app("netctl", b"x close Esc exit: ", b"i\x1b", [b"Status (hex): 06"])
def test_network_ui():
    _, image = read_package(ROOT / "build/sdk/netctl.gpk")
    storage = StorageModel(make_volume(app=image))
    class Mailbox:
        def __init__(self): self.commands=[]
        def execute(self,ram,cmd):
            if cmd < 0x30: return storage.execute(ram,cmd)
            self.commands.append(cmd)
            ram[0xf100]=0
            if cmd==0x31:
                assert bytes(ram[0xf000:0xf00e])==bytes([4,8])+b"testpassword"
                ram[0xf000:0xf100]=bytes(256)
            elif cmd==0x33:
                assert bytes(ram[0xf000:0xf00d])==bytes([9,2])+b"localhost80"
            elif cmd==0x34:
                assert bytes(ram[0xf000:0xf006])==bytes([5])+b"GET\r\n"
            elif cmd==0x35:
                data=b"hi\x1b[2J"
                ram[0xf100:0xf101+len(data)]=bytes([len(data)])+data
            elif cmd==0x30:
                data=b"Wi-Fi up 192.0.2.1; TCP connected\r\n"
                ram[0xf100:0xf101+len(data)]=bytes([len(data)])+data
            return 0
    try:
        s=Session(storage); m=Mailbox(); s.machine.ria.storage=m
        before=len(s.machine.ria.tx); stack=s.cpu.sp
        s.machine.ria.feed_rx(b"run APP.BIN\r")
        assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(b"x close Esc exit: "))
        s.machine.ria.feed_rx(b"jtest\rpassword\riclocalhost\r80\rsGET\rrx\x1b")
        assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(PROMPT))
        out=bytes(s.machine.ria.tx[before:])
        assert b"testpassword" not in out and b"password\r\n" not in out
        assert b"********\r\n" in out
        assert b"Wi-Fi up 192.0.2.1" in out and b"hi.[2J" in out
        assert m.commands==[0x31,0x30,0x33,0x34,0x35,0x36,0x36],m.commands
        assert bytes(s.machine.ria.xram[0xf000:0xf100])==bytes(256)
        assert s.cpu.sp==stack
        print("PASS NETCTL join, masked credential, TCP requests, display sanitization, cleanup")
    finally:
        storage.close()
test_network_ui()

def test_httpget():
    _, image = read_package(ROOT / "build/sdk/httpget.gpk")
    for scenario in ("success","send_failure","dns_failure","old_firmware"):
        storage=StorageModel(make_volume(app=image))
        class Mailbox:
            def __init__(self):
                self.calls=[]; self.polls=0; self.sends=0; self.reads=0
            def execute(self,ram,cmd):
                if cmd<0x30: return storage.execute(ram,cmd)
                self.calls.append(cmd)
                ram[0xf100]=0
                if scenario=="old_firmware": return 6
                if cmd==0x33:
                    assert bytes(ram[0xf000:0xf00f])==bytes([11,2])+b"example.com80"
                    return 0
                if cmd==0x37:
                    self.polls+=1
                    if scenario=="dns_failure": return 19
                    return 17 if self.polls==1 else 0
                if cmd==0x34:
                    request=b"GET / HTTP/1.1\r\nHost: example.com\r\nConnection: close\r\n\r\n"
                    assert ram[0xf000]==len(request)
                    assert bytes(ram[0xf001:0xf001+len(request)])==request
                    self.sends+=1
                    if scenario=="send_failure": return 19
                    return 20 if self.sends==1 else 0
                if cmd==0x35:
                    self.reads+=1
                    if self.reads==1: return 20
                    if self.reads==4: return 21
                    b=(b"HTTP/1.1 200 OK\r\n\r\nHi",b"\x1b[2J")[self.reads-2]
                    ram[0xf100:0xf101+len(b)]=bytes([len(b)])+b
                return 0
        try:
            s=Session(storage); m=Mailbox(); s.machine.ria.storage=m
            before=len(s.machine.ria.tx); stack=s.cpu.sp
            s.machine.ria.feed_rx(b"run APP.BIN\r")
            assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(b"Host/IP: "))
            s.machine.ria.feed_rx(b"example.com\r")
            assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(PROMPT))
            out=bytes(s.machine.ria.tx[before:])
            if scenario=="success":
                assert b"HTTP/1.1 200 OK\r\n\r\nHi.[2J" in out,out
                assert b"[Remote closed]" in out
                assert m.calls==[0x36,0x33,0x37,0x37,0x34,0x34,0x35,0x35,0x35,0x35,0x36],m.calls
            else:
                assert b"Network status (hex): "+(b"06" if scenario=="old_firmware" else b"13") in out
                assert 0x35 not in m.calls
            assert m.calls[-1]==0x36
            assert s.cpu.sp==stack
            assert bytes(s.machine.ria.xram[0xf000:0xf100])==bytes(256)
            print("PASS HTTPGET",scenario)
        finally:
            storage.close()
test_httpget()

def test_httpsget():
    _, image=read_package(ROOT/"build/sdk/httpsget.gpk")
    for scenario in ("success","bad_clock","clock_rejected","tls_rejected","old_firmware"):
        storage=StorageModel(make_volume(app=image))
        class Mailbox:
            def __init__(self): self.calls=[]; self.polls=0; self.reads=0
            def execute(self,ram,cmd):
                if cmd<0x30: return storage.execute(ram,cmd)
                self.calls.append(cmd); ram[0xf100]=0
                if cmd==0x38:
                    assert bytes(ram[0xf000:0xf00b])==bytes([10])+b"1796472000"
                    return 6 if scenario in ("clock_rejected","old_firmware") else 0
                if cmd==0x39:
                    assert bytes(ram[0xf000:0xf010])==bytes([11,3])+b"example.com443"
                    return 0
                if cmd==0x37:
                    self.polls+=1
                    return 17 if self.polls==1 else 23 if scenario=="tls_rejected" else 0
                if cmd==0x34:
                    request=b"GET / HTTP/1.1\r\nHost: example.com\r\nConnection: close\r\n\r\n"
                    assert bytes(ram[0xf000:0xf001+len(request)])==bytes([len(request)])+request
                if cmd==0x35:
                    self.reads+=1
                    if self.reads==1:
                        b=b"HTTP/1.1 200 OK\r\n\r\nSecure"
                        ram[0xf100:0xf101+len(b)]=bytes([len(b)])+b
                        return 0
                    return 21
                return 0
        try:
            s=Session(storage); m=Mailbox(); s.machine.ria.storage=m
            before=len(s.machine.ria.tx); stack=s.cpu.sp
            s.machine.ria.feed_rx(b"run APP.BIN\r")
            assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(b"UTC epoch (10 digits): "))
            keys=b"123\r" if scenario=="bad_clock" else b"1796472000\r"
            if scenario in ("success","tls_rejected"): keys+=b"example.com\r"
            s.machine.ria.feed_rx(keys)
            assert run_until(s.cpu,s.machine,lambda:s.machine.ria.tx.endswith(PROMPT))
            out=bytes(s.machine.ria.tx[before:])
            if scenario=="success":
                assert b"TLS verified; request queued" in out and b"Secure" in out
                assert m.calls==[0x36,0x38,0x39,0x37,0x37,0x34,0x35,0x35,0x36],m.calls
            else:
                assert 0x34 not in m.calls and b"TLS verified;" not in out
            assert m.calls[-1]==0x36 and s.cpu.sp==stack
            print("PASS HTTPSGET",scenario)
        finally: storage.close()
test_httpsget()
