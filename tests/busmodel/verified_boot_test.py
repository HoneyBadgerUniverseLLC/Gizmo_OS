#!/usr/bin/env python3
"""Exercise the actual C load/readback state machines with the 65C02 model.

The CPU performs the reads and writes through the modeled RIA window. This
is an instruction-level test, not an electrical or cycle timing simulation.
"""
import ctypes as C
import os
from pathlib import Path
import subprocess
import tempfile

from cpu6502 import Cpu
from machine import Machine

ROOT = Path(__file__).resolve().parents[2]
BASE = 0x0200
LENGTH = 0xFD00
WINDOW = 0xFFE0
LOOP = 0x10
MAILBOX = 0x03
BANNER = b'GizmoOS native kernel\r\n'
Byte = C.c_uint8
BytePtr = C.POINTER(Byte)


class Load(C.Structure):
    _fields_ = [('image', BytePtr), ('len', C.c_size_t), ('pos', C.c_size_t),
                ('base', C.c_uint16), ('final_store_pending', C.c_bool)]


class Verify(C.Structure):
    _fields_ = [('image', BytePtr), ('len', C.c_size_t), ('pos', C.c_size_t),
                ('base', C.c_uint16), ('failed', C.c_bool)]


def bind(lib):
    signatures = {
        'memload_encode': ([BytePtr, BytePtr, BytePtr], None),
        'action_load_init': ([C.POINTER(Load), BytePtr, C.c_size_t, C.c_uint16], None),
        'action_load_patch': ([C.POINTER(Load), BytePtr, Byte, Byte], C.c_bool),
        'action_load_read': ([C.POINTER(Load), Byte, BytePtr, Byte, Byte], C.c_int),
        'action_verify_init': ([C.POINTER(Verify), BytePtr, C.c_size_t, C.c_uint16, BytePtr], None),
        'action_verify_byte': ([C.POINTER(Verify), Byte, BytePtr], C.c_int),
    }
    for name, (args, result) in signatures.items():
        fn = getattr(lib, name)
        fn.argtypes, fn.restype = args, result


def exercise(lib, image, corrupt=None):
    data = (Byte * len(image)).from_buffer_copy(image)
    machine = Machine()
    load, verify = Load(), Verify()
    copy_loop, read_loop = (Byte * 7)(), (Byte * 8)()
    byte_off, addr_off = Byte(), Byte()
    phase = 'copy'
    complete = False
    mismatch = False
    last_write = None

    def publish(loop):
        machine.ria.regs[LOOP:LOOP + len(loop)] = bytes(loop)

    def read(addr):
        nonlocal complete
        if phase != 'kernel' and addr >= WINDOW:
            reg = addr - WINDOW
            value = machine.ria.regs[reg]
            if phase == 'copy':
                event = lib.action_load_read(C.byref(load), reg, copy_loop,
                                             byte_off, addr_off)
                if event == 1:
                    publish(copy_loop)
                elif event == 2:
                    assert last_write == (BASE + LENGTH - 1, image[LENGTH - 1])
                    complete = True
            return value
        return machine.read(addr)

    def write(addr, value):
        nonlocal last_write, complete, mismatch
        if phase == 'verify' and addr == WINDOW + MAILBOX:
            result = lib.action_verify_byte(C.byref(verify), value, read_loop)
            if result == 0:
                publish(read_loop)
            elif result == 1:
                complete = True
            else:
                mismatch = True
        else:
            assert phase == 'kernel' or addr < WINDOW, hex(addr)
            machine.write(addr, value)
            last_write = (addr, value)

    cpu = Cpu(read, write)
    lib.memload_encode(copy_loop, C.byref(byte_off), C.byref(addr_off))
    lib.action_load_init(C.byref(load), data, LENGTH, BASE)
    assert lib.action_load_patch(C.byref(load), copy_loop, byte_off, addr_off)
    publish(copy_loop)
    machine.ria.set_reset_vector(0xFFF0)
    cpu.reset()
    for _ in range(LENGTH * 3 + 1):
        cpu.step()
        if complete:
            break
    assert complete and load.pos == LENGTH
    assert machine.sram[BASE:BASE + LENGTH] == image[:LENGTH]
    if corrupt is not None:
        machine.sram[BASE + corrupt] ^= 0x80

    phase, complete = 'verify', False
    lib.action_verify_init(C.byref(verify), data, LENGTH, BASE, read_loop)
    publish(read_loop)
    cpu.reset()
    for _ in range(LENGTH * 3 + 1):
        cpu.step()
        if complete or mismatch:
            break
    if corrupt is not None:
        assert mismatch and not complete and verify.pos == corrupt
        assert not machine.ria.tx
        return
    assert complete and not mismatch and verify.pos == LENGTH
    phase = 'kernel'
    machine.ria.regs[0x1A:0x20] = image[-6:]
    cpu.reset()
    assert cpu.pc == BASE
    for _ in range(100000):
        cpu.step()
        if machine.ria.tx == BANNER:
            break
    assert machine.ria.tx == BANNER
    machine.ria.feed_rx(b'echo v\r')
    for _ in range(100000):
        cpu.step()
        if machine.ria.tx.endswith(b'echo v\r\nv\r\ngizmo> '):
            break
    assert machine.ria.tx == BANNER + b'gizmo> echo v\r\nv\r\ngizmo> '


def main():
    image = (ROOT / 'build/kernel/gizmo-kernel.bin').read_bytes()
    with tempfile.TemporaryDirectory() as temp:
        library = Path(temp) / 'action.so'
        subprocess.run([os.environ.get('CC', 'cc'), '-shared', '-fPIC', '-std=c99',
                        '-Wall', '-Wextra', '-Werror',
                        str(ROOT / 'firmware/common/action.c'),
                        str(ROOT / 'firmware/common/memload.c'), '-o', str(library)], check=True)
        lib = C.CDLL(str(library))
        bind(lib)
        exercise(lib, image)
        print('PASS: C loader and readback verified all 64768 bytes; kernel banner and native shell echo')
        for offset in (0, 0x100, LENGTH - 1):
            exercise(lib, image, offset)
            print(f'PASS: corrupted SRAM at ${BASE + offset:04X} refused kernel entry')


if __name__ == '__main__':
    main()
