# SPDX-License-Identifier: GPL-3.0-only
"""Binding for the independently compiled HB_BADGE CPU, using the Badge bus."""
import ctypes as c

Read = c.CFUNCTYPE(c.c_uint8, c.c_uint16)
Write = c.CFUNCTYPE(None, c.c_uint16, c.c_uint8)

class CPUState(c.Structure):
    _fields_ = [("cycles", c.c_uint64), ("pc", c.c_uint16),
                ("a", c.c_uint8), ("x", c.c_uint8), ("y", c.c_uint8),
                ("sp", c.c_uint8), ("p", c.c_uint8),
                ("waiting", c.c_uint8), ("stopped", c.c_uint8)]

class NativeCPU:
    def __init__(self, library, bus):
        self.bus = bus
        self.state = CPUState()
        self.lib = c.CDLL(str(library))
        self.read = Read(bus.__getitem__)
        self.write = Write(bus.__setitem__)
        self.lib.hb_reset.argtypes = [c.POINTER(CPUState), Read]
        self.lib.hb_reset.restype = None
        self.lib.hb_step.argtypes = [c.POINTER(CPUState), Read, Write, c.c_int]
        self.lib.hb_step.restype = c.c_int
        self.lib.hb_reset(c.byref(self.state), self.read)

    def step(self, nmi=False):
        """Advance one instruction (or idle tick); nmi is an explicit edge."""
        self.bus.advance_rx(self.state.cycles)
        n = self.lib.hb_step(c.byref(self.state), self.read, self.write,
                             int(self.bus.irq) | (2 if nmi else 0))
        if n < 0:
            raise NotImplementedError(f"CPU fault (invalid packed BCD or unsupported operation) at ${self.state.pc:04X}")
        return n
