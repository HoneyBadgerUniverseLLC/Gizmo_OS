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
                               (b"\x1b", b"Choose 1-7 or Esc: ")):
            before = len(s.machine.ria.tx)
            sp = s.cpu.sp
            s.machine.ria.feed_rx(b"apps\r")
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(b"Choose 1-7 or Esc: "))
            s.machine.ria.feed_rx(keys)
            assert run_until(s.cpu, s.machine, lambda: s.machine.ria.tx.endswith(PROMPT))
            assert expected in s.machine.ria.tx[before:]
            assert s.cpu.sp == sp
        print("PASS application menu: launch, missing file, invalid choice, cancel")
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
