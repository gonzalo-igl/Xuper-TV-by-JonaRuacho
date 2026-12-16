# Proxy temporal para las solicitudes del servicio (experimental)

## Que hace y que NO hace

- **Hace:** durante una ventana corta (por defecto 90 s) envia las *nuevas
  solicitudes de `service.cpp`* (acceso, catalogo, resolucion de fuente,
  subtitulos) por un proxy HTTP o SOCKS5 que tu pones en la red local. Antes de
  usarlo **comprueba el pais de salida real** consultando un servicio de
  geolocalizacion *a traves* del proxy, y solo entonces empieza a contar la ventana.
- **No hace:** no es un cliente VPN, no conecta ni desconecta ninguna VPN, no
  controla la VPN de tu router o PC. El reproductor (libmpv), las portadas y los
  demas servicios de la consola **no** pasan por el proxy. El tramo
  Switch -> proxy no va cifrado por el proxy (HTTPS sigue protegido de extremo a
  extremo; el resolvedor de CDN puede usar HTTP).
- Una VPN que sigas teniendo activa tras la ventana **sigue activa**: apagala tu
  en el equipo donde corre. Que el contenido siga reproduciendose despues de
  volver a la conexion directa depende del proveedor; no esta verificado.

## Estados en pantalla (barra inferior)

| Mensaje | Significado | Solicitudes nuevas |
|---|---|---|
| (vacio) | Sin `proxy.json` | Ruta normal |
| `proxy.json INVALIDO` | Archivo mal formado o valores no admitidos | Ruta normal |
| `Proxy: comprobando salida...` | Consultando el pais a traves del proxy | **Bloqueadas** (nada sale directo; la carga automatica espera) |
| `Proxy OK, salida XX, N s` | Pais verificado; cuenta atras | Por el proxy |
| `Proxy FALLO (motivo)` | Proxy caido, respuesta invalida o pais no permitido | **Bloqueadas** (o directas si `si_falla` es `directo`) |
| `Proxy vencido: conexion directa` | Termino la ventana | Ruta normal |
| `Proxy apagado: conexion directa` | Lo apagaste con ZR | Ruta normal |

**Controles:** ZR (en escritorio, V) = apagar si esta activo o comprobando;
reintentar/reactivar en cualquier otro estado. "OK" significa que una consulta
real salio por el proxy hacia el pais mostrado; no prueba que tu servicio
funcione ni que libmpv use esa ruta. Una solicitud que ya empezo puede terminar
despues de vencer la ventana. Si la ventana vence durante una carga larga, la
siguiente solicitud ya va directa (ZR la reactiva).

## `proxy.json` (en `switch/xuperswitch/`, no se sube a Git)

```json
{ "proxy": "http://192.168.1.10:8080", "segundos": 90,
  "paises": ["BR", "US"], "si_falla": "bloquear" }
```

- `proxy`: `http://IP:puerto` o `socks5h://IP:puerto`, sin usuario ni ruta.
- `segundos`: 1-600; cuenta desde la verificacion, no desde abrir la app.
- `paises` (opcional): codigos de 2 letras aceptados como salida. Si el pais
  detectado no esta, el estado es FALLO. Omitido = cualquier pais.
- `si_falla` (opcional): `bloquear` (por defecto, sin fuga directa) o `directo`.
- `verificacion_url` (opcional): URL **HTTPS** que devuelve solo el codigo de
  pais en texto (por defecto `https://ipinfo.io/country`). Ese servicio de
  terceros ve la IP de salida del proxy, nada mas: no se envian datos tuyos ni del
  servicio de TV.

## Instalacion en Switch

1. Switch con homebrew y hbmenu. Conserva `service.json`, `device_state.json` y
   el resto de `switch/xuperswitch` de tu instalacion actual.
2. Obten `xuperswitch.nro` de una ejecucion exitosa de la accion
   «Compilar paquete para Switch» (artefacto) o compilando segun [BUILD.md](BUILD.md).
   La rama `proxy-temporal` compilo correctamente en esa accion (ejecucion
   [49908477477](https://github.com/gonzalo-igl/Xuper-TV-by-JonaRuacho/actions/runs/49908477477),
   artefacto `Xuper-TV-0.14.1-Switch`, commit `a9070f8`). **Compilar no es probar:
   el NRO no se ha ejecutado en una consola.**
3. Copia el NRO a `switch/xuperswitch/xuperswitch.nro` (una instalacion nueva
   tambien necesita [packaging/runtime](packaging/runtime/switch/xuperswitch/);
   ver [INSTALAR.md](INSTALAR.md)).
4. Copia `proxy.example.json` como `switch/xuperswitch/proxy.json` y ajusta IP,
   puerto y paises. Abre hbmenu con memoria completa (manten R al abrir un juego).

## Preparar la salida de red (equipo con VPN)

1. En un equipo de confianza de tu LAN conecta una VPN con salida en BR/US. Anota
   su IP LAN (p. ej. `192.168.1.10`) y la de la Switch (p. ej. `192.168.1.50`).
   Que haya VPN gratuita utilizable y con el pais deseado **no esta garantizado**:
   ver [VPN_OPCIONES.md](VPN_OPCIONES.md).
2. Ejecuta el proxy incluido (solo biblioteca estandar de Python 3.8+, sin
   `pproxy`, que falla en Python 3.14):

   ```sh
   python3 tools/lan_proxy.py --listen 192.168.1.10:8080 --allow 192.168.1.50 --seconds 600
   ```

   Solo atiende a la IP indicada, no acepta `0.0.0.0` y puede cerrarse solo
   (`--seconds`). No registra destinos. Sin autenticacion: solo LAN de confianza.
   Comprueba que la VPN no bloquee la LAN y que el trafico del proxy salga por
   ella (algunos clientes lo excluyen).
3. Antes de la Switch, desde otro equipo de la LAN:
   `curl -x http://192.168.1.10:8080 https://ipinfo.io/country` debe mostrar BR o US.
4. Inicia la app: veras «comprobando salida» y luego «Proxy OK, salida XX». Si ves
   FALLO, el motivo aparece en la barra.
5. Al terminar: cierra el proxy (Ctrl+C) y desconecta la VPN en ese equipo.

Alternativa con contenedor (sin probar): [tools/gateway](tools/gateway/docker-compose.yml).

## Pruebas

`make -f Makefile.host test-proxy test-proxy-route` (la segunda necesita Python
con `cryptography` y libcurl/mbedTLS 2). Cubren, con servidor TLS y proxy locales,
el reloj y los estados, la verificacion de pais, que un proxy caido no provoque
conexion directa, el bloqueo/directo/vencido de solicitudes y la lista de IP de
`lan_proxy.py`. **No hay evidencia en Switch real ni con el proveedor real.**

## Pendiente de validar en consola

Arranque del NRO, ZR, vencimiento durante la carga, TV y VOD tras vencer la
ventana, y si el proveedor exige la VPN tambien para el video (libmpv no usa el
proxy; integrar `http-proxy` de mpv o un cliente VPN nativo como
[wireguard-nx](https://github.com/UnderwaterOverground/wireguard-nx) es trabajo futuro).
