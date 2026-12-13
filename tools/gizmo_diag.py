#!/usr/bin/env python3
"""GizmoOS direct-connection diagnostic client (Mac side).

Speaks diagnostic protocol v1 to a GizmoOS RIA over an authenticated,
read-only session. Nothing here can flash, reset, write storage, read
arbitrary memory or run a shell command; the device answers only an
allowlisted set of diagnostics.

Key handling: the pairing key is 32 raw bytes in a file readable only by
you (mode 0600). It is never passed on the command line, never logged and
never written into the repository. Use --key-file.

    python3 tools/gizmo_diag.py --host 192.0.2.10 --key-file ~/.gizmo/diag.key version

--selftest runs the same client against a local loopback server built from
the real firmware protocol code (tests/net_diag_loopback.c). It exercises
the happy path, a wrong key, an unknown command, a replayed frame, an
oversized frame and recovery on a fresh connection. It uses a synthetic
in-memory key and never opens an external connection.

Protocol summary (see firmware/common/net_diag.h and docs/DIRECT-CONNECT.md):
    HELLO     client nonce                 (tagged with the pairing key)
    CHALLENGE server nonce + session id     (tagged with the pairing key)
    AUTH      HMAC(session key, "auth"||nonces)
    AUTH_OK   protocol version and limits   (tagged with the session key)
    COMMAND   allowlisted name              (tagged with the session key)
    RESULT    status byte + text
    ERROR     status byte + reason
    BYE/BYE_OK
"""

import argparse
import hashlib
import hmac
import os
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time

MAGIC = b"GZ"
VERSION = 1
HEADER = 12
TAG = 32
MAX_PAYLOAD = 96
MAX_FRAME = HEADER + MAX_PAYLOAD + TAG
NAME_MAX = 24

HELLO, CHALLENGE, AUTH, AUTH_OK = 1, 2, 3, 4
COMMAND, RESULT, BYE, BYE_OK, ERROR = 5, 6, 7, 8, 9

OK = 0
BAD_FRAME, BAD_AUTH, BAD_STATE, NOT_ALLOWED = 1, 2, 3, 4
RATE_LIMITED, EXPIRED, REPLAY = 5, 6, 7

STATUS_TEXT = {
    OK: "ok",
    BAD_FRAME: "bad frame",
    BAD_AUTH: "authentication failed",
    BAD_STATE: "bad state",
    NOT_ALLOWED: "not an allowed diagnostic",
    RATE_LIMITED: "rate limited",
    EXPIRED: "session expired",
    REPLAY: "replay refused",
}

SESSION_LABEL = b"GizmoOS-diag-v1 session"
AUTH_LABEL = b"auth"


class DiagError(Exception):
    """A protocol or transport failure, safe to print."""


def build_frame(key, ftype, seq, payload=b""):
    if len(payload) > MAX_PAYLOAD:
        raise DiagError("payload too long")
    head = MAGIC + bytes([VERSION, ftype]) + struct.pack("<HIH", len(payload), seq, 0)
    body = head + payload
    return body + hmac.new(key, body, hashlib.sha256).digest()


def frame_tag_ok(key, frame):
    body, tag = frame[:-TAG], frame[-TAG:]
    return hmac.compare_digest(tag, hmac.new(key, body, hashlib.sha256).digest())


def session_key(pairing, client_nonce, server_nonce):
    return hmac.new(
        pairing,
        SESSION_LABEL + client_nonce + server_nonce,
        hashlib.sha256,
    ).digest()


def auth_tag(key, client_nonce, server_nonce):
    return hmac.new(
        key, AUTH_LABEL + client_nonce + server_nonce, hashlib.sha256
    ).digest()


class Client:
    def __init__(self, host, port, key, timeout=5.0, verify=True):
        self.host = host
        self.port = port
        self.pairing = key
        self.timeout = timeout
        self.verify = verify
        self.sock = None
        self.buffer = b""
        self.last_command_at = 0.0
        self.seq = 0
        self.stream_key = key
        self.session = None

    def __enter__(self):
        self.connect()
        self.handshake()
        return self

    def __exit__(self, *_):
        try:
            self.bye()
        finally:
            self.close()

    def connect(self):
        self.sock = socket.create_connection((self.host, self.port), self.timeout)
        self.sock.settimeout(self.timeout)

    def close(self):
        if self.sock is not None:
            try:
                self.sock.close()
            finally:
                self.sock = None

    def _send(self, ftype, payload=b""):
        if ftype == COMMAND:
            # The device refuses commands that arrive faster than its fixed
            # gap, so pace them here instead of triggering rate limits.
            wait = self.last_command_at + 0.25 - time.monotonic()
            if wait > 0:
                time.sleep(wait)
            self.last_command_at = time.monotonic()
        self.seq += 1
        self.sock.sendall(build_frame(self.stream_key, ftype, self.seq, payload))
        return self.seq

    def _recv(self):
        while True:
            if len(self.buffer) >= HEADER:
                if self.buffer[:2] != MAGIC:
                    raise DiagError("device sent a malformed frame")
                if self.buffer[2] != VERSION:
                    raise DiagError(f"unsupported protocol version {self.buffer[2]}")
                length = struct.unpack("<H", self.buffer[4:6])[0]
                if length > MAX_PAYLOAD:
                    raise DiagError("device sent an oversized frame")
                total = HEADER + length + TAG
                if len(self.buffer) >= total:
                    frame, self.buffer = self.buffer[:total], self.buffer[total:]
                    ftype = frame[3]
                    seq = struct.unpack("<I", frame[6:10])[0]
                    payload = frame[HEADER:HEADER + length]
                    if self.verify:
                        key = self.stream_key
                        if ftype == CHALLENGE:
                            key = self.pairing
                        elif ftype == AUTH_OK:
                            key = self.session
                        if not frame_tag_ok(key, frame):
                            raise DiagError("device frame failed authentication")
                    return ftype, seq, payload
            chunk = self.sock.recv(1024)
            if not chunk:
                raise DiagError("device closed the connection")
            self.buffer += chunk

    def _expect(self, wanted):
        ftype, seq, payload = self._recv()
        if seq != self.seq:
            raise DiagError("response sequence mismatch")
        if ftype == ERROR:
            code = payload[0] if payload else BAD_STATE
            text = payload[1:].decode("ascii", "replace")
            raise DiagError(f"device error {code} ({STATUS_TEXT.get(code, 'unknown')}): {text}")
        if ftype != wanted:
            raise DiagError(f"unexpected frame type {ftype}")
        return payload

    def handshake(self):
        nonce = secrets.token_bytes(16)
        self._send(HELLO, nonce)
        payload = self._expect(CHALLENGE)
        if len(payload) != 20:
            raise DiagError("challenge has the wrong length")
        server_nonce, session_id = payload[:16], struct.unpack("<I", payload[16:])[0]
        if session_id == 0:
            raise DiagError("device sent a zero session id")
        self.session = session_key(self.pairing, nonce, server_nonce)
        self._send(AUTH, auth_tag(self.session, nonce, server_nonce))
        info = self._expect(AUTH_OK)
        if len(info) < 4 or info[0] != VERSION:
            raise DiagError("device rejected the protocol version")
        self.stream_key = self.session
        self.session_id = session_id
        self.max_payload = struct.unpack("<H", info[2:4])[0]
        return session_id

    def command(self, name, extended=False):
        text = name.encode("ascii")
        if not 0 < len(text) < (MAX_PAYLOAD if extended else NAME_MAX):
            raise DiagError("command name length")
        self._send(COMMAND, text)
        payload = self._expect(RESULT)
        if not payload or payload[0] != OK:
            raise DiagError("device reported a failed diagnostic")
        self.last_command_at = time.monotonic()
        return payload[1:].decode("utf-8", "replace")

    def bye(self):
        if self.sock is None:
            return
        try:
            self._send(BYE)
            self._recv()
        except (DiagError, OSError):
            pass


def load_key(path):
    with open(path, "rb") as handle:
        key = handle.read()
    if len(key) != 32:
        raise SystemExit(f"{path}: pairing key must be exactly 32 raw bytes")
    return key


# --------------------------------------------------------------------------
# Self-test: the real firmware protocol code behind a loopback socket.
# --------------------------------------------------------------------------

def build_loopback(root, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, "net_diag_loopback")
    sources = [
        os.path.join(root, "tests", "net_diag_loopback.c"),
        os.path.join(root, "firmware", "common", "net_diag.c"),
        os.path.join(root, "firmware", "common", "sha256.c"),
    ]
    newest = max(os.path.getmtime(p) for p in sources)
    if not os.path.exists(out) or os.path.getmtime(out) < newest:
        subprocess.run([
            os.environ.get("CC", "cc"), "-std=c99", "-O2", "-Wall", "-Wextra",
            "-Werror", "-I", os.path.join(root, "firmware", "common"),
            *sources, "-o", out,
        ], check=True)
    return out


class Loopback:
    def __init__(self, binary, key):
        self.dir = tempfile.mkdtemp(prefix="gizmo-diag-")
        key_path = os.path.join(self.dir, "key.bin")
        fd = os.open(key_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "wb") as handle:
            handle.write(key)
        self.proc = subprocess.Popen(
            [binary, "--key-file", key_path],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        line = self.proc.stdout.readline().strip()
        if not line.startswith("READY "):
            self.stop()
            raise DiagError("loopback server did not start")
        self.port = int(line.split()[1])

    def stop(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5)
        shutil.rmtree(self.dir, ignore_errors=True)


def expect(cond, message):
    if not cond:
        raise SystemExit(f"FAIL: {message}")
    print(f"  ok  {message}")


def selftest(root):
    key = bytes(range(32))
    wrong = bytes((b ^ 0xFF) for b in key)
    binary = build_loopback(root, os.path.join(root, "build", "native"))
    server = Loopback(binary, key)
    try:
        with Client("127.0.0.1", server.port, key) as client:
            expect(client.command("version").startswith("GizmoOS"),
                   "version returns the device banner")
            expect("version" in client.command("help"),
                   "help lists the allowlist")
            expect("uptime" in client.command("status"),
                   "status returns diagnostics")
            expect("storage" in client.command("mount"),
                   "mount returns storage state")

        # Unknown command is refused, and the session survives.
        with Client("127.0.0.1", server.port, key) as client:
            try:
                client.command("reboot")
                expect(False, "unknown command should be refused")
            except DiagError as error:
                expect("not an allowed diagnostic" in str(error),
                       "unknown command is refused by the allowlist")
            expect(client.command("version").startswith("GizmoOS"),
                   "session still answers after a refused command")

        # Wrong key: the device must not accept the session. verify=False
        # lets the AUTH frame reach the device so the server-side check is
        # what refuses it.
        wrong_client = Client("127.0.0.1", server.port, wrong, verify=False)
        try:
            wrong_client.connect()
            wrong_client.handshake()
            expect(False, "wrong key should fail the handshake")
        except DiagError as error:
            expect("authentication" in str(error) or "error 2" in str(error),
                   f"wrong key is refused ({error})")
        finally:
            wrong_client.close()

        # Replayed command frame is refused.
        client = Client("127.0.0.1", server.port, key)
        client.connect()
        client.handshake()
        seq = client._send(COMMAND, b"version")
        payload = client._expect(RESULT)
        expect(payload[0] == OK, "baseline command succeeds")
        client.sock.sendall(build_frame(client.session, COMMAND, seq, b"version"))
        ftype, _seq, payload = client._recv()
        expect(ftype == ERROR and payload[0] == REPLAY,
               "replayed command frame is refused")
        client.close()

        # An oversized declared length is refused and the connection closes.
        sock = socket.create_connection(("127.0.0.1", server.port), 5)
        sock.sendall(MAGIC + bytes([VERSION, HELLO]) +
                     struct.pack("<HIH", MAX_PAYLOAD + 1, 1, 0))
        sock.settimeout(5)
        expect(sock.recv(64) == b"", "oversized frame closes the connection")
        sock.close()

        # Garbage that is not a frame also closes the connection.
        sock = socket.create_connection(("127.0.0.1", server.port), 5)
        sock.sendall(b"GET / HTTP/1.1\r\nHost: x\r\n\r\n")
        sock.settimeout(5)
        expect(sock.recv(64) == b"", "plain HTTP is refused and closed")
        sock.close()

        # A fresh session after a bad one still works.
        with Client("127.0.0.1", server.port, key) as client:
            expect(client.command("version").startswith("GizmoOS"),
                   "server recovers for a fresh connection")
    finally:
        server.stop()

    print("diag self-test passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", nargs="*", help="diagnostic names to run")
    parser.add_argument("--host", help="device address (IPv4 or name)")
    parser.add_argument("--port", type=int, default=45173)
    parser.add_argument("--key-file", help="file holding the 32-byte pairing key")
    parser.add_argument("--timeout", type=float, default=5.0)
    parser.add_argument("--selftest", action="store_true",
                        help="run against the local loopback server")
    args = parser.parse_args()

    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if args.selftest:
        selftest(root)
        return

    if not args.host or not args.key_file:
        parser.error("--host and --key-file are required (or use --selftest)")
    key = load_key(args.key_file)
    commands = args.command or ["version", "status"]
    try:
        with Client(args.host, args.port, key, timeout=args.timeout) as client:
            for name in commands:
                print(f"{name}: {client.command(name)}")
    except (DiagError, OSError) as error:
        raise SystemExit(f"diagnostic session failed: {error}")


if __name__ == "__main__":
    main()
