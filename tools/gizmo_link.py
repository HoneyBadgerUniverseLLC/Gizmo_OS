#!/usr/bin/env python3
"""Gizmo Link: optional, local-first, read-only serial companion for Gizmo OS.

Read-only host companion. It never auto-selects a serial port, never writes
to the device and never flashes firmware. Uploads are a future step that
requires explicit maintainer approval. Device identity is verified with
tools/gizmo_hw.py, which matches the exact USB vendor ID, product ID and
serial number, and refuses an ambiguous or missing match.

Commands:
  ports                 list USB serial devices with their identity
  verify                resolve Gizmo's device path or refuse
  exec <command...>     send one read-only shell command, print the response
  diagnose              run the read-only diagnostic batch

Transport is abstracted behind a small interface so the command logic can be
tested with a mock, without hardware.
"""

import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import gizmo_hw  # noqa: E402

DEFAULT_BAUD = 115200
READ_TIMEOUT = 2.0
PROMPT = b"gizmo> "


class TransportError(RuntimeError):
    """A transport-level failure, kept distinct from a device identity
    refusal."""


class Transport:
    """Minimal serial transport interface used by the read-only commands."""

    def open(self):
        raise NotImplementedError

    def send(self, data):
        raise NotImplementedError

    def read_until(self, delimiter, timeout=READ_TIMEOUT):
        raise NotImplementedError

    def close(self):
        raise NotImplementedError


class MockTransport(Transport):
    """A scripted transport for tests: serves bytes from `script` and
    records everything sent."""

    def __init__(self, script=b""):
        self._script = script
        self._pos = 0
        self.sent = []

    def open(self):
        pass

    def send(self, data):
        self.sent.append(data)

    def read_until(self, delimiter, timeout=READ_TIMEOUT):
        index = self._script.find(delimiter, self._pos)
        if index < 0:
            raise TimeoutError("mock transport: delimiter not found")
        end = index + len(delimiter)
        out = self._script[self._pos:end]
        self._pos = end
        return out

    def close(self):
        pass


class SerialTransport(Transport):
    """pyserial-backed transport. pyserial is an opt-in dependency; the
    error says how to install it."""

    def __init__(self, port, baud=DEFAULT_BAUD, timeout=READ_TIMEOUT):
        self._port = port
        self._baud = baud
        self._timeout = timeout
        self._serial = None

    def open(self):
        try:
            import serial  # noqa: PLC0415
        except ImportError:
            raise TransportError(
                "pyserial is required for the serial transport: "
                "python3 -m pip install pyserial"
            )
        self._serial = serial.Serial(
            self._port,
            baudrate=self._baud,
            timeout=0.1,
            write_timeout=5,
        )

    def send(self, data):
        self._serial.write(data)
        self._serial.flush()

    def read_until(self, delimiter, timeout=READ_TIMEOUT):
        deadline = time.monotonic() + timeout
        buf = bytearray()
        while time.monotonic() < deadline:
            byte = self._serial.read(1)
            if byte:
                buf.extend(byte)
                if buf.endswith(delimiter):
                    return bytes(buf)
        raise TimeoutError(f"no {delimiter!r} from {self._port}")

    def close(self):
        if self._serial:
            self._serial.close()
            self._serial = None


def open_gizmo():
    """Resolve the verified Gizmo and open a transport to it. Refuses an
    ambiguous or missing identity."""
    devices = gizmo_hw.collect_serial_devices()
    ok, message, port = gizmo_hw.resolve_gizmo(devices)
    if not ok:
        raise TransportError(message)
    transport = SerialTransport(port)
    transport.open()
    return port, transport


def send_command(transport, command):
    """Send one shell command and return the response through the prompt."""
    transport.send((command + "\r").encode())
    return transport.read_until(PROMPT).decode(errors="replace")


def cmd_ports(_args):
    return gizmo_hw.cmd_discover()


def cmd_verify(_args):
    return gizmo_hw.cmd_verify(strict=False)


def cmd_exec(args):
    command = " ".join(args.command)
    port, transport = open_gizmo()
    try:
        response = send_command(transport, command)
    finally:
        transport.close()
    print(f"{port}: {command}")
    print(response, end="")
    return 0


def cmd_diagnose(_args):
    port, transport = open_gizmo()
    try:
        for command in ("version", "sysinfo", "uptime", "date"):
            response = send_command(transport, command)
            print(f"--- {command} ---")
            print(response, end="")
    finally:
        transport.close()
    return 0


def cmd_refuse(args):
    """Writes and uploads are refused until separately approved."""
    print(
        f"gizmo-link: '{args.command_name}' is a write operation and is not "
        "implemented; transfers require explicit maintainer approval.",
        file=sys.stderr,
    )
    return 2


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("ports", help="list USB serial devices with identity")
    sub.add_parser("verify", help="resolve Gizmo's device path or refuse")

    exec_parser = sub.add_parser("exec", help="send a read-only shell command")
    exec_parser.add_argument("command", nargs="+", help="shell command words")

    sub.add_parser("diagnose", help="run the read-only diagnostic batch")

    for name in ("put", "upload", "shell"):
        write = sub.add_parser(name, help="reserved (write) operation")
        write.set_defaults(command_name=name)
        write.add_argument("args", nargs=argparse.REMAINDER,
                           help="accepted only to explain the refusal")

    args = parser.parse_args(argv)
    if args.command == "ports":
        return cmd_ports(args)
    if args.command == "verify":
        return cmd_verify(args)
    if args.command == "exec":
        return cmd_exec(args)
    if args.command == "diagnose":
        return cmd_diagnose(args)
    return cmd_refuse(args)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (TransportError, TimeoutError) as exc:
        print(f"gizmo-link: {exc}", file=sys.stderr)
        raise SystemExit(1)
