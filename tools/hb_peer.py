#!/usr/bin/env python3
"""Mac terminal client for the opt-in HB Link LAN relay."""
import argparse
import ipaddress
import re
import urllib.request
import urllib.parse
from hb_relay import NODES, MAX_TEXT
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("relay", help="relay URL up through /h/<room>")
    sub=p.add_subparsers(dest="action",required=True)
    sub.add_parser("inbox")
    app=sub.add_parser("app",help="shared application path components")
    app.add_argument("parts",nargs="+")
    send=sub.add_parser("send")
    send.add_argument("to",choices=tuple(n for n in NODES if n!="mac"))
    send.add_argument("message")
    a=p.parse_args()
    u=urllib.parse.urlsplit(a.relay)
    if (u.scheme!="http" or u.username or u.password or u.query or u.fragment or not u.port
        or not re.fullmatch(r"/h/[0-9a-f]{16}",u.path)):
        p.error("expected http://PRIVATE_IPV4:PORT/h/ROOM")
    ip=ipaddress.IPv4Address(u.hostname)
    if not ip.is_private or ip.is_unspecified or ip.is_link_local:p.error("private LAN only")
    if a.action=="inbox":
        suffix="/mac"
    elif a.action=="app":
        if any(not re.fullmatch(r"[A-Za-z0-9_.~-]{1,32}",p) for p in a.parts):p.error("invalid application argument")
        suffix="/a/"+"/".join(a.parts)
    else:
        if not 1<=len(a.message)<=MAX_TEXT or any(not 32<=ord(c)<=126 for c in a.message):
            p.error("message must be 1..48 printable ASCII characters")
        suffix=f"/mac/{a.to}/"+urllib.parse.quote(a.message,safe="")
    request=urllib.request.Request(a.relay+suffix,headers={"Cache-Control":"no-store"})
    with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(request,timeout=5) as r:
        body=r.read(512)
    print(body.decode("ascii","replace").strip())
if __name__=="__main__":
    main()
