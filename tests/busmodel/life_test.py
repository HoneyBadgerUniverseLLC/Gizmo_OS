"""Life acceleration protocol: capability handshake, reference agreement,
malformed requests, timeout and stale-result handling.

The worker is the real firmware/common/coproc.c compiled as a shared library
and driven through the same 65C02 mailbox the shell uses, so this exercises
the shipped C rather than a Python re-implementation. The reference below is
an independent cell-per-byte model.
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from storage_model import StorageModel, make_volume
from coproc_model import CoprocModel

CP_SUBMIT, CP_FETCH = 0x20, 0x21
CP_WAIT, CP_TIMEOUT, CP_OCCUPIED, CP_EMPTY = 13, 14, 15, 16
CP_LIFESTEP, CP_LIFE_CAPS = 9, 10
LIFE_VERSION = 1
FLAG_WRAP = 0x01
RULE_CONWAY, RULE_HIGHLIFE = 0, 1
SRC, DST = 0x0000, 0x0200


def pack(cells, w, h, stride):
    plane = bytearray(stride * h)
    for (x, y) in cells:
        if 0 <= x < w and 0 <= y < h:
            plane[y * stride + (x >> 3)] |= 1 << (x & 7)
    return plane


def unpack(plane, w, h, stride):
    return {(x, y) for y in range(h) for x in range(w)
            if (plane[y * stride + (x >> 3)] >> (x & 7)) & 1}


def reference(cells, w, h, wrap, rule):
    def live(x, y):
        if wrap:
            x %= w
            y %= h
        elif not (0 <= x < w and 0 <= y < h):
            return 0
        return (x, y) in cells
    birth = {3} if rule == RULE_CONWAY else {3, 6}
    out = set()
    for y in range(h):
        for x in range(w):
            n = sum(live(x + dx, y + dy)
                    for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                    if dx or dy)
            if (live(x, y) and n in (2, 3)) or (not live(x, y) and n in birth):
                out.add((x, y))
    return out


def life_args(w, h, wrap, rule, stride, src=SRC, dst=DST):
    return (bytes([LIFE_VERSION, w, h, FLAG_WRAP if wrap else 0, rule,
                   src & 255, src >> 8, dst & 255, dst >> 8,
                   stride & 255, stride >> 8]))


def fnv(plane, w, h, stride):
    hsh = 2166136261
    row = (w + 7) // 8
    for y in range(h):
        for i in range(row):
            hsh = ((hsh ^ plane[y * stride + i]) * 16777619) & 0xFFFFFFFF
    return hsh


def submit(m, op, args):
    ram = bytearray(0x10000)
    ram[0xF000] = op
    ram[0xF001] = len(args)
    ram[0xF002:0xF002 + len(args)] = args
    return m.execute(ram, CP_SUBMIT)


def fetch(m):
    ram = bytearray(0x10000)
    return m.execute(ram, CP_FETCH), ram


def run(m, op, args):
    """Submit one job and collect its result the way the 65C02 does."""
    status = submit(m, op, args)
    assert status in (0, CP_OCCUPIED), status
    for _ in range(4):
        status, ram = fetch(m)
        if status == CP_WAIT:
            continue
        return status, ram
    raise AssertionError("job never completed")


def result_bytes(ram):
    """Response is length, id LE16, op, worker status, then the payload."""
    length = ram[0xF100]
    assert length >= 4
    return ram[0xF104], bytes(ram[0xF105:0xF105 + length - 4])


def step(m, cells, w, h, wrap, rule, stride=None):
    stride = stride or (w + 7) // 8
    src = pack(cells, w, h, stride)
    for off in range(0, len(src), 57):
        chunk = src[off:off + 57]
        status, ram = run(m, 7, bytes([SRC + off & 255, (SRC + off) >> 8]) + chunk)
        assert status == 0 and result_bytes(ram) == (0, bytes([len(chunk)]))
    status, ram = run(m, CP_LIFESTEP, life_args(w, h, wrap, rule, stride))
    assert status == 0, status
    wstatus, data = result_bytes(ram)
    assert wstatus == 0 and len(data) == 12, (wstatus, len(data))
    got = bytearray(stride * h)
    for off in range(0, len(got), 32):
        n = min(32, len(got) - off)
        status, r2 = run(m, 8, bytes([DST + off & 255, (DST + off) >> 8, n]))
        assert status == 0, status
        wstatus, payload = result_bytes(r2)
        assert wstatus == 0 and len(payload) == n, (wstatus, len(payload), n)
        got[off:off + n] = payload
    return (unpack(got, w, h, stride),
            int.from_bytes(data[0:4], "little"),
            int.from_bytes(data[4:8], "little"),
            int.from_bytes(data[8:12], "little"))


def main():
    m = CoprocModel(StorageModel(make_volume()))
    try:
        # Capability handshake.
        st, ram = run(m, CP_LIFE_CAPS, b"")
        assert st == 0, st
        wstatus, caps = result_bytes(ram)
        assert wstatus == 0 and len(caps) == 9
        assert caps[0] == LIFE_VERSION and caps[1] == 128 and caps[2] == 128
        assert int.from_bytes(caps[3:7], "little") == 65536
        assert caps[7] & 0x07 == 0x07 and caps[8] == 0x03
        print("PASS life capability handshake")

        rng = random.Random(20261205)
        patterns = {
            "glider": (12, 12, False, RULE_CONWAY, 4,
                       {(1, 0), (2, 1), (0, 2), (1, 2), (2, 2)}),
            "blinker": (10, 10, False, RULE_CONWAY, 2,
                        {(4, 5), (5, 5), (6, 5)}),
            "block": (10, 10, False, RULE_CONWAY, 1,
                      {(4, 4), (5, 4), (4, 5), (5, 5)}),
            "lwss": (20, 20, False, RULE_CONWAY, 4,
                     {(7, 8), (10, 8), (6, 9), (6, 10), (10, 10),
                      (6, 11), (7, 11), (8, 11), (9, 11)}),
            "corner-wrap": (9, 9, True, RULE_CONWAY, 5,
                            {(1, 0), (2, 1), (0, 2), (1, 2), (2, 2)}),
            "highlife": (18, 14, False, RULE_HIGHLIFE, 4,
                         {(3, 3), (4, 3), (5, 3), (3, 4), (5, 4), (3, 5)}),
            "highlife-wrap": (18, 14, True, RULE_HIGHLIFE, 4,
                              {(0, 0), (1, 0), (2, 0), (0, 1), (2, 1), (0, 2)}),
        }
        for name, (w, h, wrap, rule, gens, cells) in patterns.items():
            latest = cells
            for g in range(gens):
                expected = reference(latest, w, h, wrap, rule)
                got, pop, changed, digest = step(m, latest, w, h, wrap, rule)
                assert got == expected, (name, g, sorted(got ^ expected)[:8])
                assert pop == len(expected), (name, pop, len(expected))
                latest = expected
                stride = (w + 7) // 8
                assert digest == fnv(pack(latest, w, h, stride), w, h, stride)
            print("PASS life pattern", name, "gen", gens, "pop", len(latest))

        # Dense pseudo-random grids, both rules and both boundaries.
        for rule in (RULE_CONWAY, RULE_HIGHLIFE):
            for wrap in (False, True):
                w, h = 40, 30
                before = {(x, y) for y in range(h) for x in range(w)
                          if rng.randrange(100) < 42}
                expected = reference(before, w, h, wrap, rule)
                got, pop, changed, _ = step(m, before, w, h, wrap, rule)
                assert got == expected
                assert pop == len(expected) == len(got)
                live_changed = len(before ^ expected)
                assert changed == live_changed, (changed, live_changed)
                print("PASS life dense", "high" if rule else "conway",
                      "wrap" if wrap else "fixed", "pop", pop)

        # A stride wider than the packed row is honoured and margins cleared.
        w, h, stride = 9, 9, 3
        before = {(x, 4) for x in range(9)}
        expected = reference(before, w, h, False, RULE_CONWAY)
        got, pop, _, digest = step(m, before, w, h, False, RULE_CONWAY, stride)
        assert got == expected and pop == len(expected)
        plane = pack(expected, w, h, stride)
        assert digest == fnv(plane, w, h, stride)
        print("PASS life padded stride", stride)

        # Malformed jobs: the worker must refuse and leave the arena alone.
        bad = [
            life_args(36, 22, False, 0, 4),          # stride below row width
            life_args(1, 22, False, 0, 5),           # width below two
            life_args(36, 129, False, 0, 5),         # height above maximum
            life_args(36, 22, False, 9, 5),          # unknown rule
            bytes([2]) + life_args(36, 22, False, 0, 5)[1:],   # bad version
            life_args(36, 22, False, 0, 5)[:5] + bytes([0, 0, 0, 0x02, 0x00, 5, 0]),
            life_args(36, 22, False, 0, 5)[:3] + bytes([0x80]) + life_args(36, 22, False, 0, 5)[4:],
        ]
        for args in bad:
            st, ram = run(m, CP_LIFESTEP, args)
            assert st == 0, st
            status, data = result_bytes(ram)
            assert status == 1 and data == b"", (args, status, data)
        print("PASS life malformed jobs refused")

        # Legacy worker: the capability probe answers unknown and no Life
        # result is ever produced, so a client must keep its own engine.
        m.legacy = True
        st, ram = run(m, CP_LIFE_CAPS, b"")
        assert st == 0 and result_bytes(ram)[0] == 2
        st, ram = run(m, CP_LIFESTEP, life_args(36, 22, False, 0, 5))
        assert st == 0 and result_bytes(ram)[0] == 2
        m.legacy = False
        print("PASS life legacy worker reports unknown")

        # A job that never completes must expire rather than wedge the client.
        m.fail = True
        assert submit(m, CP_LIFESTEP, life_args(36, 22, False, 0, 5)) == 0
        assert fetch(m)[0] == CP_WAIT
        assert fetch(m)[0] == CP_TIMEOUT
        assert fetch(m)[0] == CP_EMPTY
        m.fail = False
        # And the mailbox accepts new work immediately afterwards.
        got, pop, _, _ = step(m, {(5, 5)}, 12, 12, False, RULE_CONWAY)
        assert got == set()
        print("PASS life timeout recovers")
    finally:
        m.close()


if __name__ == "__main__":
    main()
