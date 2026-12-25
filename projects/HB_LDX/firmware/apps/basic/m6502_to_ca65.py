#!/usr/bin/env python3
"""Convert the historical MACRO-10 Microsoft BASIC 6502 source to ca65.

The upstream file was assembled by DEC MACRO-10 with a ``SEARCH M6502``
universal file that is not in the Microsoft repository. This tool
implements the MACRO-10 constructs the source uses and the handful of
M6502 macro-library operations it calls (immediate loads, ``(zp),Y``
loads/stores, ``XWD`` byte records, ``ADR`` words, ``DC``/``DT`` strings,
``BLOCK`` reservations). It does not modify the upstream file and does not
contain an interpreter of its own.

Output is plain ca65 assembly.
"""

import argparse
import os
import re
import subprocess
import sys

MNEMONICS = {
    "ADC", "AND", "ASL", "BCC", "BCS", "BEQ", "BIT", "BMI", "BNE", "BPL",
    "BRK", "BVC", "BVS", "CLC", "CLD", "CLI", "CLV", "CMP", "CPX", "CPY",
    "DEC", "DEX", "DEY", "EOR", "INC", "INX", "INY", "JMP", "JSR", "LDA",
    "LDX", "LDY", "LSR", "NOP", "ORA", "PHA", "PHP", "PLA", "PLP", "ROL",
    "ROR", "RTI", "RTS", "SBC", "SEC", "SED", "SEI", "STA", "STX", "STY",
    "TAX", "TAY", "TSX", "TXA", "TXS", "TYA",
}

# M6502 macro-library operations, reduced to their 6502 meaning.
IMMEDIATE = {
    "LDAI": "lda", "LDXI": "ldx", "LDYI": "ldy", "ADCI": "adc",
    "SBCI": "sbc", "ANDI": "and", "ORAI": "ora", "EORI": "eor",
    "CMPI": "cmp", "CPXI": "cpx", "CPYI": "cpy",
}
INDIRECT_Y = {
    "LDADY": "lda", "STADY": "sta", "CMPDY": "cmp", "ADCDY": "adc",
    "SBCDY": "sbc", "ANDDY": "and", "ORDY": "ora", "EORDY": "eor",
}

# Directives that only affect the source listing or the retired assembler.
DROP_DIRECTIVES = {
    "TITLE", "SUBTTL", "PAGE", "SALL", "RADIX", "SEARCH", "LIST", "NOLIST", "PRINTX",
    "XLIST", "XCREF", ".XCREF", ".CREF", "PURGE", "EJECT",
}

CONDITIONALS = {
    "IF", "IFE", "IFN", "IF1", "IF2", "IFDEF", "IFNDEF", "IFB", "IFNB",
    "IFIDN", "IFDIF", "IFLE", "IFG", "IFGE", "IFL",
}


def sym(name):
    """MACRO-10 symbol names are significant to six characters."""
    return name.upper()[:6]


class ConvertError(Exception):
    pass


class UnknownSymbol(ConvertError):
    pass


def strip_comment(text):
    """Remove a ``;`` comment, honouring double-quoted strings."""
    quote = False
    for i, ch in enumerate(text):
        if ch == '"':
            quote = not quote
        elif ch == ";" and not quote:
            return text[:i].rstrip()
    return text.rstrip()


def find_group(text, start):
    """Return (body, index_after_closing) for the ``<...>`` at ``start``."""
    if start >= len(text) or text[start] != "<":
        raise ConvertError("expected '<' at column %d" % (start + 1))
    depth = 0
    for i in range(start, len(text)):
        if text[i] == "<":
            depth += 1
        elif text[i] == ">":
            depth -= 1
            if depth == 0:
                return text[start + 1:i], i + 1
    raise ConvertError("unterminated '<' group")


def split_top(text, separator=","):
    """Split on a separator outside quotes and angle groups."""
    parts = []
    start = 0
    depth = 0
    quote = False
    for i, ch in enumerate(text):
        if ch == '"':
            quote = not quote
        elif not quote:
            if ch == "<":
                depth += 1
            elif ch == ">":
                depth -= 1
            elif ch == separator and depth == 0:
                parts.append(text[start:i])
                start = i + 1
    parts.append(text[start:])
    return parts


class Evaluator:
    """Integer expression evaluator for the MACRO-10 subset used here."""

    def __init__(self, symbols, radix=10):
        self.symbols = symbols
        self.radix = radix
        self.text = ""
        self.pos = 0

    def eval(self, text):
        self.text = text
        self.pos = 0
        value = self._or()
        self._skip()
        if self.pos != len(self.text):
            raise ConvertError("unexpected %r in expression %r"
                               % (self.text[self.pos:], text))
        return value

    def _skip(self):
        while self.pos < len(self.text) and self.text[self.pos].isspace():
            self.pos += 1

    def _peek(self):
        self._skip()
        return self.text[self.pos] if self.pos < len(self.text) else ""

    def _or(self):
        value = self._and()
        while self._peek() == "!":
            self.pos += 1
            rhs = self._and()
            value = 1 if (value or rhs) else 0
        return value

    def _and(self):
        value = self._add()
        while self._peek() == "&":
            self.pos += 1
            value &= self._add()
        return value

    def _add(self):
        value = self._mul()
        while self._peek() in ("+", "-"):
            op = self.text[self.pos]
            self.pos += 1
            rhs = self._mul()
            value = value + rhs if op == "+" else value - rhs
        return value

    def _mul(self):
        value = self._unary()
        while self._peek() in ("*", "/"):
            op = self.text[self.pos]
            self.pos += 1
            rhs = self._unary()
            if op == "*":
                value *= rhs
            else:
                if rhs == 0:
                    raise ConvertError("division by zero")
                value //= rhs
        return value

    def _unary(self):
        ch = self._peek()
        if ch in ("+", "-"):
            self.pos += 1
            value = self._unary()
            return value if ch == "+" else -value
        return self._atom()

    def _atom(self):
        self._skip()
        if self.pos >= len(self.text):
            raise ConvertError("missing expression")
        ch = self.text[self.pos]
        if ch == "(":
            self.pos += 1
            value = self._or()
            self._skip()
            if self.pos >= len(self.text) or self.text[self.pos] != ")":
                raise ConvertError("missing ')'")
            self.pos += 1
            return value
        if ch == "<":
            body, end = find_group(self.text, self.pos)
            self.pos = end
            return Evaluator(self.symbols, self.radix).eval(body)
        if self.text[self.pos:self.pos + 2] in ("^O", "^D", "^B", "^X"):
            kind = self.text[self.pos + 1]
            self.pos += 2
            start = self.pos
            while self.pos < len(self.text) and self.text[self.pos].isalnum():
                self.pos += 1
            base = {"O": 8, "D": 10, "B": 2, "X": 16}[kind]
            return int(self.text[start:self.pos], base)
        if ch == "$":
            self.pos += 1
            start = self.pos
            while self.pos < len(self.text) and self.text[self.pos] in "0123456789abcdefABCDEF":
                self.pos += 1
            return int(self.text[start:self.pos], 16)
        if ch == '"':
            self.pos += 1
            if self.pos >= len(self.text):
                raise ConvertError("unterminated character literal")
            if self.text[self.pos] == '"':
                self.pos += 1
                return 0
            value = ord(self.text[self.pos])
            self.pos += 1
            if self.pos >= len(self.text) or self.text[self.pos] != '"':
                raise ConvertError("unterminated character literal")
            self.pos += 1
            return value
        if ch.isdigit():
            start = self.pos
            while self.pos < len(self.text) and self.text[self.pos].isdigit():
                self.pos += 1
            return int(self.text[start:self.pos], self.radix)
        match = re.match(r"[A-Za-z_.$][A-Za-z0-9_.$]*", self.text[self.pos:])
        if not match:
            raise ConvertError("unexpected %r" % ch)
        name = match.group(0)
        self.pos += len(name)
        if name == ".":
            name = "*"
        name = sym(name)
        if name not in self.symbols:
            raise UnknownSymbol("unknown symbol %r" % name)
        return self.symbols[name]


def degroup(text, parenthesize=True):
    """Turn ``<expr>`` grouping into ``(expr)`` or bare ``expr``."""
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == '"':
            end = text.find('"', i + 1)
            if end < 0:
                out.append(text[i:])
                break
            out.append(text[i:end + 1])
            i = end + 1
        elif ch == "<":
            body, end = find_group(text, i)
            inner = degroup(body, parenthesize)
            out.append("(" + inner + ")" if parenthesize else inner)
            i = end
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def char_literals_to_numbers(text, decimal_prefix=False):
    """Replace one-character double-quoted literals with decimal values.

    MACRO-10 character constants are ASCII regardless of the current radix.
    A bare decimal replacement is reinterpreted by ``rewrite_numbers`` as an
    octal literal inside ``RADIX 8`` regions, so profiles that need correct
    output pass ``decimal_prefix=True`` to emit ``^D`` and preserve the value.
    """
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == '"':
            end = text.find('"', i + 1)
            if end < 0:
                out.append(text[i:])
                break
            body = text[i + 1:end]
            if len(body) == 1:
                value = ord(body)
                out.append(("^D%d" % value) if decimal_prefix else str(value))
            elif body == "":
                out.append("0")
            else:
                out.append(text[i:end + 1])
            i = end + 1
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def rewrite_numbers(text, radix):
    """Convert MACRO-10 numeric literals to ca65 decimal/hex literals."""
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == '"':
            end = text.find('"', i + 1)
            if end < 0:
                out.append(text[i:])
                break
            out.append(text[i:end + 1])
            i = end + 1
            continue
        if ch == "^" and i + 1 < len(text) and text[i + 1] in "ODBX":
            kind = text[i + 1]
            j = i + 2
            while j < len(text) and text[j] in "0123456789abcdefABCDEF":
                j += 1
            base = {"O": 8, "D": 10, "B": 2, "X": 16}[kind]
            out.append(str(int(text[i + 2:j], base)))
            i = j
            continue
        if ch == "$":
            j = i + 1
            while j < len(text) and text[j] in "0123456789abcdefABCDEF":
                j += 1
            out.append(text[i:j])
            i = j
            continue
        if ch.isdigit() and (i == 0 or not (text[i - 1].isalnum()
                                             or text[i - 1] in "_$")):
            j = i
            while j < len(text) and text[j].isdigit():
                j += 1
            digits = text[i:j]
            try:
                value = int(digits, radix)
            except ValueError:
                # A literal that is not valid in the current radix is
                # decimal in this source (single digits and the math
                # package's decimal shift counts).
                value = int(digits, 10)
            out.append(str(value))
            i = j
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def uppercase_outside_strings(text):
    out = []
    quote = False
    for ch in text:
        if ch == '"':
            quote = not quote
            out.append(ch)
        elif quote:
            out.append(ch)
        else:
            out.append(ch.upper())
    return "".join(out)


def parse_quoted(text):
    """Return the contents of a leading double-quoted string and the rest."""
    text = text.strip()
    if not text.startswith('"'):
        raise ConvertError("expected a quoted string")
    end = text.find('"', 1)
    if end < 0:
        raise ConvertError("unterminated string")
    return text[1:end], text[end + 1:]


class Macro:
    def __init__(self, name, params, body, builtin=None):
        self.name = name
        self.params = params
        self.body = body
        self.builtin = builtin


class Converter:
    def __init__(self, realio=1, defines=None, zp_base=0x00, p1_base=0xFF,
                 platform="kim"):
        self.symbols = {}
        self.macros = {}
        self.output = []
        self.diagnostics = []
        self.realio = realio
        self.zp_base = zp_base
        self.p1_base = p1_base
        self.platform = platform
        self.overrides = dict(defines or {})
        self.unique = 0
        self.macro_depth = 0
        self.radix = 10
        self.labels = set()
        self.region = None
        self.pc = 0
        self.segment_started = set()

    def eval(self, text):
        return Evaluator(self.symbols, self.radix).eval(text)

    def warn(self, line, message):
        self.diagnostics.append((line, "warning", message))

    def error(self, line, message):
        self.diagnostics.append((line, "error", message))

    def emit(self, text, line):
        self.output.append(text.rstrip())

    def assign(self, name, op, rhs, line):
        name = sym(name)
        if name in self.overrides:
            value = self.overrides[name]
            self.symbols[name] = value
            self.emit("%s .set %d" % (name, value), line)
            return
        try:
            value = self.eval(rhs)
        except ConvertError:
            self.emit("%s = %s" % (name, degroup(rhs)), line)
            self.symbols.pop(name, None)
            return
        self.symbols[name] = value
        self.emit("%s .set %d" % (name, value), line)

    def apply_gizmo_source_overlays(self, text):
        """Add independently authored structured statements to the source.

        The upstream source is immutable on disk; these insertions are only
        applied to the generated Gizmo profile.
        """
        dispatch = "\tADR(SCRATH-1)\n"
        if text.count(dispatch) != 1:
            raise ConvertError("Gizmo overlay: STMDSP insertion point missing")
        text = text.replace(
            dispatch,
            dispatch
            + "\tADR(GZINC-1)\n\tADR(GZDEC-1)\n\tADR(SWAP-1)\n\tADR(ELSE-1)\n"
            + "\tADR(GZDO-1)\n\tADR(GZLOOP-1)\n",
            1)

        if_tok = '\tDCI"IF"\n'
        if text.count(if_tok) != 1:
            raise ConvertError("Gizmo overlay: IF token missing")
        text = text.replace(if_tok, if_tok + '\tIFTK=Q\n', 1)

        tokens = '\tDCI"NEW"\n\tSCRATK=Q\n'
        if text.count(tokens) != 1:
            raise ConvertError("Gizmo overlay: token insertion point missing")
        text = text.replace(
            tokens,
            '\tDCI"NEW"\n'
            '\tDCI"INC"\n'
            '\tDCI"DEC"\n'
            '\tDCI"SWAP"\n'
            '\tDCI"ELSE"\n'
            '\tELSETK=Q\n'
            '\tDCI"DO"\n'
            '\tDCI"LOOP"\n'
            '\tSCRATK=Q\n',
            1)

        false_path = "\tBNE\tDOCOND\t\t;TRUE !\nREM:"
        if text.count(false_path) != 1:
            raise ConvertError("Gizmo overlay: IF false path missing")
        text = text.replace(
            false_path,
            "\tBNE\tDOCOND\t\t;TRUE !\n"
            "\tJMP\tGZIFEL\t\t;FALSE: LOOK FOR ELSE.\n"
            "REM:",
            1)
        text = text.replace("\tBEQA\tADDON\t\t;WILL ALWAYS BRANCH.\n",
                            "\tJMP\tADDON\t\t;WILL ALWAYS BRANCH.\n", 1)
        text = text.replace("\tBNE\tSNERR2\n",
                            "\tBEQ\tGZON1\n\tJMP\tSNERR2\nGZON1:\n", 1)

        print_term = "PRINTC: BEQ\tPRTRTS\t\t;HERE AFTER SEEING TAB(X) OR , OR ;\n"
        if text.count(print_term) != 1:
            raise ConvertError("Gizmo overlay: PRINT terminator missing")
        text = text.replace(
            print_term,
            print_term
            + "\tCMPI\tELSETK\n"
            + "\tBNE\t*+5\n"
            + "\tJMP\tREM\n",
            1)

        morsts = 'MORSTS: CMPI\t":"\n\tBEQ\tGONE\t\t;IF A ":" CONTINUE STATEMENT\nSNERR1: JMP\tSNERR\t\t;NEITHER 0 OR ":" SO SYNTAX ERROR\n'
        if text.count(morsts) != 1:
            raise ConvertError("Gizmo overlay: MORSTS insertion point missing")
        text = text.replace(
            morsts,
            'MORSTS: CMPI\tELSETK\n'
            '\tBEQ\tGZNEWE\n'
            '\tCMPI\t":"\n'
            '\tBEQ\tGONE\t\t;IF A ":" CONTINUE STATEMENT\n'
            'SNERR1: JMP\tSNERR\t\t;NEITHER 0 OR ":" SO SYNTAX ERROR\n'
            'GZNEWE: JSR\tGZSKIP\n'
            '\tJMP\tNEWSTT\n',
            1)

        if_code = 'PAGE\nSUBTTL\t"IF ... THEN" CODE.\n'
        if text.count(if_code) != 1:
            raise ConvertError("Gizmo overlay: IF routine insertion missing")
        routines = "\n".join([
            "GZINC: JSR PTRGET",
            " JSR CHKNUM",
            " LDA INTFLG",
            " BNE GZIINT",
            " LDA VARPNT",
            " LDY VARPNT+1",
            " JSR MOVFM",
            " LDWDI FONE",
            " JSR FADD",
            " LDA VARPNT",
            " STA FORPNT",
            " LDA VARPNT+1",
            " STA FORPNT+1",
            " JSR MOVVF",
            " JMP GZIDON",
            "GZIINT: LDYI 1",
            " LDADY VARPNT",
            " CLC",
            " ADCI 1",
            " STADY VARPNT",
            " DEY",
            " LDADY VARPNT",
            " ADCI 0",
            " STADY VARPNT",
            "GZIDON: JSR CHRGOT",
            ' CMPI ":"',
            " BEQ GZIRTS",
            " CMPI 0",
            " BEQ *+5",
            " JMP SNERR",
            "GZIRTS: RTS",
            "",
            "GZDEC: JSR PTRGET",
            " JSR CHKNUM",
            " LDA INTFLG",
            " BNE GZDINT",
            " LDWDI FONE",
            " JSR MOVFM",
            " JSR NEGOP",
            " JSR MOV1F",
            " LDA VARPNT",
            " LDY VARPNT+1",
            " JSR MOVFM",
            " LDWDI TEMPF1",
            " JSR FADD",
            " LDA VARPNT",
            " STA FORPNT",
            " LDA VARPNT+1",
            " STA FORPNT+1",
            " JSR MOVVF",
            " JMP GZDDON",
            "GZDINT: LDYI 1",
            " LDADY VARPNT",
            " SEC",
            " SBCI 1",
            " STADY VARPNT",
            " DEY",
            " LDADY VARPNT",
            " SBCI 0",
            " STADY VARPNT",
            "GZDDON: JSR CHRGOT",
            ' CMPI ":"',
            " BEQ GZDRTS",
            " CMPI 0",
            " BEQ *+5",
            " JMP SNERR",
            "GZDRTS: RTS",
            "",
            "SWAP: JSR PTRGET",
            " JSR CHKNUM",
            " LDA VARPNT",
            " STA FORPNT",
            " LDA VARPNT+1",
            " STA FORPNT+1",
            " LDA INTFLG",
            " PHA",
            " JSR CHRGOT",
            " CMPI 44",
            " BEQ *+5",
            " JMP SNERR",
            " JSR CHRGET",
            " JSR PTRGET",
            " JSR CHKNUM",
            " PLA",
            " EOR INTFLG",
            " BNE GZSERR",
            " LDA INTFLG",
            " BNE SWAPI",
            " LDYI 4",
            " BNE SWAPL",
            "SWAPI: LDYI 1",
            "SWAPL: LDADY FORPNT",
            " PHA",
            " LDADY VARPNT",
            " STADY FORPNT",
            " PLA",
            " STADY VARPNT",
            " DEY",
            " BPL SWAPL",
            " JSR CHRGOT",
            ' CMPI ":"',
            " BEQ GZSRTS",
            " CMPI 0",
            " BEQ *+5",
            " JMP SNERR",
            "GZSRTS: RTS",
            "GZSERR: JMP CHKERR",
            "",
            "GZDO: LDA GZLPCT",
            " CMPI 16",
            " BCS GZDOER",
            " ASL A",
            " CLC",
            " ADC GZLPCT",
            " TAX",
            " LDA TXTPTR",
            " STA GZSTK,X",
            " LDA TXTPTR+1",
            " STA GZSTK+1,X",
            " INC GZLPCT",
            " JSR CHRGOT",
            ' CMPI ":"',
            " BEQ GZDORT",
            " CMPI 0",
            " BEQ GZDORT",
            " JMP SNERR",
            "GZDORT: RTS",
            "GZDOER: JMP OMERR",
            "",
            "GZLOOP: LDA GZLPCT",
            " BNE GZLPOK",
            " JMP GZLPER",
            "GZLPOK: DEC GZLPCT",
            " LDA GZLPCT",
            " ASL A",
            " CLC",
            " ADC GZLPCT",
            " TAX",
            " JSR CHRGOT",
            ' CMPI "W"',
            " BEQ GZLPWH",
            ' CMPI "U"',
            " BEQ GZLPUN",
            ' CMPI ":"',
            " BEQ GZLPRE",
            " CMPI 0",
            " BEQ GZLPRE",
            " JMP SNERR",
            "GZLPWH: JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR FRMEVL",
            " JSR CHKNUM",
            " LDA FACEXP",
            " BNE GZLPRE",
            " JMP GZLPDN",
            "GZLPUN: JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR CHRGET",
            " JSR FRMEVL",
            " JSR CHKNUM",
            " LDA FACEXP",
            " BEQ GZLPRE",
            " JMP GZLPDN",
            "GZLPRE: LDA GZLPCT",
            " ASL A",
            " CLC",
            " ADC GZLPCT",
            " TAX",
            " LDA GZSTK,X",
            " STA TXTPTR",
            " LDA GZSTK+1,X",
            " STA TXTPTR+1",
            " INC GZLPCT",
            " JMP NEWSTT",
            "GZLPDN: JSR CHRGOT",
            ' CMPI ":"',
            " BEQ GZLPRT",
            " CMPI 0",
            " BEQ GZLPRT",
            " JMP SNERR",
            "GZLPRT: RTS",
            "GZLPER: LDXI ERRNF",
            " JMP ERROR",
            "",
            "ELSE: JSR GZSKIP",
            " RTS",
            "",
            "GZSKIP: LDYI 0",
            "GZSKL1: LDADY TXTPTR",
            " BEQ GZSKL2",
            " INY",
            " BNE GZSKL1",
            "GZSKL2: TYA",
            " CLC",
            " ADC TXTPTR",
            " STA TXTPTR",
            " BCC GZSKL3",
            " INC TXTPTR+1",
            "GZSKL3: RTS",
            "",
            "GZIFEL:",
            " LDYI 0",
            " LDXI 0",
            "GZIFL1: LDADY TXTPTR",
            " BEQ GZIFL2",
            " CMPI IFTK",
            " BNE GZIFL5",
            " INX",
            " JMP GZIFL6",
            "GZIFL5: CMPI ELSETK",
            " BNE GZIFL6",
            " CPXI 0",
            " BEQ GZIFL3",
            " DEX",
            "GZIFL6: INY",
            " BNE GZIFL1",
            "GZIFL2: JMP REM",
            "GZIFL3: INY",
            " TYA",
            " CLC",
            " ADC TXTPTR",
            " STA TXTPTR",
            " BCC GZIFL4",
            " INC TXTPTR+1",
            "GZIFL4: JMP DOCOND",
            "",
        ])
        text = text.replace(if_code, if_code + routines, 1)
        return text

    def replace_gizmo_kim_io(self):
        """Replace the KIM cassette LOAD/SAVE block with a safe stub.

        The upstream REALIO=1 paths write KIM monitor zero page and jump to
        the KIM cassette entry points. Gizmo/OS has no compatible tape API,
        so both commands must fail explicitly without touching kernel state.
        """
        try:
            start = self.output.index("SAVE:")
        except ValueError:
            self.error(0, "Gizmo profile: SAVE: block not found")
            return
        end = None
        for index in range(start + 1, len(self.output)):
            if self.output[index] == "jmp FINI":
                end = index + 1
                break
        if end is None:
            self.error(0, "Gizmo profile: LOAD/SAVE block end not found")
            return
        self.output[start:end] = [
            "SAVE:",
            "LOAD:",
            "lda #<GZUNSUP",
            "ldy #>GZUNSUP",
            "jsr STROUT",
            "jmp READY",
            "GZUNSUP:",
            ".byte 63,85,78,83,85,80,80,79,82,84,69,68,0",
        ]

    def replace_gizmo_branding(self):
        """Rename the KIM startup banner without changing Microsoft credit."""
        old = ".byte 75, 73, 77, 32, 66, 65, 83, 73, 67, 32, 86, 49, 46, 49"
        new = ".byte 72, 79, 78, 69, 89, 32, 66, 65, 68, 71, 69, 82, 32, 66, 65, 83, 73, 67"
        for index, line in enumerate(self.output):
            if line == old:
                self.output[index] = new
                break
        else:
            self.error(0, "Gizmo profile: startup banner not found")
            return
        copyright_line = ".byte " + ", ".join(str(b) for b in b"COPYRIGHT 1978 MICROSOFT")
        license_line = ".byte " + ", ".join(str(b) for b in b"MICROSOFT BASIC ENGINE: MIT LICENSE")
        index = self.output.index(copyright_line)
        if self.output[index + 1:index + 4] != [".byte 13", ".byte 10", ".byte 0"]:
            self.error(0, "Gizmo profile: copyright banner terminator not found")
            return
        self.output[index + 3:index + 3] = [license_line, ".byte 13", ".byte 10"]

    def replace_gizmo_startup_questions(self):
        """Use the fixed platform memory and terminal defaults without prompting."""
        start = self.output.index("lda #<(((MEMORY)&255))")
        end = self.output.index("lda #<(((RAMLOC)&255))", start)
        self.output[start:end] = ["; Fixed platform RAM; no startup memory question."]
        start = self.output.index("TTYW:")
        end = self.output.index("ASKAGN:", start)
        self.output[start:end] = ["TTYW:", "jmp ASKAGN"]

    def convert(self, text):
        if self.platform in ("gizmo", "ldx"):
            text = self.apply_gizmo_source_overlays(text)
        lines = [(i + 1, raw) for i, raw in enumerate(text.splitlines())]
        if self.platform in ("gizmo", "ldx"):
            self.output.extend([
                '.segment "HBBENTRY"',
                'HBBENTRY_START = *',
                'GZ_ENTRY:',
                'tsx',
                'stx GZSP',
                'lda $0101,x',
                'sta GZRET',
                'lda $0102,x',
                'sta GZRET+1',
                'lda #0',
                'sta GZLPCT',
                'lda #0',
                'sta GZINI',
                'jmp INIT',
            ])
        self.process(lines)
        if self.platform in ("gizmo", "ldx"):
            self.replace_gizmo_kim_io()
            self.replace_gizmo_branding()
            self.replace_gizmo_startup_questions()
            self.output.extend([
                '.segment "HBBCODE"',
                'GZSP: .res 1',
                'GZRET: .res 2',
                'GZTMP: .res 3',
                'GZINI: .res 1',
                'GZPEND: .res 1',
                'GZLPCT: .res 1',
                'GZSTK: .res 48',
                'GZOUT:',
                'sta GZTMP',
                'stx GZTMP+1',
                'sty GZTMP+2',
                'lda GZTMP',
                'and #$7F',
                'tax',
                'lda #2',
                'brk',
                '.byte 0',
                'ldx GZTMP+1',
                'ldy GZTMP+2',
                'lda GZTMP',
                'rts',
                'GZGET:',
                'lda GZPEND',
                'beq GZGETI',
                'pha',
                'lda #0',
                'sta GZPEND',
                'pla',
                'rts',
                'GZGETI:',
                'lda GZINI',
                'beq GZGETR',
                'dec GZINI',
                'lda #13',
                'rts',
                'GZGETR:',
                'lda #3',
                'brk',
                '.byte 0',
                'cmp #3',
                'beq GZEXIT',
                'rts',
                'GZSCN:',
                'lda GZPEND',
                'bne GZSCND',
                'lda $FFE0',
                'and #$40',
                'beq GZSCND',
                'lda $FFE2',
                'cmp #3',
                'beq GZEXIT',
                'sta GZPEND',
                'GZSCND:',
                'clc',
                'rts',
                'GZEXIT:',
                'ldx GZSP',
                'lda GZRET',
                'sta $0101,x',
                'lda GZRET+1',
                'sta $0102,x',
                'txs',
                'lda #0',
                'rts',
                '.segment "HBBENTRY"',
                '.assert * - HBBENTRY_START <= $20, error, '
                '"HBBENTRY exceeds $2000-$201F"',
                '.segment "HBBCODE"',
                '.assert * - HBBCODE_START <= $27E0, error, '
                '"HBBCODE exceeds $2020-$47FF"',
                '.segment "HBBP1"',
                '.assert * - HBBP1_START <= $20, error, '
                '"HBBP1 exceeds $4100-$411F"',
                '.segment "HBBZP"',
                '.assert * - HBBZP_START <= $E0, error, '
                '"HBBZP exceeds $20-$FF"',
            ])
        if self.platform == "ldx":
            # Reuse the interpreter and language overlays; only the I/O adapter
            # differs. The monitor copies writable code and initialized ZP
            # into RAM before calling GZ_ENTRY.
            self.output[:0] = [
                '.import ldx_basic_putc, ldx_basic_getc, ldx_basic_exit',
                '.export GZ_ENTRY',
            ]
            start = self.output.index('GZOUT:')
            end = self.output.index('.segment "HBBENTRY"', start)
            self.output[start:end] = [
                'GZOUT:', 'jmp ldx_basic_putc',
                'GZGET:', 'lda GZINI', 'beq GZGETR', 'dec GZINI',
                'lda #13', 'rts',
                'GZGETR:', 'jsr ldx_basic_getc', 'cmp #3',
                'beq GZEXIT', 'rts',
                'GZSCN:', 'clc', 'rts',  # Half-duplex: polling unavailable.
                'GZEXIT:', 'jmp ldx_basic_exit',
            ]
        return "\n".join(self.output) + "\n"

    def process(self, lines):
        i = 0
        while i < len(lines):
            line_no, raw = lines[i]
            code = strip_comment(raw)
            stripped = code.strip()
            if not stripped:
                i += 1
                continue

            if not code[0].isspace():
                label_match = re.match(
                    r"([A-Za-z_$][A-Za-z0-9_$]*)(::|:!|:)\s*(.*)$", code)
                if label_match:
                    label = label_match.group(1)
                    if label == "$Z":
                        label = "Z_START"
                    label = sym(label)
                    self.labels.add(label)
                    if self.region in ("HBBZP", "HBBP1"):
                        self.symbols[label] = self.pc
                    self.emit("%s:" % label, line_no)
                    code = label_match.group(3)
                    stripped = code.strip()
                    if not stripped:
                        i += 1
                        continue
                else:
                    assign_match = re.match(
                        r"([A-Za-z_][A-Za-z0-9_]*)\s*(==|=)\s*(.*)$", code)
                    if assign_match:
                        self.assign(assign_match.group(1), assign_match.group(2),
                                    assign_match.group(3), line_no)
                        i += 1
                        continue

            match = re.match(r"([A-Za-z_.][A-Za-z0-9_.]*)", stripped)
            first = match.group(1).upper() if match else ""

            if first == "COMMENT":
                delim = stripped[len("COMMENT"):].strip()
                if not delim:
                    self.error(line_no, "COMMENT without a delimiter")
                    i += 1
                    continue
                delim = delim[0]
                i += 1
                while i < len(lines):
                    if lines[i][1].strip().startswith(delim):
                        i += 1
                        break
                    i += 1
                continue

            if first == "DEFINE":
                i = self.define_macro(lines, i, code, line_no)
                continue
            if first in CONDITIONALS:
                i = self.conditional(lines, i, code, line_no)
                continue
            if first == "REPEAT":
                i = self.repeat(lines, i, code, line_no)
                continue
            if first == "RADIX":
                try:
                    self.radix = int(stripped.split(None, 1)[1].strip(), 10)
                except (IndexError, ValueError):
                    self.error(line_no, "malformed RADIX")
                i += 1
                continue
            if first in DROP_DIRECTIVES:
                i += 1
                continue
            if first == "END":
                i += 1
                continue

            self.process_line(code, line_no)
            i += 1

    def define_macro(self, lines, index, code, line_no):
        text = code
        consumed = index
        while True:
            rest = text.lstrip()[len("DEFINE"):].lstrip()
            match = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\s*(?:\(([^)]*)\))?\s*,", rest)
            if not match:
                self.error(line_no, "malformed DEFINE")
                return index + 1
            name = match.group(1).upper()
            params = []
            if match.group(2):
                params = [p.strip().upper() for p in match.group(2).split(",")]
            body_start = text.find("<", text.find(match.group(0)) + len(match.group(0)) - 1)
            if body_start < 0:
                self.error(line_no, "DEFINE %s has no body" % name)
                return index + 1
            try:
                body, end = find_group(text, body_start)
                break
            except ConvertError:
                consumed += 1
                if consumed >= len(lines):
                    self.error(line_no, "unterminated DEFINE %s" % name)
                    return consumed
                text += "\n" + strip_comment(lines[consumed][1])
        if name == "DT":
            self.macros[name] = Macro(name, params, body, builtin="dt")
        else:
            self.macros[name] = Macro(name, params, body)
        return consumed + 1

    def conditional(self, lines, index, code, line_no):
        text = code
        consumed = index
        while True:
            match = re.match(r"([A-Za-z_.][A-Za-z0-9_.]*)", text.strip())
            directive = match.group(1).upper() if match else ""
            try:
                expr, body, end = self.split_conditional(text, directive)
                break
            except ConvertError:
                consumed += 1
                if consumed >= len(lines):
                    self.error(line_no, "unterminated %s block" % directive)
                    return consumed
                text += "\n" + strip_comment(lines[consumed][1])
        take = self.evaluate_condition(directive, expr, line_no)
        if isinstance(take, tuple):
            _, directive, expr = take
            comparison = {
                "IFE": "= 0", "IF": "= 0", "IFN": "<> 0",
                "IFLE": "<= 0", "IFG": "> 0", "IFGE": ">= 0", "IFL": "< 0",
            }.get(directive, "<> 0")
            self.emit(".if (%s) %s" % (self.normalize_expr(expr), comparison), line_no)
            self.process([(line_no, piece) for piece in body.splitlines()])
            self.emit(".endif", line_no)
        elif take:
            self.process([(line_no, piece) for piece in body.splitlines()])
        trailing = text[end:].strip()
        if trailing and trailing != ">":
            self.process([(line_no, trailing)])
        return consumed + 1

    @staticmethod
    def split_conditional(text, directive):
        stripped = text.strip()
        rest = stripped[len(directive):]
        depth = 0
        quote = False
        for i, ch in enumerate(rest):
            if ch == '"':
                quote = not quote
            elif not quote:
                if ch == "<":
                    depth += 1
                elif ch == ">":
                    depth -= 1
                elif ch == "," and depth == 0:
                    start = rest.find("<", i + 1)
                    if start < 0:
                        raise ConvertError("block has no '<'")
                    body, end = find_group(rest, start)
                    return (rest[:i].strip(), body,
                            end + len(stripped) - len(rest))
        raise ConvertError("block has no ','")

    def evaluate_condition(self, directive, expr, line_no):
        expr = expr.strip()
        if directive in ("IF1", "IF2"):
            return directive == "IF2"
        if directive in ("IFDEF", "IFNDEF"):
            name = sym(expr.strip("<> \t"))
            defined = (name in self.symbols or name in self.labels
                       or name in self.macros)
            return defined if directive == "IFDEF" else not defined
        if directive in ("IFB", "IFNB"):
            blank = expr.strip("<> \t") == ""
            return blank if directive == "IFB" else not blank
        if directive in ("IFIDN", "IFDIF"):
            groups = []
            pos = 0
            while pos < len(expr):
                if expr[pos] == "<":
                    body, pos = find_group(expr, pos)
                    groups.append(body)
                else:
                    pos += 1
            if len(groups) < 2:
                self.error(line_no, "%s needs two arguments" % directive)
                return False
            same = groups[0].strip() == groups[1].strip()
            return same if directive == "IFIDN" else not same
        try:
            value = self.eval(expr)
        except UnknownSymbol:
            return ("defer", directive, expr)
        except ConvertError as exc:
            self.error(line_no, "%s: %s" % (directive, exc))
            return False
        if directive in ("IFE", "IF"):
            return value == 0
        if directive == "IFN":
            return value != 0
        if directive == "IFLE":
            return value <= 0
        if directive == "IFG":
            return value > 0
        if directive == "IFGE":
            return value >= 0
        if directive == "IFL":
            return value < 0
        return False

    def repeat(self, lines, index, code, line_no):
        text = code
        consumed = index
        while True:
            try:
                rest = text.strip()[len("REPEAT"):]
                comma = rest.find(",")
                if comma < 0:
                    raise ConvertError("REPEAT needs a count")
                count = self.eval(rest[:comma])
                start = rest.find("<", comma)
                if start < 0:
                    raise ConvertError("REPEAT needs a block")
                body, end = find_group(rest, start)
                break
            except ConvertError as exc:
                consumed += 1
                if consumed >= len(lines):
                    self.error(line_no, "REPEAT: %s" % exc)
                    return consumed
                text += "\n" + strip_comment(lines[consumed][1])
        for _ in range(max(0, count)):
            self.process([(line_no, piece) for piece in body.splitlines()])
        return consumed + 1

    def process_line(self, code, line_no):
        label = None
        rest = code
        if code and not code[0].isspace():
            match = re.match(r"([A-Za-z_$][A-Za-z0-9_$]*)(::|:!|:)\s*", code)
            if match:
                label = match.group(1)
                rest = code[match.end():]
            else:
                match = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\s*(==|=)\s*(.*)$", code)
                if match:
                    self.assign(match.group(1), match.group(2), match.group(3), line_no)
                    return
        if label:
            if label == "$Z":
                label = "Z_START"
            self.emit("%s:" % label, line_no)
            if not rest.strip():
                return
        stripped = rest.strip()
        if not stripped:
            return

        match = re.match(r"(DCI|DCE|DC|DT)\s*\"", stripped)
        if match:
            self.emit_data_string(match.group(1).upper(),
                                  stripped[len(match.group(1)):], line_no)
            return

        parts = stripped.split(None, 1)
        op = parts[0].upper()
        operand = parts[1].strip() if len(parts) > 1 else ""

        match = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\s*(==|=)\s*(.*)$", stripped)
        if match and op not in MNEMONICS and op not in self.macros:
            self.assign(match.group(1), match.group(2), match.group(3), line_no)
            return

        if op == "ORG":
            try:
                address = self.eval(operand)
            except ConvertError as exc:
                self.error(line_no, "ORG: %s" % exc)
                return
            if address < 0xF0:
                name = "HBBZP"
                self.emit('.segment "HBBZP": zeropage', line_no)
                pc = self.zp_base + address
            elif address < 0x2000:
                name = "HBBP1"
                self.emit('.segment "HBBP1"', line_no)
                pc = self.p1_base + (address - 0xFF)
            else:
                name = "HBBCODE"
                self.emit('.segment "HBBCODE"', line_no)
                pc = address
            if self.platform in ("gizmo", "ldx") and name not in self.segment_started:
                self.segment_started.add(name)
                self.emit("%s_START = *" % name, line_no)
            self.region = name
            self.pc = pc
            return
        if op == "BLOCK":
            text = self.normalize_expr(operand)
            self.emit(".res %s" % text, line_no)
            try:
                self.pc += self.eval(text)
            except ConvertError:
                pass
            return
        if op == "ADR" or stripped.upper().startswith("ADR("):
            arg = operand if op == "ADR" else stripped[3:]
            values = split_top(self.normalize_expr(arg))
            self.emit(".word %s" % self.normalize_expr(arg), line_no)
            self.pc += 2 * len(values)
            return
        if op == "XWD":
            self.emit_xwd(operand, line_no)
            return
        if op == "EXP":
            self.emit(".byte %s" % self.normalize_expr(operand), line_no)
            self.pc += 1
            return
        if op in ("DB", "BYTE"):
            text = self.normalize_expr(operand)
            self.emit(".byte %s" % text, line_no)
            self.pc += len(split_top(text))
            return
        if op in ("DW", "WORD"):
            text = self.normalize_expr(operand)
            self.emit(".word %s" % text, line_no)
            self.pc += 2 * len(split_top(text))
            return
        if op in self.macros:
            self.invoke_macro(self.macros[op], operand, line_no)
            if (self.platform in ("gizmo", "ldx") and op == "STWD"
                    and self.normalize_expr(operand) == "LINNUM"):
                self.emit("; GizmoOS platform: fixed BASIC top, skip the KIM RAM scan",
                          line_no)
                for mnemonic, arg in (("LDA", "#0"), ("STA", "LINNUM"),
                                      ("LDA", "#127" if self.platform == "ldx" else "#255"), ("STA", "LINNUM+1")):
                    self.emit("%s %s" % (mnemonic.lower(), arg), line_no)
                    self.pc += 2
                self.emit("jmp USEDEC", line_no)
                self.pc += 3
            return
        if op in IMMEDIATE:
            text = self.normalize_expr(operand)
            self.emit("%s #<(%s)" % (IMMEDIATE[op], text), line_no)
            self.pc += 2
            return
        if op in INDIRECT_Y:
            text = self.normalize_expr(operand, parenthesize=False)
            self.emit("%s (%s),y" % (INDIRECT_Y[op], text), line_no)
            self.pc += 2
            return
        if op == "JMPD":
            self.emit("jmp (%s)" % self.normalize_expr(operand), line_no)
            self.pc += 3
            return
        if op in MNEMONICS:
            self.emit_instruction(op, operand, line_no)
            return

        try:
            value = self.eval(degroup(stripped))
        except UnknownSymbol:
            self.emit(".byte %s" % self.normalize_expr(stripped), line_no)
            self.pc += 1
            return
        except ConvertError:
            self.warn(line_no, "stray text skipped: %s" % stripped)
            return
        self.emit(".byte %d" % value, line_no)
        self.pc += 1

    def emit_xwd(self, operand, line_no):
        parts = split_top(operand)
        if len(parts) != 2:
            self.error(line_no, "XWD needs two operands")
            return
        try:
            tag = self.eval(parts[0])
            value = self.eval(degroup(parts[1]))
        except ConvertError as exc:
            self.error(line_no, "XWD: %s" % exc)
            return
        if tag != 0o1000:
            self.error(line_no, "unsupported XWD tag %o" % tag)
            return
        self.emit(".byte %d" % (value & 0xFF), line_no)
        self.pc += 1

    def emit_data_string(self, op, operand, line_no):
        try:
            value, rest = parse_quoted(operand)
        except ConvertError as exc:
            self.error(line_no, "%s: %s" % (op, exc))
            return
        if rest.strip() and not rest.strip().startswith(";"):
            self.error(line_no, "%s: trailing text %r" % (op, rest.strip()))
        if op == "DCI":
            self.assign("Q", "=", "Q+1", line_no)
        elif op == "DCE":
            self.assign("Q", "=", "Q+2", line_no)
        values = [ord(c) for c in value]
        if op in ("DC", "DCI", "DCE") and values:
            values[-1] |= 0x80
        self.emit(".byte " + ", ".join(str(v) for v in values), line_no)
        self.pc += len(values)

    def invoke_macro(self, macro, operand, line_no):
        if self.macro_depth > 40:
            self.error(line_no, "macro recursion too deep at %s" % macro.name)
            return
        operand = operand.strip()
        if macro.builtin == "dt":
            if operand.startswith('"'):
                self.emit_data_string("DT", operand, line_no)
            else:
                self.error(line_no, "DT needs a quoted string")
            return
        args = []
        if macro.params:
            if operand.startswith("("):
                depth = 0
                for i, ch in enumerate(operand):
                    if ch == "(":
                        depth += 1
                    elif ch == ")":
                        depth -= 1
                        if depth == 0:
                            args = split_top(operand[1:i])
                            operand = operand[i + 1:].strip()
                            break
            else:
                args = split_top(operand) if "," in operand else [operand]
        body = macro.body
        for name, arg in zip(macro.params, args):
            body = re.sub(r"<\s*%s\s*>" % re.escape(name), "<%s>" % arg, body)
            body = re.sub(r"\b%s\b" % re.escape(name), arg, body)
        labels = {}

        def replace_local(match):
            key = match.group(1)
            if key not in labels:
                self.unique += 1
                labels[key] = "ML%d" % self.unique
            return labels[key]

        body = re.sub(r"%([A-Za-z0-9_]+)", replace_local, body)
        self.macro_depth += 1
        try:
            self.process([(line_no, piece) for piece in body.splitlines()])
        finally:
            self.macro_depth -= 1

    def normalize_expr(self, text, parenthesize=True):
        text = degroup(text.strip(), parenthesize)
        text = char_literals_to_numbers(text,
                                       decimal_prefix=self.platform in ("gizmo", "ldx"))
        if text.endswith(","):
            text = text[:-1]
        text = re.sub(r"(?<![A-Za-z0-9_.$])\.(?![A-Za-z0-9_.$])", "*", text)
        text = rewrite_numbers(text, self.radix)
        text = uppercase_outside_strings(text)
        return re.sub(r"[A-Za-z_][A-Za-z0-9_$]*", lambda m: sym(m.group(0)), text)

    def emit_instruction(self, op, operand, line_no):
        if self.platform in ("gizmo", "ldx") and op in ("JSR", "JMP"):
            key = operand.strip().upper()
            if key == "OUTCH":
                operand = "GZOUT"
            elif key == "CZGETL":
                operand = "GZGET"
            elif key == "ISCNTC":
                operand = "GZSCN"
            else:
                try:
                    if self.eval(operand) == 0x1E5A:
                        operand = "GZGET"
                except ConvertError:
                    pass
        operand = self.normalize_expr(operand, parenthesize=False)
        match = re.match(r"(.*),\s*Y$", operand)
        if match and not match.group(1).strip().startswith("(") \
                and not match.group(1).strip().startswith("A:"):
            operand = "a:" + operand
        self.pc += self.instruction_size(op, operand)
        self.emit("%s %s" % (op.lower(), operand), line_no)

    def instruction_size(self, op, operand):
        text = operand.strip()
        if not text or text.upper() == "A":
            return 1
        if text.startswith("#"):
            return 2
        if text.startswith("("):
            return 3 if op == "JMP" else 2
        if op in ("JMP", "JSR"):
            return 3
        if op in ("BCC", "BCS", "BEQ", "BMI", "BNE", "BPL", "BVC", "BVS"):
            return 2
        base = text
        match = re.match(r"(.*),\s*[XY]$", text)
        if match:
            base = match.group(1).strip()
        elif text.endswith(".Y") or text.endswith(".X"):
            base = text
        if base.startswith("A:"):
            return 3
        try:
            value = self.eval(base)
            if 0 <= value <= 0xFF:
                return 2
        except ConvertError:
            pass
        return 3


def convert_text(text, realio=1, defines=None, zp_base=0x00, p1_base=0xFF,
                 platform="kim"):
    converter = Converter(realio=realio, defines=defines,
                          zp_base=zp_base, p1_base=p1_base,
                          platform=platform)
    output = converter.convert(text)
    return output, converter


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    default_src = os.path.join(os.path.dirname(__file__), "upstream", "m6502.asm")
    parser.add_argument("--source", default=default_src)
    parser.add_argument("--output", default="-")
    parser.add_argument("--realio", type=int, default=1,
                        help="REALIO platform configuration (default: 1, KIM)")
    parser.add_argument("--platform", choices=("kim", "gizmo", "ldx", "badge"), default="kim",
                        help="platform profile (default: kim)")
    parser.add_argument("--zp-base", type=lambda v: int(v, 0), default=None,
                        help="link address for HBBZP")
    parser.add_argument("--p1-base", type=lambda v: int(v, 0), default=None,
                        help="link address for HBBP1")
    parser.add_argument("--define", action="append", default=[],
                        metavar="NAME=VALUE", help="override a top-level symbol")
    parser.add_argument("--ca65", default=None, help="assemble the output with ca65")
    args = parser.parse_args(argv)
    if args.platform == "badge":  # Legacy converter flag, retained for compatibility.
        args.platform = "ldx"

    if args.platform in ("gizmo", "ldx"):
        zp_base = 0x20 if args.zp_base is None else args.zp_base
        p1_base = 0x4800 if args.p1_base is None else args.p1_base
        defaults = {"RAMLOC": 0x4820, "ROMLOC": 0x2020, "KIMROM": 0, "LNGERR": 1}
    else:
        zp_base = 0x00 if args.zp_base is None else args.zp_base
        p1_base = 0xFF if args.p1_base is None else args.p1_base
        defaults = {}
    defines = {"REALIO": args.realio}
    defines.update(defaults)
    for item in args.define:
        if "=" not in item:
            parser.error("--define expects NAME=VALUE")
        name, value = item.split("=", 1)
        defines[name.upper()] = int(value, 0)

    with open(args.source, encoding="latin-1") as handle:
        source = handle.read()
    output, converter = convert_text(source, realio=args.realio, defines=defines,
                                    zp_base=zp_base, p1_base=p1_base,
                                    platform=args.platform)

    if args.output == "-":
        sys.stdout.write(output)
    else:
        with open(args.output, "w", encoding="latin-1") as handle:
            handle.write(output)

    errors = [d for d in converter.diagnostics if d[1] == "error"]
    for line, level, message in converter.diagnostics:
        print("%s:%d: %s: %s" % (os.path.basename(args.source), line, level, message),
              file=sys.stderr)

    if args.ca65:
        obj = args.output + ".o"
        result = subprocess.run([args.ca65, "--cpu", "6502", "-o", obj, args.output],
                                capture_output=True, text=True)
        sys.stderr.write(result.stderr)
        if result.returncode != 0:
            return result.returncode
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
