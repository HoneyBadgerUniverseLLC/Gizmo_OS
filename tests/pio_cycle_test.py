"""Check the RIA PIO cycle filters, not electrical timing or pin ownership."""

from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


def programs(path):
    result = {}
    for line in path.read_text().splitlines():
        line = line.split(";", 1)[0].strip()
        if line.startswith(".program "):
            result[line.split()[1]] = current = []
        elif line and not line.startswith("."):
            current.append(line)
    return result


def capture(program, high_pins, low_pins):
    """Run one nominal cycle up to the first push or next high phase.

    Only the cycle-gate instructions are modeled. No timing/FIFO behavior,
    data-pin direction or PIO-to-CPU response latency is simulated.
    """
    labels = {}
    instructions = []
    for line in program:
        if line.endswith(":"):
            labels[line[:-1]] = len(instructions)
        else:
            instructions.append(line)

    pc = osr = isr = x = y = 0
    pins = high_pins
    for _ in range(len(instructions)):
        if pc == len(instructions):
            return None
        insn = instructions[pc]
        pc += 1
        if insn.startswith("set y, "):
            y = int(insn.removeprefix("set y, "))
        elif insn == "wait 1 gpio 21":
            pins = high_pins
        elif insn == "wait 0 gpio 21":
            pins = low_pins
        elif insn == "mov osr, pins":
            osr = pins
        elif insn.startswith("out "):
            destination, width = insn.removeprefix("out ").split(", ")
            width = int(width)
            value = osr & ((1 << width) - 1)
            osr >>= width
            if destination == "x":
                x = value
            elif destination == "isr":
                isr = value
            elif destination != "null":
                raise AssertionError(insn)
        elif insn.startswith("jmp x!=y, "):
            if x != y:
                pc = labels[insn.removeprefix("jmp x!=y, ")]
        elif insn == "in pins, 32":
            isr = pins
        elif insn == "push":
            return isr
        else:
            raise AssertionError(insn)
    return None


class CycleTests(unittest.TestCase):
    pio = programs(ROOT / "firmware/ria/bus.pio")

    def test_write_gate_captures_exactly_selected_writes(self):
        for cs in (0, 1):
            for rwb in (0, 1):
                high = (1 << 21) | (rwb << 7) | (cs << 6) | (31 << 16)
                low = (high & ~(1 << 21)) | (0xA5 << 8)
                with self.subTest(cs=cs, rwb=rwb):
                    self.assertEqual(
                        capture(self.pio["ria_write_capture"], high, low),
                        low if (cs, rwb) == (1, 0) else None,
                    )

    def test_read_gate_captures_all_selected_registers_only(self):
        for cs in (0, 1):
            for rwb in (0, 1):
                for reg in range(32):
                    high = (1 << 21) | (reg << 16) | (rwb << 7) | (cs << 6)
                    with self.subTest(cs=cs, rwb=rwb, reg=reg):
                        self.assertEqual(
                            capture(self.pio["ria_read_serve"], high, 0),
                            reg if (cs, rwb) == (1, 1) else None,
                        )

    def test_pio0_instruction_budget(self):
        clock = programs(ROOT / "firmware/ria/phi2.pio")
        instructions = sum(
            not line.endswith(":")
            for program in (*self.pio.values(), *clock.values())
            for line in program
        )
        self.assertLessEqual(instructions, 32)


if __name__ == "__main__":
    unittest.main()
