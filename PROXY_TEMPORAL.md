# Proxy temporal para las solicitudes del servicio (experimental)

Este fork enruta las nuevas solicitudes de `service.cpp` por un proxy HTTP o
SOCKS5 durante 90 segundos desde que arranca la aplicacion. Despues, las nuevas
solicitudes usan la ruta normal de la consola. ZR en el menu activa otros 90
segundos o lo desactiva; en la version de escritorio se usa V. La interfaz dice
«Proxy activo» cuando esta seleccionada esa ruta; no comprueba si el proxy
responde, si hay una VPN ni la ubicacion de salida. Una solicitud que ya empezo
puede seguir usando el proxy despues de vencer el plazo.

**No es un cliente VPN.** Se necesita un proxy aparte, en la red local, cuyo
equipo salga a Internet por una VPN ya conectada. El reproductor libmpv, las
imagenes y otros servicios de la consola no pasan por este proxy. Puede que el
proveedor requiera la VPN durante mas tiempo o para reproducir video. Este fork
no modifica licencias ni autorizaciones del servidor. No hay reconexion directa
automatica si una solicitud por proxy falla antes de terminar el plazo.

## Instalacion en Switch

1. Se necesita una Switch con homebrew ya habilitado y hbmenu. Para una
   instalacion existente del proyecto original, conserva el contenido de
   `switch/xuperswitch`, especialmente `service.json` y `device_state.json`.
2. Compila este fork siguiendo [BUILD.md](BUILD.md) o descarga el artefacto de
   una ejecucion exitosa de la accion «Compilar paquete para Switch» de este
   repositorio. El artefacto contiene `xuperswitch.nro`, no una VPN ni un ZIP
   completo de instalacion. Los releases del repositorio original no incluyen
   este cambio.
3. Copia el NRO generado en `switch/xuperswitch/xuperswitch.nro` de la SD. Una instalacion
   nueva tambien necesita los archivos de `packaging/runtime/switch/xuperswitch/`
   en `switch/xuperswitch/`; vease [INSTALAR.md](INSTALAR.md). Respeta las
   instrucciones de configuracion del servicio del README original.
4. Crea `switch/xuperswitch/proxy.json` como se indica abajo. Abre hbmenu con
   memoria completa manteniendo R al iniciar un juego y abre XuperSwitch.

## Preparar la salida de red

1. En una computadora de confianza en la misma red que la Switch, conecta una
   VPN con salida en el pais deseado. [PrivadoVPN Free](https://privadovpn.com/free-vpn/)
   anuncia Brasil y EE. UU. en su plan gratis, sujeto a cuenta, disponibilidad
   y limites. No se ha probado su estabilidad ni verificado su seguridad en este
   proyecto. Comprueba en ese equipo la IP y el pais de salida antes de seguir.
2. Instala Python y [pproxy](https://github.com/qwj/python-proxy) en ese equipo:
   `python3 -m pip install pproxy`. Inicia un proxy en la interfaz LAN elegida,
   sustituyendo la IP por la del equipo: `pproxy -l socks5://192.168.1.10:1080`.
   Con Python 3.14, la version probada de pproxy fallo al crear el bucle de
   eventos. Si aparece ese error, prueba este comando alternativo:
   `python3 -c 'import asyncio; asyncio.set_event_loop(asyncio.new_event_loop()); from pproxy.server import main; main()' -l socks5://192.168.1.10:1080`.
   Permite ese puerto en el firewall solo desde la IP local de la Switch. El
   proxy no tiene autenticacion: no lo expongas a Internet ni a redes ajenas.
   Confirma que la VPN permita recibir conexiones desde la LAN y que el trafico
   saliente del proxy use la VPN; algunos clientes bloquean o excluyen la LAN.
3. Comprueba desde otro equipo de la LAN, antes de usar la Switch:
   `curl --noproxy '' --proxy socks5h://192.168.1.10:1080 https://ifconfig.me`.
   Consulta la geolocalizacion de la IP obtenida. No uses credenciales reales en
   la prueba. El tramo Switch-proxy no esta cifrado por el proxy; HTTPS protege
   las solicitudes HTTPS de extremo a extremo, pero el proyecto tambien puede
   usar HTTP para un resolvedor de CDN. Usa solo una LAN confiable.
4. Copia [proxy.example.json](proxy.example.json) como `proxy.json` en la carpeta
   indicada de la SD y cambia la IP y el puerto. Se admiten `socks5h://IP:puerto`
   y `http://IP:puerto`, sin usuario ni contrasena. `socks5h` delega la
   resolucion de nombres en el proxy. `segundos` admite 1 a 600; usa 90 para un
   minuto y medio. El archivo no se incluye en Git por defecto.
5. Inicia la aplicacion y verifica el resultado con tu propio servicio. ZR puede
   reactivar el proxy si una operacion posterior lo necesita. Despues detiene
   pproxy con Ctrl+C cuando ya no lo uses. La VPN externa sigue activa hasta que
   la desconectes en el equipo donde corre.

## Validacion pendiente

- Compilar el NRO y comprobar arranque, ZR, vencimiento y errores en la consola.
- Comprobar con servicios de prueba que DNS y salida del proxy pasan por la VPN.
- Probar inicio, seleccion de canal y reproduccion despues del cambio de ruta.
- Evaluar si el contenido requiere tambien un transporte por VPN para libmpv.
- Considerar integracion nativa solo despues de validar esta aproximacion; no se
  ha integrado ni evaluado [wireguard-nx](https://github.com/UnderwaterOverground/wireguard-nx).
