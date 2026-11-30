#!/usr/bin/env python3
"""Gizmo OS hardware discovery and identity verification.

Finds the physical Picocomputer ("Gizmo") among the USB serial devices on
this Mac and verifies it by its exact USB vendor ID, product ID and serial
number, without ever probing or opening unrelated devices.

The tool never auto-selects a serial port: it only returns a device that
matches the recorded identity exactly, and refuses access when the match is
missing or ambiguous.

Commands:
  discover      list every USB serial device with its identity
  verify        resolve Gizmo's current device path, or refuse
  conflicts     report processes holding Gizmo's serial port open

Gizmo identity (recorded 2026-11):
  vendor ID 0x2E8A, product ID 0x4001, serial 278C67AA194403C6.
The separate PicoCalc adapter (1A86:7523) is listed but never matched.
"""

import argparse
import os
import re
import subprocess
import sys

GIZMO_IDENTITY = {
    "vendor_id": 0x2E8A,
    "product_id": 0x4001,
    "serial": "278C67AA194403C6",
    "product": "RP6502 Console",
}

NODE_RE = re.compile(r"^(.*?)\+\-o\s+(.*?)\s*<class\s+(\S+)")
PROP_RE = re.compile(r'^[\s|]*"([^"]+)"\s*=\s*(.+?)\s*$')

KEEP_PROPS = {
    "idVendor",
    "idProduct",
    "USB Serial Number",
    "USB Product Name",
    "IOCalloutDevice",
    "IODialinDevice",
    "IOTTYDevice",
    "IORegistryEntryLocation",
}


class Node:
    __slots__ = ("name", "cls", "props", "parent", "children")

    def __init__(self, name, cls, parent):
        self.name = name
        self.cls = cls
        self.props = {}
        self.parent = parent
        self.children = []


def parse_value(raw):
    raw = raw.strip()
    if len(raw) >= 2 and raw[0] == '"' and raw[-1] == '"':
        return raw[1:-1]
    if raw.startswith("0x") or raw.startswith("0X"):
        try:
            return int(raw, 16)
        except ValueError:
            return raw
    try:
        return int(raw, 10)
    except ValueError:
        return raw


def read_registry_tree():
    """Parse `ioreg -l -w0` into a Node tree of the IOService plane."""
    proc = subprocess.run(["ioreg", "-l", "-w0"], capture_output=True, text=True,
                          errors="replace")
    if proc.returncode != 0:
        raise SystemExit("ioreg failed; cannot enumerate USB devices")
    root = Node("Root", "IOService", None)
    stack = [root]
    for line in proc.stdout.splitlines():
        match = NODE_RE.match(line)
        if match:
            depth = len(match.group(1)) // 2
            while len(stack) > depth + 1:
                stack.pop()
            node = Node(match.group(2).strip(), match.group(3).strip().rstrip(","),
                        stack[-1])
            stack[-1].children.append(node)
            stack.append(node)
            continue
        match = PROP_RE.match(line)
        if match and stack:
            key = match.group(1)
            if key in KEEP_PROPS:
                stack[-1].props[key] = parse_value(match.group(2))
    return root


def collect_serial_devices():
    """USB devices that expose a serial port, with their resolved tty paths."""
    root = read_registry_tree()
    devices = []

    def walk(node, current_usb):
        is_usb = (node.props.get("idVendor") is not None
                  and node.props.get("idProduct") is not None
                  and node.cls == "IOUSBHostDevice")
        usb = node if is_usb else current_usb
        callout = node.props.get("IOCalloutDevice")
        if callout and usb is not None:
            location = usb.props.get("IORegistryEntryLocation")
            if location is None and "@" in usb.name:
                location = usb.name.rsplit("@", 1)[-1]
            devices.append({
                "vendor_id": usb.props.get("idVendor"),
                "product_id": usb.props.get("idProduct"),
                "serial": usb.props.get("USB Serial Number"),
                "product": usb.props.get("USB Product Name") or usb.name,
                "location": location,
                "callout": callout,
                "dialin": node.props.get("IODialinDevice"),
                "tty": node.props.get("IOTTYDevice"),
            })
        for child in node.children:
            walk(child, usb)

    walk(root, None)
    return devices


def matches_gizmo(device):
    return (
        device["vendor_id"] == GIZMO_IDENTITY["vendor_id"]
        and device["product_id"] == GIZMO_IDENTITY["product_id"]
        and (device["serial"] or "").upper() == GIZMO_IDENTITY["serial"].upper()
    )


def resolve_gizmo(devices):
    """Resolve Gizmo among enumerated devices, refusing ambiguity.

    Returns (ok, message, path).  ok is True only for an exact, unique
    identity match.
    """
    hits = [device for device in devices if matches_gizmo(device)]
    if not hits:
        return False, (
            "No USB serial device matches the recorded Gizmo identity "
            f"(VID {GIZMO_IDENTITY['vendor_id']:04X}, "
            f"PID {GIZMO_IDENTITY['product_id']:04X}, "
            f"serial {GIZMO_IDENTITY['serial']}). "
            "Refusing access rather than guessing a serial port."
        ), None
    if len(hits) > 1:
        paths = ", ".join(device["callout"] for device in hits)
        return False, f"Ambiguous identity: multiple matches ({paths}).", None
    return True, "", hits[0]["callout"]


def serial_is_held(device_path):
    """PIDs of processes holding the serial port open, or None if unknown."""
    if not os.path.exists(device_path):
        return []
    try:
        proc = subprocess.run(["lsof", "-nP", device_path],
                              capture_output=True, text=True)
    except FileNotFoundError:
        return None
    pids = set()
    for line in proc.stdout.splitlines()[1:]:
        fields = line.split()
        if len(fields) >= 2:
            pids.add(fields[1])
    return sorted(pids)


def cmd_discover():
    devices = collect_serial_devices()
    if not devices:
        print("No USB serial devices found.")
        return 0
    print("USB serial devices")
    print(f"{'MATCH':<5} {'DEVICE':<24} {'VID:PID':<10} {'SERIAL':<20} PRODUCT")
    for device in devices:
        match = "yes" if matches_gizmo(device) else ""
        vidpid = f"{device['vendor_id']:04X}:{device['product_id']:04X}"
        serial = device["serial"] or "-"
        print(f"{match:<5} {device['callout']:<24} {vidpid:<10} "
              f"{serial:<20} {device['product']}")
    return 0


def cmd_verify(strict):
    devices = collect_serial_devices()
    ok, message, path = resolve_gizmo(devices)

    if not ok:
        print("Gizmo: not found." if not message.startswith("Ambiguous")
              else "Gizmo: ambiguous.", file=sys.stderr)
        print(message, file=sys.stderr)
        return 1

    device = next(d for d in devices if matches_gizmo(d))
    print(f"Gizmo: {device['product']} {path}")
    print(f"  VID:PID {device['vendor_id']:04X}:{device['product_id']:04X} "
          f"serial {device['serial']} location {device['location']}")

    if not os.path.exists(path):
        print(f"  Device path {path} does not exist yet.", file=sys.stderr)
        return 1

    held = serial_is_held(path)
    if held:
        print(f"  Conflict: {path} is open by PID(s) {', '.join(held)}.",
              file=sys.stderr)
        return 2 if strict else 0
    if held is None:
        print("  Conflict check unavailable (lsof not found).", file=sys.stderr)

    return 0


def cmd_conflicts():
    devices = collect_serial_devices()
    ok, message, path = resolve_gizmo(devices)
    if not ok:
        print(f"Gizmo: {message}", file=sys.stderr)
        return 1
    held = serial_is_held(path)
    if held is None:
        print(f"{path}: conflict check unavailable (lsof not found).", file=sys.stderr)
        return 1
    if held:
        print(f"{path}: held by PID(s) {', '.join(held)}")
        return 1
    print(f"{path}: free")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("discover", help="list USB serial devices with identity")
    verify = sub.add_parser("verify", help="resolve Gizmo's device path")
    verify.add_argument("--strict", action="store_true",
                        help="also fail when the port is open elsewhere")
    sub.add_parser("conflicts", help="report processes holding the port open")

    args = parser.parse_args()
    if args.command == "discover":
        return cmd_discover()
    if args.command == "verify":
        return cmd_verify(args.strict)
    if args.command == "conflicts":
        return cmd_conflicts()
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
