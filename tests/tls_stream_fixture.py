"""Loopback-only real TLS tests. Generate disposable test CA/leaf keys."""
from pathlib import Path
import subprocess,sys,ssl,socket,threading,time,os
work,src,cfg=map(Path,sys.argv[1:])
def openssl(*args):
    subprocess.run(["openssl",*args],cwd=work,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
for root in ("ca","other"):
    openssl("req","-x509","-newkey","rsa:2048","-nodes","-days","365","-subj","/CN=Gizmo test "+root,"-keyout",root+".key","-out",root+".pem")
    openssl("req","-newkey","rsa:2048","-nodes","-subj","/CN=localhost","-keyout",root+"-leaf.key","-out",root+".csr")
    (work/"ext").write_text("subjectAltName=DNS:localhost\nbasicConstraints=CA:FALSE\nkeyUsage=digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n")
    openssl("x509","-req","-in",root+".csr","-CA",root+".pem","-CAkey",root+".key","-CAcreateserial","-days","30","-extfile","ext","-out",root+"-leaf.pem")
openssl("x509","-in","ca.pem","-outform","DER","-out","ca.der")
der=(work/"ca.der").read_bytes()
(work/"gizmo_tls_roots.h").write_text("#include <stddef.h>\nstatic const unsigned char root[]={"+",".join(str(b) for b in der)+"};\nstatic const struct {const unsigned char *data;size_t len;} gizmo_tls_roots[]={{root,sizeof root}};\nstatic const unsigned gizmo_tls_root_count=1;\n")
lib=Path("build/host-tls-test/library").resolve()
exe=work/"client"
subprocess.run([os.environ.get("CC","cc"),"-D_POSIX_C_SOURCE=200809L",'-DMBEDTLS_CONFIG_FILE="'+str(cfg)+'"','-I'+str(src/"include"),"-Itests/mock_tls","-Ifirmware/ria","-I"+str(work),"tests/tls_stream_test.c","firmware/ria/tls_stream.c",str(lib/"libmbedtls.a"),str(lib/"libmbedx509.a"),str(lib/"libmbedcrypto.a"),"-o",str(exe)],check=True)
now=int(time.time())
subprocess.run([str(exe),"localhost","0",str(now),"no-clock"],check=True)
for host,root,clock,mode in [("localhost","ca",now,"ok"),("wrong.local","ca",now,"wrong-host"),("localhost","other",now,"unknown-ca"),("localhost","ca",now+86400*60,"expired")]:
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version=ctx.maximum_version=ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(work/(root+"-leaf.pem"),work/(root+"-leaf.key"))
    with socket.socket() as listener:
        listener.bind(("127.0.0.1",0)); listener.listen(1); listener.settimeout(8)
        port=listener.getsockname()[1]
        errors=[]
        def serve():
            try:
                with listener.accept()[0] as raw:
                    raw.settimeout(6)
                    with ctx.wrap_socket(raw,server_side=True) as conn:
                        request=b""
                        while b"\r\n\r\n" not in request and len(request)<256:
                            chunk=conn.recv(256)
                            if not chunk: break
                            request+=chunk
                        if mode!="ok": return
                        if request!=b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n":
                            raise AssertionError("wrong HTTP request")
                        conn.sendall(b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK")
                        try: conn.unwrap()
                        except (ssl.SSLError,OSError): pass
            except (ssl.SSLError,OSError) as e:
                if mode=="ok": errors.append(e)
            except Exception as e: errors.append(e)
        th=threading.Thread(target=serve); th.start()
        try: subprocess.run([str(exe),host,str(port),str(clock),mode],timeout=8,check=True)
        finally: th.join(9)
        if th.is_alive() or errors: raise RuntimeError(errors)

# Exercise the actual production trust bundle, not just the disposable
# SHA-256 test CA. A single unsupported root must fail the test.
actual=work/"actual-roots"
subprocess.run([sys.executable,"tools/generate_tls_roots.py",os.environ.get("GIZMO_CA_BUNDLE","/etc/ssl/cert.pem"),str(actual/"gizmo_tls_roots.h")],check=True)
actual_exe=work/"actual-client"
subprocess.run([os.environ.get("CC","cc"),"-D_POSIX_C_SOURCE=200809L",'-DMBEDTLS_CONFIG_FILE="'+str(cfg)+'"','-I'+str(src/"include"),"-Itests/mock_tls","-Ifirmware/ria","-I"+str(actual),"tests/tls_stream_test.c","firmware/ria/tls_stream.c",str(lib/"libmbedtls.a"),str(lib/"libmbedx509.a"),str(lib/"libmbedcrypto.a"),"-o",str(actual_exe)],check=True)
subprocess.run([str(actual_exe),"example.com","0",str(now),"roots"],check=True)

# Opt-in Internet test with the exact firmware TLS configuration and roots.
# Keep ordinary unit tests local and deterministic.
if os.environ.get("GIZMO_TLS_PUBLIC_TEST")=="1":
    subprocess.run([str(actual_exe),"example.com","443",str(now),"public"],timeout=20,check=True)
