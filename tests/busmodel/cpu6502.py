"""Minimal 65C02 core for the GizmoOS host bus model.

Implements the opcodes the native kernel currently uses plus the common
load/store/branch/stack/ALU set, so the model grows with the kernel instead
of emulating stock firmware. Only the documented 6502 legal opcodes are
supported; illegal/undocumented opcodes raise NotImplementedError so a
kernel bug shows up here rather than silently on hardware.

Memory is supplied by a read()/write() callable pair (the RP6502 machine
model), which lets the RIA register window at $FFE0-$FFFF overlay SRAM.
"""


class Cpu:
    NEG = 0x80
    OVF = 0x40
    BRK = 0x10
    DEC = 0x08
    IRQ = 0x04
    ZER = 0x02
    CAR = 0x01

    def __init__(self, read, write):
        self.read = read
        self.write = write
        self.a = 0
        self.x = 0
        self.y = 0
        self.sp = 0xFF
        self.pc = 0
        self.p = 0x34  # I and B set, like a fresh 6502
        self.cycles = 0
        self._halted = False

    # -- flags -----------------------------------------------------------
    def _set_nz(self, value):
        value &= 0xFF
        self.p = (self.p & ~(Cpu.NEG | Cpu.ZER)) | (Cpu.NEG if value & 0x80 else 0) | (Cpu.ZER if value == 0 else 0)
        return value

    def _carry_in(self):
        return 1 if (self.p & Cpu.CAR) else 0

    def _set_carry(self, cond):
        self.p = (self.p & ~Cpu.CAR) | (Cpu.CAR if cond else 0)

    def _set_overflow(self, cond):
        self.p = (self.p & ~Cpu.OVF) | (Cpu.OVF if cond else 0)

    def _push(self, value):
        self.write(0x0100 | self.sp, value & 0xFF)
        self.sp = (self.sp - 1) & 0xFF

    def _pop(self):
        self.sp = (self.sp + 1) & 0xFF
        return self.read(0x0100 | self.sp)

    def reset(self):
        lo = self.read(0xFFFC)
        hi = self.read(0xFFFD)
        self.pc = lo | (hi << 8)
        self.sp = 0xFF
        self.p = 0x34
        self._halted = False

    # -- addressing ------------------------------------------------------
    def _fetch(self):
        v = self.read(self.pc)
        self.pc = (self.pc + 1) & 0xFFFF
        return v

    def _fetch16(self):
        lo = self._fetch()
        hi = self._fetch()
        return lo | (hi << 8)

    def _read_abs_x(self, addr):
        return self.read((addr + self.x) & 0xFFFF)

    def _write_abs_x(self, addr, value):
        self.write((addr + self.x) & 0xFFFF, value)

    def _read_abs_y(self, addr):
        return self.read((addr + self.y) & 0xFFFF)

    def _branch(self, cond, rel):
        if cond:
            self.pc = (self.pc + rel) & 0xFFFF
            self.cycles += 1

    # -- execution -------------------------------------------------------
    def step(self):
        op = self._fetch()
        self.cycles += 1
        p = self.p

        def abs_addr():
            return self._fetch16()

        # Load/store
        if op == 0xA9:  # LDA #imm
            self.a = self._set_nz(self._fetch())
        elif op == 0xA5:  # LDA zp
            self.a = self._set_nz(self.read(self._fetch()))
        elif op == 0xB5:  # LDA zp,X
            self.a = self._set_nz(self.read((self._fetch() + self.x) & 0xFF))
        elif op == 0xAD:  # LDA abs
            self.a = self._set_nz(self.read(abs_addr()))
        elif op == 0xBD:  # LDA abs,X
            self.a = self._set_nz(self._read_abs_x(abs_addr()))
        elif op == 0xB9:  # LDA abs,Y
            self.a = self._set_nz(self._read_abs_y(abs_addr()))
        elif op == 0xA1:  # LDA (zp,X)
            zp = self._fetch()
            ptr = self.read((zp + self.x) & 0xFF) | (self.read((zp + self.x + 1) & 0xFF) << 8)
            self.a = self._set_nz(self.read(ptr))
        elif op == 0xB2:  # LDA (zp) - 65C02
            zp = self._fetch()
            ptr = self.read(zp) | (self.read((zp + 1) & 0xFF) << 8)
            self.a = self._set_nz(self.read(ptr))
        elif op == 0xB1:  # LDA (zp),Y
            zp = self._fetch()
            ptr = self.read(zp) | (self.read((zp + 1) & 0xFF) << 8)
            self.a = self._set_nz(self.read((ptr + self.y) & 0xFFFF))

        elif op == 0xA2:  # LDX #imm
            self.x = self._set_nz(self._fetch())
        elif op == 0xA6:  # LDX zp
            self.x = self._set_nz(self.read(self._fetch()))
        elif op == 0xB6:  # LDX zp,Y
            self.x = self._set_nz(self.read((self._fetch() + self.y) & 0xFF))
        elif op == 0xAE:  # LDX abs
            self.x = self._set_nz(self.read(abs_addr()))
        elif op == 0xBE:  # LDX abs,Y
            self.x = self._set_nz(self._read_abs_y(abs_addr()))

        elif op == 0xA0:  # LDY #imm
            self.y = self._set_nz(self._fetch())
        elif op == 0xA4:  # LDY zp
            self.y = self._set_nz(self.read(self._fetch()))
        elif op == 0xB4:  # LDY zp,X
            self.y = self._set_nz(self.read((self._fetch() + self.x) & 0xFF))
        elif op == 0xAC:  # LDY abs
            self.y = self._set_nz(self.read(abs_addr()))
        elif op == 0xBC:  # LDY abs,X
            self.y = self._set_nz(self._read_abs_x(abs_addr()))

        elif op == 0x85:  # STA zp
            self.write(self._fetch(), self.a)
        elif op == 0x95:  # STA zp,X
            self.write((self._fetch() + self.x) & 0xFF, self.a)
        elif op == 0x8D:  # STA abs
            self.write(abs_addr(), self.a)
        elif op == 0x9D:  # STA abs,X
            self._write_abs_x(abs_addr(), self.a)
        elif op == 0x99:  # STA abs,Y
            self.write((abs_addr() + self.y) & 0xFFFF, self.a)
        elif op == 0x81:  # STA (zp,X)
            zp = self._fetch()
            ptr = self.read((zp + self.x) & 0xFF) | (self.read((zp + self.x + 1) & 0xFF) << 8)
            self.write(ptr, self.a)
        elif op == 0x91:  # STA (zp),Y
            zp = self._fetch()
            ptr = self.read(zp) | (self.read((zp + 1) & 0xFF) << 8)
            self.write((ptr + self.y) & 0xFFFF, self.a)
        elif op == 0x92:  # STA (zp) - 65C02
            zp = self._fetch()
            ptr = self.read(zp) | (self.read((zp + 1) & 0xFF) << 8)
            self.write(ptr, self.a)

        elif op == 0x86:  # STX zp
            self.write(self._fetch(), self.x)
        elif op == 0x96:  # STX zp,Y
            self.write((self._fetch() + self.y) & 0xFF, self.x)
        elif op == 0x8E:  # STX abs
            self.write(abs_addr(), self.x)

        elif op == 0x84:  # STY zp
            self.write(self._fetch(), self.y)
        elif op == 0x94:  # STY zp,X
            self.write((self._fetch() + self.x) & 0xFF, self.y)
        elif op == 0x8C:  # STY abs
            self.write(abs_addr(), self.y)

        # Transfers
        elif op == 0xAA:  # TAX
            self.x = self._set_nz(self.a)
        elif op == 0xA8:  # TAY
            self.y = self._set_nz(self.a)
        elif op == 0x8A:  # TXA
            self.a = self._set_nz(self.x)
        elif op == 0x98:  # TYA
            self.a = self._set_nz(self.y)
        elif op == 0xBA:  # TSX
            self.x = self._set_nz(self.sp)
        elif op == 0x9A:  # TXS
            self.sp = self.x

        # Stack
        elif op == 0x48:  # PHA
            self._push(self.a)
        elif op == 0x68:  # PLA
            self.a = self._set_nz(self._pop())
        elif op == 0x08:  # PHP
            self._push(self.p | Cpu.BRK)
        elif op == 0x28:  # PLP
            self.p = (self._pop() & ~Cpu.BRK) | Cpu.BRK

        # ALU with accumulator
        elif op in (0x69, 0x65, 0x75, 0x6D, 0x7D, 0x79, 0x61, 0x71):  # ADC
            m = self._alu_operand(op)
            self._adc(m)
        elif op in (0xE9, 0xE5, 0xF5, 0xED, 0xFD, 0xF9, 0xE1, 0xF1):  # SBC
            m = self._alu_operand(op)
            self._sbc(m)
        elif op in (0xC9, 0xC5, 0xD5, 0xCD, 0xDD, 0xD9, 0xC1, 0xD1):  # CMP
            m = self._alu_operand(op)
            self._set_nz(self.a - m)
            self._set_carry(self.a >= m)
        elif op in (0xE0, 0xE4, 0xEC):  # CPX
            m = self._cmp_operand(op, self.x)
            self._set_nz(self.x - m)
            self._set_carry(self.x >= m)
        elif op in (0xC0, 0xC4, 0xCC):  # CPY
            m = self._cmp_operand(op, self.y)
            self._set_nz(self.y - m)
            self._set_carry(self.y >= m)
        elif op in (0x29, 0x25, 0x35, 0x2D, 0x3D, 0x39, 0x21, 0x31):  # AND
            self.a = self._set_nz(self.a & self._alu_operand(op))
        elif op in (0x09, 0x05, 0x15, 0x0D, 0x1D, 0x19, 0x01, 0x11):  # ORA
            self.a = self._set_nz(self.a | self._alu_operand(op))
        elif op in (0x49, 0x45, 0x55, 0x4D, 0x5D, 0x59, 0x41, 0x51):  # EOR
            self.a = self._set_nz(self.a ^ self._alu_operand(op))
        elif op in (0x24, 0x2C):  # BIT
            m = self._alu_operand(op)
            self.p = (self.p & ~(Cpu.NEG | Cpu.OVF | Cpu.ZER)) | (m & (Cpu.NEG | Cpu.OVF)) | (Cpu.ZER if (self.a & m) == 0 else 0)

        # Increment / decrement
        elif op in (0xE6, 0xF6, 0xEE, 0xFE):  # INC
            self._rmw(op, lambda v: self._set_nz(v + 1))
        elif op in (0xC6, 0xD6, 0xCE, 0xDE):  # DEC
            self._rmw(op, lambda v: self._set_nz(v - 1))
        elif op == 0xE8:  # INX
            self.x = self._set_nz(self.x + 1)
        elif op == 0xC8:  # INY
            self.y = self._set_nz(self.y + 1)
        elif op == 0xCA:  # DEX
            self.x = self._set_nz(self.x - 1)
        elif op == 0x88:  # DEY
            self.y = self._set_nz(self.y - 1)

        # Shifts and rotates
        elif op in (0x0A, 0x06, 0x16, 0x0E, 0x1E):  # ASL
            self._shift(op, left=True, rotate=False)
        elif op in (0x4A, 0x46, 0x56, 0x4E, 0x5E):  # LSR
            self._shift(op, left=False, rotate=False)
        elif op in (0x2A, 0x26, 0x36, 0x2E, 0x3E):  # ROL
            self._shift(op, left=True, rotate=True)
        elif op in (0x6A, 0x66, 0x76, 0x6E, 0x7E):  # ROR
            self._shift(op, left=False, rotate=True)

        # Flags
        elif op == 0x18:  # CLC
            self._set_carry(False)
        elif op == 0x38:  # SEC
            self._set_carry(True)
        elif op == 0x58:  # CLI
            self.p &= ~Cpu.IRQ
        elif op == 0x78:  # SEI
            self.p |= Cpu.IRQ
        elif op == 0xB8:  # CLV
            self._set_overflow(False)
        elif op == 0xD8:  # CLD
            self.p &= ~Cpu.DEC
        elif op == 0xF8:  # SED
            self.p |= Cpu.DEC

        # Branches
        elif op == 0x10:  # BPL
            self._branch(not (p & Cpu.NEG), self._rel())
        elif op == 0x30:  # BMI
            self._branch(bool(p & Cpu.NEG), self._rel())
        elif op == 0x50:  # BVC
            self._branch(not (p & Cpu.OVF), self._rel())
        elif op == 0x70:  # BVS
            self._branch(bool(p & Cpu.OVF), self._rel())
        elif op == 0x90:  # BCC
            self._branch(not (p & Cpu.CAR), self._rel())
        elif op == 0xB0:  # BCS
            self._branch(bool(p & Cpu.CAR), self._rel())
        elif op == 0xD0:  # BNE
            self._branch(not (p & Cpu.ZER), self._rel())
        elif op == 0xF0:  # BEQ
            self._branch(bool(p & Cpu.ZER), self._rel())
        elif op == 0x80:  # BRA (65C02)
            self._branch(True, self._rel())

        # Control flow
        elif op == 0x4C:  # JMP abs
            self.pc = abs_addr()
        elif op == 0x6C:  # JMP (abs)
            ptr = abs_addr()
            self.pc = self.read(ptr) | (self.read((ptr + 1) & 0xFFFF) << 8)
        elif op == 0x20:  # JSR abs
            target = abs_addr()
            ret = (self.pc - 1) & 0xFFFF
            self._push(ret >> 8)
            self._push(ret & 0xFF)
            self.pc = target
        elif op == 0x60:  # RTS
            lo = self._pop()
            hi = self._pop()
            self.pc = ((lo | (hi << 8)) + 1) & 0xFFFF
        elif op == 0x40:  # RTI
            self.p = self._pop()
            lo = self._pop()
            hi = self._pop()
            self.pc = lo | (hi << 8)

        # Misc
        elif op == 0xEA:  # NOP
            pass
        elif op == 0x00:  # BRK: software interrupt via the IRQ vector
            # W65C02S BRK consumes an opcode and a signature byte.
            self._fetch()
            ret = self.pc
            self._push(ret >> 8)
            self._push(ret & 0xFF)
            self._push(self.p | Cpu.BRK)
            self.p = (self.p | Cpu.IRQ) & ~Cpu.DEC
            lo = self.read(0xFFFE)
            hi = self.read(0xFFFF)
            self.pc = lo | (hi << 8)
        else:
            raise NotImplementedError(f"opcode 0x{op:02X} at 0x{self.pc - 1:04X}")

    def _rel(self):
        rel = self._fetch()
        return rel - 0x100 if rel & 0x80 else rel

    def _alu_operand(self, op):
        mode = op & 0x1C
        if op in (0x69, 0xE9, 0xC9, 0x29, 0x09, 0x49):  # immediate
            return self._fetch()
        if mode == 0x04:  # zp
            return self.read(self._fetch())
        if mode == 0x14:  # zp,X
            return self.read((self._fetch() + self.x) & 0xFF)
        if mode == 0x0C:  # abs
            return self.read(self._fetch16())
        if mode == 0x1C:  # abs,X
            return self._read_abs_x(self._fetch16())
        if mode == 0x19 or op == 0x39:  # abs,Y
            return self._read_abs_y(self._fetch16())
        if op in (0x21, 0xE1, 0xC1, 0x01, 0x41, 0x24, 0x2C):  # (zp,X) / BIT abs
            if op == 0x2C:
                return self.read(self._fetch16())
            zp = self._fetch()
            ptr = self.read((zp + self.x) & 0xFF) | (self.read((zp + self.x + 1) & 0xFF) << 8)
            return self.read(ptr)
        if op in (0x31, 0xF1, 0xD1, 0x11, 0x51, 0x71):  # (zp),Y
            zp = self._fetch()
            ptr = self.read(zp) | (self.read((zp + 1) & 0xFF) << 8)
            return self.read((ptr + self.y) & 0xFFFF)
        raise NotImplementedError(f"alu operand opcode 0x{op:02X}")

    def _cmp_operand(self, op, reg):
        if op == 0xE0 or op == 0xC0:  # immediate
            return self._fetch()
        if op == 0xE4 or op == 0xC4:  # zp
            return self.read(self._fetch())
        return self.read(self._fetch16())  # abs

    def _adc(self, m):
        total = self.a + m + self._carry_in()
        self._set_carry(total > 0xFF)
        self._set_overflow((~(self.a ^ m) & (self.a ^ total)) & 0x80)
        self.a = self._set_nz(total)

    def _sbc(self, m):
        self._adc(m ^ 0xFF)

    def _rmw(self, op, fn):
        if op in (0xE6, 0xC6):  # zp
            addr = self._fetch()
        elif op in (0xF6, 0xD6):  # zp,X
            addr = (self._fetch() + self.x) & 0xFF
        elif op in (0xEE, 0xCE):  # abs
            addr = self._fetch16()
        else:  # abs,X
            addr = (self._fetch16() + self.x) & 0xFFFF
        self.write(addr, fn(self.read(addr)))

    def _shift(self, op, left, rotate):
        if op in (0x0A, 0x4A, 0x2A, 0x6A):  # accumulator
            value = self.a
            result = self._shift_value(value, left, rotate)
            self.a = self._set_nz(result)
            return
        if op in (0x06, 0x46, 0x26, 0x66):  # zp
            addr = self._fetch()
        elif op in (0x16, 0x56, 0x36, 0x76):  # zp,X
            addr = (self._fetch() + self.x) & 0xFF
        elif op in (0x0E, 0x4E, 0x2E, 0x6E):  # abs
            addr = self._fetch16()
        else:  # abs,X
            addr = (self._fetch16() + self.x) & 0xFFFF
        value = self.read(addr)
        result = self._shift_value(value, left, rotate)
        self.write(addr, self._set_nz(result))

    def _shift_value(self, value, left, rotate):
        carry = self._carry_in()
        if left:
            if rotate:
                out = (value & 0x80) != 0
                result = ((value << 1) & 0xFF) | carry
            else:
                out = (value & 0x80) != 0
                result = (value << 1) & 0xFF
        else:
            if rotate:
                out = (value & 0x01) != 0
                result = (value >> 1) | (carry << 7)
            else:
                out = (value & 0x01) != 0
                result = value >> 1
        self._set_carry(out)
        return result
