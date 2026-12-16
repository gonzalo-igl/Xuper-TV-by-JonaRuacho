#!/usr/bin/env python3
"""Offline proxy tests: local TLS server + local CONNECT proxy; no external traffic."""
import datetime,http.server,json,socket,ssl,subprocess,sys,tempfile,threading,select
from pathlib import Path
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa

class Server(http.server.BaseHTTPRequestHandler):
    body=b'US\n';hits=0
    def log_message(self,*a):pass
    def do_GET(self):
        type(self).hits+=1;self.send_response(200);self.end_headers();self.wfile.write(type(self).body)
    def do_POST(self):
        type(self).hits+=1;self.send_response(500);self.end_headers()

class ConnectProxy(threading.Thread):
    """Minimal HTTP CONNECT proxy; counts tunnels. SOCKS5 (socks5h) variant below."""
    def __init__(self):
        super().__init__(daemon=True);self.sock=socket.socket();self.sock.bind(('127.0.0.1',0));self.sock.listen(8)
        self.port=self.sock.getsockname()[1];self.tunnels=0;self.targets=[]
    def run(self):
        while True:
            try:c,_=self.sock.accept()
            except OSError:return
            threading.Thread(target=self.handle,args=(c,),daemon=True).start()
    def handle(self,c):
        try:
            head=b''
            while b'\r\n\r\n' not in head:head+=c.recv(4096)
            line=head.split(b'\r\n')[0].decode();assert line.startswith('CONNECT ')
            host,port=line.split()[1].rsplit(':',1);self.tunnels+=1;self.targets.append(host)
            up=socket.create_connection(('127.0.0.1',int(port)));c.sendall(b'HTTP/1.1 200 Connection established\r\n\r\n')
            socks=[c,up]
            while True:
                r,_,_=select.select(socks,[],[],5)
                if not r:break
                for s in r:
                    d=s.recv(65536)
                    if not d:return
                    (up if s is c else c).sendall(d)
        except Exception:pass
        finally:c.close()

def run(binary,*args):
    return subprocess.run([str(binary),*args],capture_output=True,text=True,timeout=40)

def main(binary):
    binary=Path(binary).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        folder=Path(tmp);key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
        name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'localhost')]);now=datetime.datetime.now(datetime.timezone.utc)
        cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
              .serial_number(x509.random_serial_number()).not_valid_before(now-datetime.timedelta(minutes=1))
              .not_valid_after(now+datetime.timedelta(hours=1))
              .add_extension(x509.SubjectAlternativeName([x509.DNSName('localhost')]),False)
              .add_extension(x509.BasicConstraints(ca=True,path_length=None),True).sign(key,hashes.SHA256()))
        ca=folder/'ca.pem';sec=folder/'key.pem'
        ca.write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        sec.write_bytes(key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
        server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Server)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(str(ca),str(sec));server.socket=ctx.wrap_socket(server.socket,server_side=True)
        threading.Thread(target=server.serve_forever,daemon=True).start()
        url=f'https://localhost:{server.server_port}/country'
        proxy=ConnectProxy();proxy.start();purl=f'http://127.0.0.1:{proxy.port}'

        # 1. Pais verificado a traves del proxy (el servidor solo es alcanzable por el tunel).
        r=run(binary,'probe',purl,str(ca),url);assert r.returncode==0 and r.stdout.strip()=='US',r
        assert proxy.tunnels==1 and Server.hits==1,(proxy.tunnels,Server.hits)
        # 2. Respuesta que no es un codigo de pais -> fallo.
        for bad in [b'<html>blocked</html>',b'usa\n',b'us\n',b'']:
            Server.body=bad;r=run(binary,'probe',purl,str(ca),url);assert r.returncode==1,(bad,r)
        Server.body=b'BR\n';r=run(binary,'probe',purl,str(ca),url);assert r.stdout.strip()=='BR'
        # 3. Proxy caido: fallo y el servidor NO recibe ninguna conexion directa.
        hits=Server.hits;dead=socket.socket();dead.bind(('127.0.0.1',0));dport=dead.getsockname()[1];dead.close()
        r=run(binary,'probe',f'http://127.0.0.1:{dport}',str(ca),url);assert r.returncode==1 and Server.hits==hits,(r,Server.hits,hits)
        # 4. URL de verificacion HTTP rechazada sin tocar la red.
        r=run(binary,'probe',purl,str(ca),'http://localhost/country');assert r.returncode==1
        # 5. Politica de rutas en solicitudes del servicio (service.json sintetico).
        cfg={'portal_hosts':[f'https://localhost:{server.server_port}'],'key_base64':'AAECAwQFBgcICQoLDA0ODxAREhMUFRYX',
             'app_id':'test.app','apk_version':'43500','device_id':'02:00:00:00:00:01','ca_file':str(ca),
             'password_salt':'s','password_aes_key':'0123456789abcdef','installation_serial':'t'}
        path=folder/'service.json';path.write_text(json.dumps(cfg))
        for mode,expect_hit in [('login_checking',False),('login_failed_block',False),('login_failed_direct',True),('login_expired',True)]:
            hits=Server.hits;tunnels=proxy.tunnels;r=run(binary,mode,str(path))
            assert r.returncode==0,(mode,r)
            assert (Server.hits>hits)==expect_hit,(mode,Server.hits-hits,r.stdout)
            assert proxy.tunnels==tunnels,mode   # estos modos apuntan a un proxy inexistente (puerto 9)
            if not expect_hit:assert 'bloqueada' in r.stdout,(mode,r.stdout)
        # 6. tools/lan_proxy.py: tuneles CONNECT, HTTP plano, y rechazo de IP no permitida.
        import time
        tool=str(Path(__file__).resolve().parent.parent/'tools'/'lan_proxy.py')
        def free_port():
            t=socket.socket();t.bind(('127.0.0.1',0));n=t.getsockname()[1];t.close();return n
        for allow,ok in [('127.0.0.1',True),('10.9.9.9',False)]:
            port=free_port();lan=subprocess.Popen([sys.executable,tool,'--listen',f'127.0.0.1:{port}','--allow',allow],stdout=subprocess.PIPE,text=True)
            try:
                lan.stdout.readline();time.sleep(0.2)
                r=run(binary,'probe',f'http://127.0.0.1:{port}',str(ca),url)
                assert (r.returncode==0 and r.stdout.strip()=='BR')==ok,(allow,r)
            finally:lan.terminate();lan.wait()
        bad=subprocess.run([sys.executable,tool,'--listen','0.0.0.0:8080','--allow','127.0.0.1'],capture_output=True,text=True)
        assert bad.returncode!=0
        print('proxy route: country probe, bad answers, dead proxy without direct leak, https-only probe, blocking/direct/expired policy, lan_proxy.py allowlist passed')

if __name__=='__main__':main(sys.argv[1])
