# SPDX-License-Identifier: GPL-3.0-only
"""End-to-end native monitor/app test, with independent cellular oracle."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
from hb_badge.serial import encode_rx,decode_tx

rom=Path(sys.argv[1]).read_bytes()
lib=Path(sys.argv[2]).resolve()
bus=BadgeBus(rom,2048)
commands=b"T8C8D8F8E012902918Q?"
events=[]
for i,c in enumerate(commands):
    events+=encode_rx(bytes([c]),100000+300001*i)
bus.load_rx_schedule(events)
cpu=NativeCPU(lib,bus)
until=100000+300001*len(commands)
while cpu.state.cycles < until:
    cpu.step()
actual,errors=decode_tx(bus.tx_edges,cpu.state.cycles)

def generation(board, highlife):
    result=set()
    for r in range(8):
        for c in range(8):
            k=sum(((r+dr)%8)*8+(c+dc)%8 in board
                  for dr in (-1,0,1) for dc in (-1,0,1) if (dr,dc)!=(0,0))
            index=r*8+c
            if k==3 or (k==2 and index in board) or (highlife and k==6 and index not in board):
                result.add(index)
    return result

def screen(board, gen, rule, row=0):
    text=f"\r\n{gen:02X} {rule|row:02X}\r\n"
    for r in range(8):
        text+="".join("#" if r*8+c in board else "." for c in range(8))+"\r\n"
    return text.encode()

board={10,19,25,26,27}
expected=b"HB_BADGE\r\nTesseraGrid"+screen(board,0,0)
board=generation(board,False)
expected+=screen(board,1,0)
board={26,27,28}
expected+=screen(board,0,0)
board=generation(board,False)
expected+=screen(board,1,0)
board={27,28,35,36}
expected+=screen(board,0,0)
board=generation(board,False)
expected+=screen(board,1,0)
expected+=screen(board,1,128)
board=generation(board,True)
expected+=screen(board,2,128)
# Build six live neighbors of the center via the actual serial editor.
board=set()
expected+=screen(board,0,128)
row=0
for key in b"01290291":
    if key==ord("9"):
        row=(row+1)%8
    else:
        board.symmetric_difference_update({row*8+key-48})
    expected+=screen(board,0,128,row)
assert 9 not in board and len(board)==6
board=generation(board,True)
assert 9 in board
expected+=screen(board,1,128,row)
expected+=b"T: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help\r\n"
assert errors==0
assert actual==expected,(len(actual),len(expected),actual[:200],actual[-200:])
print("PASS: native monitor launched MIT TesseraGrid; 18 exact terminal screens, 5 oracle generations including a B6-only birth, return to monitor")
