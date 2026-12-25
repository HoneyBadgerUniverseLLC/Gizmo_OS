# SPDX-License-Identifier: GPL-3.0-only
"""Run actual 65C02 HB BASIC through the monitor's IRQ UART."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
from hb_badge.serial import encode_rx, decode_tx

rom = Path(sys.argv[1]).read_bytes()
lib = Path(sys.argv[2]).resolve()

def run(ram_size, commands, boot_wait=3000000):
    bus = BadgeBus(rom, ram_size)
    events = encode_rx(b"B", 100000)
    t = boot_wait
    for command in commands:
        for key in command:
            events += encode_rx(bytes([key]), t)
            t += 9000
        t += 500000
    bus.load_rx_schedule(events)
    cpu = NativeCPU(lib, bus)
    visited_basic = False
    while cpu.state.cycles < t + 300000:
        if 0x2000 <= cpu.state.pc < 0x4800:
            visited_basic = True
        cpu.step()
    actual, errors = decode_tx(bus.tx_edges, cpu.state.cycles)
    assert errors == 0
    return actual, visited_basic

for size in (2048, 16384):
    output, executed = run(size, [b"?"], boot_wait=200000)
    assert not executed
    assert output == (b"HB_BADGE\r\nBASIC needs 32 KiB RAM\r\n"
                      b"T: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help\r\n"), output
print("PASS: BASIC refuses 2/16 KiB RAM and monitor remains usable")

commands = [
    b"PRINT 1+1\r", b"PRINT 2^8\r",
    b"10 S=0\r", b"20 FOR I=1 TO 5\r", b"30 S=S+I\r", b"40 NEXT I\r",
    b'50 PRINT "SUM=";S\r', b"60 END\r", b"RUN\r",
    b'PRINT LEFT$("BADGER",3)\r', b"PRINT 1/0\r", b"PRINT 7*6\r",
    b'DIM A(3)\r', b'A(2)=23\r', b'PRINT A(2)\r',
    b'IF 1=1 THEN PRINT "YES" ELSE PRINT "NO"\r',
    b'X=3\r', b'INC X\r', b'PRINT X\r',
    b"SAVE\r", b"LOAD\r",
    b"\x03", b"?", b"T", b"Q", b"P", b"T:SAME SESSION\r",
    b"E:\r", b"/RUN\r", b"/QUIT\r", b"?"
]
output, executed = run(32768, commands)
assert executed, "CPU never entered BASIC's RAM code"
assert b"HONEY BADGER BASIC\r\nCOPYRIGHT 1978 MICROSOFT\r\nMICROSOFT BASIC ENGINE: MIT LICENSE\r\n" in output, output
assert b"MEMORY SIZE?" not in output and b"TERMINAL WIDTH?" not in output, output
assert b"14047 BYTES FREE" in output, output
for expected in (b"\r\n 2 \r\n", b"\r\n 256 \r\n", b"SUM= 15 ",
                 b"\r\nBAD\r\n", b"DIVISION BY ZERO", b"\r\n 42 \r\n",
                 b"\r\n 23 \r\n", b"\r\nYES\r\n", b"\r\n 4 \r\n"):
    assert expected in output, (expected, output)
assert b"HB_BADGE\r\nT: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help\r\nTesseraGrid" in output, output
assert output.count(b"?UNSUPPORTED") == 2, output
assert b"PILOT> /RUN\r\nSAME SESSION\r\n[END]\r\n" in output, output
assert output.endswith(b"T: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help\r\n"), output
print("PASS: native HB BASIC arithmetic, stored FOR/NEXT program, strings, arrays, IF/ELSE, INC, unsupported I/O, error recovery and same-session TesseraGrid/PILOT")
