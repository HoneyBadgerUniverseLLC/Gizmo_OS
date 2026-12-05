"""Instruction-level model of the actual paced_burst.pio source.

Checks the clock/FIFO protocol, burst limit, stopping on the first RIA
access, data drive/hold and callback order. Does not model analog timing,
GPIO synchronizers or silicon. The actual program is built by pioasm.
"""
import re
from pathlib import Path

source = Path(__file__).resolve().parents[1] / "firmware/ria/paced_burst.pio"
code, labels = [], {}
for line in source.read_text().splitlines():
    line = line.split(";")[0].strip()
    if not line or line.startswith("."):
        continue
    if line.endswith(":"):
        labels[line[:-1]] = len(code)
        continue
    m = re.fullmatch(r"(.+?)\s+side ([01])(?:\s+\[(\d+)\])?", line)
    assert m, line
    code.append((m[1].strip(), int(m[2]), int(m[3] or 0)+1))

def run(count, selected=None, read=False, reg=0, byte=0xA5):
    assert 1 <= count <= 32
    tx = [count-1]
    rx, events = [], []
    pc = x = osr = isr = tick = rises = falls = 0
    high = drive = False
    rise_at = fall_at = 0
    pins = 0
    for _ in range(1000):
        op, phase, duration = code[pc]
        if bool(phase) != high:
            high = bool(phase)
            if high:
                assert not drive and tick-fall_at >= 8
                rises += 1
                rise_at = tick
                pins = ((1<<6) | (int(read)<<7) | (reg<<16)) if rises == selected else 0
            else:
                assert tick-rise_at >= 8
                falls += 1
                fall_at = tick
        next_pc = (pc+1) % len(code)
        if op == "pull block":
            if not tx:
                assert not high and not drive and pc == 0
                break
            osr = tx.pop(0)
        elif op == "out x, 32":
            x = osr
        elif op == "nop":
            pass
        elif op == "jmp pin selected":
            if pins & 64:
                next_pc = labels["selected"]
        elif op == "jmp x-- cycle":
            if x:
                next_pc = labels["cycle"]
            x = (x-1)&0xFFFFFFFF
        elif op == "jmp finish":
            next_pc = labels["finish"]
        elif op == "mov isr, null":
            isr = 0
        elif op == "mov isr, pins":
            assert high
            isr = pins | ((byte if rx else 0)<<8)
        elif op == "push block":
            rx.append(isr)
            if len(rx) == 1 and isr:
                assert high and isr & 64 and rises == selected
                assert (isr>>16)&31 == reg and bool(isr&128)==read
                if read:
                    events.append("read")
                    drive = True
                tx.append(0)
            elif len(rx) == 2:
                assert not high and tick-fall_at >= 8
                if read:
                    assert drive
                    drive = False
                else:
                    assert not drive and (isr>>8)&255 == byte
                    events.append("write")
            else:
                assert not high and isr == 0 and len(rx)==1
        else:
            raise AssertionError(op)
        tick += duration
        pc = next_pc
    else:
        raise AssertionError("burst did not return to idle")
    assert rises == falls == (selected if selected is not None else count)
    assert len(rx) == (2 if selected is not None else 1)
    assert events == ([] if selected is None else ["read" if read else "write"])
    return tick

cases = 0
for count in range(1,33):
    run(count)
    cases += 1
    for pos in range(1,count+1):
        for read in (False, True):
            for reg in range(32):
                run(count, pos, read, reg)
                cases += 1
print(f"PASS {cases} PIO burst cases: bounded clock, first selected cycle, data hold and idle")
print("32 SRAM cycles:", run(32), "PIO ticks including FIFO framing")

# Compare the identical digital sequence at the two profile rates.
# Eight ticks minimum per settling/hold interval; only profile 2 halves
# the nominal duration. Hardware synchronizer and electrical delays are
# deliberately not represented by this model.
for hz in (8000000, 16000000):
    ticks = run(32)
    minimum_ns = 8 * 1000000000 // hz
    assert minimum_ns >= 500
    print(f"SM {hz//1000000} MHz: {minimum_ns} ns nominal minimum wait; "
          f"32-cycle SRAM burst {ticks/hz*1e6:.3f} us; "
          f"{32*hz/ticks/1000:.1f} kcycles/s modeled, excluding host stalls")
