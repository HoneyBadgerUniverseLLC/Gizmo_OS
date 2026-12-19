# SPDX-License-Identifier: GPL-3.0-only
"""Offline 8N1 decoder for cycle-stamped TX transitions, 2 MHz / 9600 baud."""
from bisect import bisect_right

def decode_tx(edges, end_cycle, clock=2_000_000, baud=9600):
    edges = list(edges)
    times = [t for t, _ in edges]
    levels = [v for _, v in edges]
    bit = clock / baud
    data = bytearray()
    cursor = 0
    gap = 0
    def at(t):
        i = bisect_right(times, t) - 1
        return levels[i] if i >= 0 else 0
    for i, (t, level) in enumerate(edges):
        if i == 0 or level != 0 or levels[i-1] != 1 or t < cursor:
            continue
        if end_cycle < t + 9.5 * bit:
            break
        if at(t + 0.5 * bit) or not at(t + 9.5 * bit):
            gap += 1
            continue
        value = sum(at(t + (1.5 + n) * bit) << n for n in range(8))
        data.append(value)
        cursor = t + 9.6 * bit
    return bytes(data), gap
