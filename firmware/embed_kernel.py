#!/usr/bin/env python3
"""Embed the GizmoOS kernel binary as a C array for the RIA firmware.

Usage: embed_kernel.py KERNEL_BIN OUTPUT_C
"""
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: embed_kernel.py KERNEL_BIN OUTPUT_C")
    src, dst = sys.argv[1], sys.argv[2]
    data = open(src, "rb").read()
    lines = []
    lines.append("/* Generated from %s. Do not edit. */" % src)
    lines.append("#include <stddef.h>")
    lines.append("")
    lines.append("const unsigned char gizmo_kernel_image[] = {")
    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        lines.append("    " + ", ".join("0x%02X" % b for b in chunk) + ",")
    lines.append("};")
    lines.append("const size_t gizmo_kernel_image_len = %d;" % len(data))
    open(dst, "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
