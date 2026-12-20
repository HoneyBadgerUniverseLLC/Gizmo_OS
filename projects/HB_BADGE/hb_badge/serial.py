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

def encode_rx(data, start_cycle=0, clock=2_000_000, baud=9600):
    """Return integer cycle/level events for complete consecutive 8N1 frames.

    Each bit boundary is stamped from its absolute index, avoiding
    cumulative rounding drift. The line is idle high outside the frames.
    """
    if not all(isinstance(v, int) for v in (start_cycle, clock, baud)):
        raise TypeError("timing parameters must be integers")
    if start_cycle < 0 or baud <= 0 or clock < baud:
        raise ValueError("invalid timing parameters")
    events = []
    for index, byte in enumerate(bytes(data)):
        bits = [0, *((byte >> shift) & 1 for shift in range(8)), 1]
        for offset, level in enumerate(bits):
            bit_index = index * 10 + offset
            cycle = start_cycle + (bit_index * clock + baud // 2) // baud
            events.append((cycle, level))
    return events
