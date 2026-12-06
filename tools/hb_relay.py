#!/usr/bin/env python3
"""Opt-in, ephemeral three-node HB Link message relay. Trusted LAN only."""
import argparse
from collections import deque
from http.server import BaseHTTPRequestHandler, HTTPServer
import ipaddress
import re
import secrets
from urllib.parse import unquote
from hb_apps import Apps
from hb_files import Files
from hb_life_jobs import LifeJobs
NODES = ("mac", "pico", "gizmo")
MAX_TEXT = 48
class Relay(HTTPServer):
    def __init__(self, address, room):
        self.room = room
        self.apps = Apps()
        self.files = Files()
        self.life_jobs = LifeJobs()
        self.inbox = {n: deque(maxlen=8) for n in NODES}
        super().__init__(address, Handler)
    def deliver(self, src, dst, message):
        if src not in NODES or dst not in NODES or src == dst:
            raise ValueError("invalid node")
        if not 1 <= len(message) <= MAX_TEXT or any(not 32 <= ord(c) <= 126 for c in message):
            raise ValueError("invalid text")
        self.inbox[dst].append(f"{src}: {message}")
    def latest(self, dst):
        if dst not in NODES:
            raise ValueError("invalid node")
        return self.inbox[dst][-1] if self.inbox[dst] else "EMPTY"
class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    def setup(self):
        super().setup()
        self.connection.settimeout(5)
    def log_message(self, *_):
        pass  # URLs contain the ephemeral room identifier.
    def reply(self, status, message):
        binary=isinstance(message,bytes)
        body=message if binary else (message+"\n").encode("ascii")
        content_type="application/octet-stream" if binary else "text/plain; charset=us-ascii"
        reason = self.responses[status][0]
        header = (f"HTTP/1.0 {status} {reason}\r\n"
                  f"Content-Type: {content_type}\r\n"
                  f"Content-Length: {len(body)}\r\n"
                  "Cache-Control: no-store\r\nConnection: close\r\n\r\n").encode("ascii")
        self.wfile.write(header + body)
        self.wfile.flush()
    def do_GET(self):
        try:
            if len(self.path)>256:
                self.reply(414,"PATH TOO LONG")
                return
            parts = self.path.split("/")
            if len(parts) < 4 or parts[:2] != ["", "h"] or not re.fullmatch(r"[0-9a-f]{16}",parts[2]) or not secrets.compare_digest(parts[2], self.server.room):
                self.reply(404, "NO ROOM")
                return
            if parts[3] == "l":
                self.reply(200,self.server.life_jobs.handle(parts[4:]))
            elif parts[3] == "f":
                self.reply(200,self.server.files.handle(parts[4:]))
            elif parts[3] == "a":
                self.reply(200, self.server.apps.handle(parts[4:]))
            elif len(parts) == 4:
                self.reply(200, self.server.latest(parts[3]))
            elif len(parts) == 6:
                _, _, _, src, dst, raw = parts
                if not re.fullmatch(r"(?:[A-Za-z0-9_.~-]|%[0-9a-fA-F]{2})+", raw):
                    raise ValueError("encode message as URL component")
                self.server.deliver(src, dst, unquote(raw, encoding="ascii", errors="strict"))
                self.reply(200, "HB LINK OK")
            else:
                raise ValueError("invalid path")
        except (ValueError, UnicodeError):
            self.reply(400, "BAD REQUEST")
    def do_POST(self):
        self.reply(405, "USE HB LINK GET")
def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bind", required=True, help="explicit private LAN IPv4 address")
    p.add_argument("--port", type=int, default=8766)
    p.add_argument("--seconds", type=int, default=300)
    a = p.parse_args()
    ip = ipaddress.IPv4Address(a.bind)
    if not (ip.is_private or ip.is_loopback) or ip.is_unspecified or ip.is_link_local:
        p.error("use an explicit private LAN address")
    if not 1 <= a.seconds <= 3600:
        p.error("duration must be 1..3600 seconds")
    import time
    with Relay((a.bind, a.port), secrets.token_hex(8)) as server:
        print(f"HB Link: http://{a.bind}:{server.server_port}/h/{server.room}", flush=True)
        print("Plain HTTP, non-sensitive text only; room expires when relay exits.", flush=True)
        server.timeout = .5
        deadline = time.monotonic() + a.seconds
        while time.monotonic() < deadline:
            server.handle_request()
if __name__ == "__main__":
    main()
