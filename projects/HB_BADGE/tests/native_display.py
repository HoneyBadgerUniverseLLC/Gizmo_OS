# SPDX-License-Identifier: GPL-3.0-only
"""Verify multiplexed diagnostic ROM drives all seven digits via native CPU."""
from pathlib import Path
import sys
from hb_badge.console import BadgeMachine

machine=BadgeMachine(Path(sys.argv[1]).read_bytes(),Path(sys.argv[2]).resolve())
assert machine.advance(20000)==b""
expected=(0x7b,0x7a,0x3f,0x5d,0,0x7b,0x7a)
lights=machine.bus.lights(machine.state.cycles)
actual=tuple(sum(int(v)<<i for i,v in enumerate(bank)) for bank in lights[1:])
assert actual==expected,(actual,expected)
assert not any(lights[0])
assert machine.bus.tx==1 and machine.collector.errors==0
print("PASS: native 65C02 display diagnostic multiplexed 6502 65, idle TX")
