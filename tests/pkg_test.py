import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import gizmo_pkg as g

class Packages(unittest.TestCase):
    def test_roundtrip(self):
        data = g.pack("hello", "1.2.3", b"abc")
        meta, image = g.unpack(data)
        self.assertEqual(image, b"abc")
        self.assertEqual(meta["load"], 0x2000)
        self.assertEqual(g.pack("hello", "1.2.3", b"abc"), data)
    def test_invalid(self):
        for name in ("../escape", "UPPER", ""):
            with self.assertRaises(ValueError):
                g.pack(name, "1.2.3", b"x")
        for image in (b"", b"x"*(g.MAX_IMAGE+1)):
            with self.assertRaises(ValueError):
                g.pack("app", "1.2.3", image)
        data = g.pack("app", "1.2.3", b"x")
        for invalid in (data[:-1], data[:-1]+b"z", b"bad"):
            with self.assertRaises(ValueError):
                g.unpack(invalid)
    def test_loader_limit_and_export(self):
        self.assertEqual(g.MAX_IMAGE, 0xdf00)
        payload = bytes(range(256)) * 223
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            src = root / "source.gpk"
            src.write_bytes(g.pack("app", "1.0.0", payload))
            target = g.export_raw(src, root, "APP.BIN")
            self.assertEqual(target.read_bytes(), payload)
            with self.assertRaises(FileExistsError):
                g.export_raw(src, root, "APP.BIN")
            for name in ("../APP.BIN", "TOOLONG99.BIN", "app.bin", "APP.GPK"):
                with self.assertRaises(ValueError):
                    g.export_raw(src, root, name)
            with self.assertRaises(ValueError):
                g.export_raw(src, root / "missing", "NEW.BIN")
            src.write_bytes(src.read_bytes()[:-1] + b"!")
            with self.assertRaises(ValueError):
                g.export_raw(src, root, "NEW.BIN")
            self.assertFalse((root / "NEW.BIN").exists())
            self.assertEqual(target.read_bytes(), payload)

    def test_stage(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            source = root / "source.gpk"
            source.write_bytes(g.pack("app", "1.2.3", b"x"))
            target = g.stage(source, root / "stage")
            self.assertEqual(target.name, "app.gpk")
            self.assertEqual(list(g.catalog(target.parent))[0]["name"], "app")
            with self.assertRaises(FileExistsError):
                g.stage(source, target.parent)
            self.assertEqual(target.read_bytes(), source.read_bytes())

if __name__ == "__main__":
    unittest.main()
