"""Produce a header from explicitly selected public DER trust anchors.

Only public certificates, never private keys. Local generated file stays
in the build directory; trust store changes require a firmware rebuild.
"""
import argparse, hashlib, pathlib, re, subprocess
p=argparse.ArgumentParser()
p.add_argument("bundle",type=pathlib.Path)
p.add_argument("header",type=pathlib.Path)
p.add_argument("--extra-bundle",type=pathlib.Path,action="append",default=[],help="Additional locally trusted CA bundle; all selected roots still fingerprint-pinned")
a=p.parse_args()
pins={
 # Exclude the older SHA-1 self-signed DigiCert Global Root CA.
 "DigiCert Global Root G2":"cb3ccbb76031e5e0138f8dd39a23f9de47ffc35e43c1144cea27d46a5ab1cb5f",
 "GTS Root R1":"2a575471e31340bc21581cbd2cf13e158463203ece94bcf9d3cc196bf09a5472",
 "GTS Root R4":"71cca5391f9e794b04802530b363e121da8a3043bb26662fea4dca7fc951a4bd",
 "ISRG Root X1":"96bcec06264976f37460779acf28c5a7cfe8a3c0aae11a8ffcee05c0bddf08c6",
}
pins["SSL.com TLS ECC Root CA 2022"]="c32ffd9f46f936d16c3673990959434b9ad60aafbb9e7cf33654f144cc1ba143"
wanted=set(pins)
roots={}
bundle=b"\n".join(p.read_bytes() for p in [a.bundle,*a.extra_bundle])
if not a.extra_bundle and pathlib.Path("/System/Library/Keychains/SystemRootCertificates.keychain").exists():
    bundle+=b"\n"+subprocess.check_output(["security","find-certificate","-a","-c","SSL.com TLS ECC Root CA 2022","-p","/System/Library/Keychains/SystemRootCertificates.keychain"])
for pem in re.findall(rb"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----",bundle,re.S):
    pem+=b"\n"
    subject=subprocess.check_output(["openssl","x509","-noout","-subject","-nameopt","RFC2253"],input=pem).decode().strip()
    name=next((n for n in wanted if re.search(r"(?:subject=|,)CN="+re.escape(n)+r"(?:,|$)",subject)),None)
    if name:
        der=subprocess.check_output(["openssl","x509","-outform","DER"],input=pem)
        if hashlib.sha256(der).hexdigest()!=pins[name]: raise SystemExit("Unexpected root fingerprint "+name)
        if name in roots and roots[name]!=der: raise SystemExit("Ambiguous root "+name)
        roots[name]=der
if roots.keys()!=wanted: raise SystemExit("Missing roots: "+str(wanted-roots.keys()))
lines=["#pragma once","#include <stddef.h>","struct gizmo_root {const unsigned char *data; size_t len;};"]
for i,(name,der) in enumerate(sorted(roots.items())):
    print(name,hashlib.sha256(der).hexdigest())
    lines.append("static const unsigned char gizmo_root_"+str(i)+"[]={")
    for j in range(0,len(der),16):
        lines.append(",".join("0x%02x"%b for b in der[j:j+16])+",")
    lines.append("};")
lines.append("static const struct gizmo_root gizmo_tls_roots[]={")
for i in range(len(roots)): lines.append("{gizmo_root_%d,sizeof gizmo_root_%d},"%(i,i))
lines.extend(["};","static const unsigned gizmo_tls_root_count=sizeof gizmo_tls_roots/sizeof gizmo_tls_roots[0];"])
a.header.parent.mkdir(parents=True,exist_ok=True)
a.header.write_text("\n".join(lines)+"\n")
