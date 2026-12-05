"""Synthetic FAT16 volume and ctypes binding for the bus-model shell tests.

The image mirrors tests/storage_service_test.c: one FAT, 32 root entries, a
fragmented 700-byte file, an empty file, a directory and a control-byte
fixture. The storage service itself is the firmware C code, compiled into a
small shared library and driven through ctypes, so the 65C02 transcript runs
against the real FAT reader and service, not a Python re-implementation.
"""

import ctypes
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))

TOTAL_SECTORS = 5000
FAT_LBA = 1
FAT_SECTORS = 20
ROOT_LBA = 21
ROOT_ENTRIES = 32
DATA_LBA = 23


def _w16(buf, offset, value):
    buf[offset] = value & 0xFF
    buf[offset + 1] = (value >> 8) & 0xFF


def _w32(buf, offset, value):
    _w16(buf, offset, value & 0xFFFF)
    _w16(buf, offset + 2, (value >> 16) & 0xFFFF)


def _entry(buf, offset, name, attr, cluster, size):
    raw = name.encode("ascii")
    assert len(raw) == 11
    buf[offset:offset + 11] = raw
    buf[offset + 11] = attr
    _w16(buf, offset + 26, cluster)
    _w32(buf, offset + 28, size)


def make_volume(app=None, app_name='APP     BIN'):
    """Return the FAT16 image as a bytearray.

    When `app` is given it is stored as APP.BIN in cluster 9, so the shell's
    `run` command can load it into the application slot.
    """
    image = bytearray(TOTAL_SECTORS * 512)

    boot = 0
    image[boot] = 0xEB
    _w16(image, boot + 11, 512)
    image[boot + 13] = 1
    _w16(image, boot + 14, 1)
    image[boot + 16] = 1
    _w16(image, boot + 17, ROOT_ENTRIES)
    _w16(image, boot + 19, TOTAL_SECTORS)
    _w16(image, boot + 22, FAT_SECTORS)
    image[boot + 510] = 0x55
    image[boot + 511] = 0xAA

    fat = FAT_LBA * 512
    _w16(image, fat + 0, 0xFFF8)
    _w16(image, fat + 2, 0xFFFF)
    _w16(image, fat + 2 * 2, 8)      # HELLO.TXT: 2 -> 8, fragmented
    _w16(image, fat + 8 * 2, 0xFFFF)
    _w16(image, fat + 4 * 2, 0xFFFF)  # SUBDIR
    _w16(image, fat + 6 * 2, 0xFFFF)  # CTRL.BIN
    _w16(image, fat + 7 * 2, 0xFFFF)  # ONE.TXT

    root = ROOT_LBA * 512
    _entry(image, root + 0, "VOLUME     ", 0x08, 0, 0)
    _entry(image, root + 32, "HELLO   TXT", 0x20, 2, 700)
    _entry(image, root + 64, "EMPTY   TXT", 0x20, 0, 0)
    _entry(image, root + 96, "SUBDIR     ", 0x10, 4, 0)
    _entry(image, root + 128, "CTRL    BIN", 0x20, 6, 12)
    _entry(image, root + 160, "ONE     TXT", 0x20, 7, 1)

    data = DATA_LBA * 512
    image[data:data + 512] = b"A" * 512            # cluster 2
    image[data + 2 * 512] = ord("x")                # cluster 4 payload
    control = bytes([0x01, 0x1B]) + b"[31mred" + bytes([0x00, 0x7F, 0x0A])
    image[data + 4 * 512:data + 4 * 512 + len(control)] = control
    image[data + 5 * 512] = ord("Z")
    image[data + 6 * 512:data + 6 * 512 + 188] = b"B" * 188

    if app is not None:
        assert len(app) <= 0xdf01, "fixture app exceeds test budget"
        count = (len(app) + 511) // 512
        for i in range(count):
            _w16(image, fat + (9 + i) * 2, 10 + i if i + 1 < count else 0xFFFF)
        _entry(image, root + 192, app_name, 0x20, 9 if count else 0, len(app))
        image[data + 7 * 512:data + 7 * 512 + len(app)] = app
    return image


_LIB = None


def _library(writable=False):
    global _LIB
    key = "write" if writable else "read"
    if _LIB is not None and key in _LIB:
        return _LIB[key]
    out_dir = os.path.join(ROOT, "build", "native")
    os.makedirs(out_dir, exist_ok=True)
    suffix = ".dylib" if os.sys.platform == "darwin" else ".so"
    out = os.path.join(out_dir, "libstorage_model_" + key + suffix)
    sources = [
        os.path.join(ROOT, "firmware", "common", "storage_service.c"),
        os.path.join(ROOT, "firmware", "common", "fat_ro.c"),
        os.path.join(HERE, "storage_model_adapter.c"),
    ]
    if writable:
        sources.insert(2, os.path.join(ROOT, "firmware", "common", "fat_rw.c"))
    # Headers matter too: a version or layout change must trigger a rebuild.
    headers = [
        os.path.join(ROOT, "firmware", "common", "storage_service.h"),
        os.path.join(ROOT, "firmware", "common", "fat_ro.h"),
    ]
    newest = max(os.path.getmtime(path) for path in sources + headers)
    if not os.path.exists(out) or os.path.getmtime(out) < newest:
        flags = ["-DGIZMO_STORAGE_WRITE=1"] if writable else []
        subprocess.run([
            os.environ.get("CC", "cc"), "-std=c99", "-O2", "-shared", "-fPIC",
            *flags,
            "-I", os.path.join(ROOT, "firmware", "common"),
            *sources, "-o", out,
        ], check=True)
    lib = ctypes.CDLL(out)
    lib.gizmo_model_storage_new.restype = ctypes.c_void_p
    lib.gizmo_model_storage_new.argtypes = [ctypes.c_char_p, ctypes.c_uint32]
    lib.gizmo_model_storage_exec.restype = ctypes.c_uint8
    lib.gizmo_model_storage_exec.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint8), ctypes.c_uint8]
    lib.gizmo_model_storage_free.argtypes = [ctypes.c_void_p]
    lib.gizmo_model_storage_set_media.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    if _LIB is None:
        _LIB = {}
    _LIB[key] = lib
    return lib


class StorageModel:
    """Storage service backed by an in-memory FAT16 image."""

    def __init__(self, image, writable=False):
        self.lib = _library(writable)
        self._image = bytes(image)
        self.sectors = len(self._image) // 512
        self.handle = self.lib.gizmo_model_storage_new(
            self._image, self.sectors)
        if not self.handle:
            raise MemoryError("storage model allocation failed")
        self._source = None
        self._xram = None

    def execute(self, xram, command):
        if self._source is not xram:
            self._source = xram
            self._xram = (ctypes.c_uint8 * len(xram)).from_buffer(xram)
        return self.lib.gizmo_model_storage_exec(
            self.handle, self._xram, command)

    def set_present(self, present):
        self.lib.gizmo_model_storage_set_media(self.handle, 1 if present else 0)

    def close(self):
        if self.handle:
            self.lib.gizmo_model_storage_free(self.handle)
            self.handle = None

    def __del__(self):
        self.close()
