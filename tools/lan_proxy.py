#!/usr/bin/env python3
"""Proxy HTTP/CONNECT minimo para la LAN, solo biblioteca estandar (sin pproxy).

Corre en el equipo que ya tiene la VPN activa; el trafico saliente sigue la ruta
del sistema (la VPN). Solo acepta clientes de las IP indicadas con --allow.
Sin autenticacion ni cifrado en el tramo LAN: usalo solo en una red confiable.

  python3 tools/lan_proxy.py --listen 192.168.1.10:8080 --allow 192.168.1.50

En proxy.json usa  "proxy": "http://192.168.1.10:8080".
No registra destinos, URL ni cabeceras; solo cuenta conexiones aceptadas/rechazadas.
"""
import argparse, asyncio, ipaddress, sys

MAX_HEAD = 16384

async def pipe(reader, writer):
    try:
        while True:
            data = await reader.read(65536)
            if not data:
                break
            writer.write(data)
            await writer.drain()
    except (ConnectionError, asyncio.CancelledError):
        pass
    finally:
        try:
            writer.close()
        except Exception:
            pass

class Proxy:
    def __init__(self, allow):
        self.allow = allow
        self.accepted = 0
        self.rejected = 0

    async def handle(self, reader, writer):
        peer = ipaddress.ip_address(writer.get_extra_info("peername")[0])
        if peer not in self.allow:
            self.rejected += 1
            writer.close()
            return
        self.accepted += 1
        try:
            head = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), 15)
            line, _, rest = head.partition(b"\r\n")
            method, target, version = line.decode("latin-1").split(" ", 2)
            if method == "CONNECT":
                host, _, port = target.rpartition(":")
                if not host or not port.isdigit():
                    raise ValueError("bad target")
                up_r, up_w = await asyncio.wait_for(asyncio.open_connection(host.strip("[]"), int(port)), 10)
                writer.write(b"HTTP/1.1 200 Connection established\r\n\r\n")
                await writer.drain()
            else:
                if not target.lower().startswith("http://"):
                    raise ValueError("only absolute http:// targets")
                hostport, _, path = target[7:].partition("/")
                host, _, port = hostport.partition(":")
                up_r, up_w = await asyncio.wait_for(asyncio.open_connection(host, int(port or 80)), 10)
                kept = [h for h in rest.split(b"\r\n") if h and not h.lower().startswith((b"proxy-", b"connection:"))]
                up_w.write(f"{method} /{path} {version}\r\n".encode("latin-1") + b"\r\n".join(kept) + b"\r\nConnection: close\r\n\r\n")
                await up_w.drain()
            await asyncio.gather(pipe(reader, up_w), pipe(up_r, writer))
        except Exception:
            try:
                writer.write(b"HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\n\r\n")
                await writer.drain()
            except Exception:
                pass
        finally:
            try:
                writer.close()
            except Exception:
                pass

async def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--listen", required=True, help="IP:puerto de la interfaz LAN (no 0.0.0.0)")
    ap.add_argument("--allow", required=True, nargs="+", help="IP de la Switch (una o varias)")
    ap.add_argument("--seconds", type=int, default=0, help="se cierra solo tras N segundos (0 = sin limite)")
    args = ap.parse_args()
    host, _, port = args.listen.rpartition(":")
    if host in ("0.0.0.0", "", "::"):
        sys.exit("Indica la IP de la interfaz LAN, no 0.0.0.0.")
    allow = {ipaddress.ip_address(a) for a in args.allow}
    proxy = Proxy(allow)
    server = await asyncio.start_server(proxy.handle, host, int(port))
    print(f"Proxy escuchando en {args.listen}; clientes permitidos: {', '.join(map(str, allow))}", flush=True)
    async with server:
        if args.seconds:
            await asyncio.sleep(args.seconds)
            print(f"Tiempo cumplido ({args.seconds} s). Cerrando. Aceptadas={proxy.accepted} rechazadas={proxy.rejected}")
        else:
            await server.serve_forever()

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
