# SPDX-License-Identifier: GPL-3.0-only
"""Native ROM PILOT editor/runtime via actual serial IRQ input and TX output."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
from hb_badge.serial import encode_rx,decode_tx

rom=Path(sys.argv[1]).read_bytes()
lib=Path(sys.argv[2]).resolve()

def run(ram_size, lines):
    bus=BadgeBus(rom,ram_size)
    events=encode_rx(b"P",100000)
    t=400000
    for line in lines:
        for key in line:
            events+=encode_rx(bytes([key]),t)
            t+=8000
        t+=180000
    bus.load_rx_schedule(events)
    cpu=NativeCPU(lib,bus)
    while cpu.state.cycles < t+200000:
        cpu.step()
    actual,errors=decode_tx(bus.tx_edges,cpu.state.cycles)
    assert errors==0
    return actual

small=run(2048,[b"?"])
assert small==b"HB_BADGE\r\nPILOT needs 16 or 32 KiB RAM\r\nT: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help\r\n",small
print("PASS: PILOT rejects mirrored 2 KiB RAM and returns to monitor")
lines=[b"T:HELLO\r",b"C:A=9+1\r",b"T:VALUE #A\r",b"A:\r",b"M:YES\r",
       b"Y:T:CORRECT\r",b"N:T:WRONG\r",b"E:\r",b"/RUN\r",b"YES\r",b"/QUIT\r",b"?"]
output=run(16384,lines)
assert b"Honey Badger PILOT / HB_BADGE 1.0" in output
assert b"PILOT> /RUN\r\nHELLO\r\nVALUE 10\r\n? YES\r\nCORRECT\r\n[END]\r\nPILOT> /QUIT\r\nT: TesseraGrid" in output,output
print("PASS: native PILOT editor, T/C/A/M/Y/N/E, valid BCD arithmetic and return to monitor")

# Native subroutine, jump, multiplication, division, subtraction.
program=[b"C:A=9*7\r",b"C:B=A/9\r",b"C:C=B-2\r",b"T:RESULT #A #B #C\r",
         b"U:S\r",b"T:AFTER\r",b"J:E\r",b"%S:T:SUB\r",b"R:\r",b"%E:E:\r",
         b"/RUN\r",b"/QUIT\r",b"?"]
output=run(32768,program)
assert b"PILOT> /RUN\r\nRESULT 63 07 05\r\nSUB\r\nAFTER\r\n[END]\r\nPILOT> /QUIT\r\nT: TesseraGrid" in output,output
print("PASS: native PILOT 32 KiB arithmetic, U/R subroutine and J jump")
