# Opciones de VPN para el proxy temporal

Estado de la revision (2026-12-16). Solo se uso la documentacion oficial y
pruebas aisladas; **ninguna opcion gratuita con salida en Brasil/EE. UU. esta
verificada de extremo a extremo con este proyecto.** La app comprueba el pais de
salida real al iniciar, asi que cualquier opcion se confirma en segundos.

## Recomendada para probar: app VPN en un PC + `tools/lan_proxy.py`

La arquitectura no necesita perfiles OpenVPN/WireGuard exportables: basta una
app VPN de escritorio que enrute *todo* el trafico del PC y que permita acceso a
la LAN. `lan_proxy.py` sale por la ruta del sistema, es decir, por la VPN.

- **PrivadoVPN Free** (cuenta gratuita, app oficial): anuncia Brasil y EE. UU.
  en el plan gratis, con tope mensual de datos. Su documentacion indica que los
  usuarios gratuitos solo usan OpenVPN/WireGuard dentro de su app y **no** pueden
  generar configuraciones manuales
  ([fuente](https://support.privadovpn.com/kb/article/1130-how-to-generate-a-wireguard-or-openvpn-configuration-file-for-manual-setups)).
  Sirve para este metodo (app en el PC), no para routers ni gluetun. Pendiente:
  crear tu cuenta, conectar a Brasil, activar "permitir LAN" si existe, y
  comprobar con `curl -x http://IP:8080 https://ipinfo.io/country`.
- **Proton VPN Free**: sin tope de datos pero con paises limitados y servidor
  asignado automaticamente; no se confirmo que ofrezca Brasil ni que las cuentas
  gratuitas descarguen configuraciones WireGuard (su ayuda solo menciona
  VPN Accelerator para el plan gratis). Usar su app igual que arriba.
- **Windscribe Free**: su documentacion limita los archivos de configuracion
  WireGuard a cuentas de pago; la app gratuita funcionaria con el metodo del PC si
  ofrece el pais que necesitas.

## Descartadas o no recomendables

- **VPN Gate (voluntarios)** y **VPNBook**: en pruebas aisladas de la sesion
  anterior los servidores de EE. UU. no completaron conexion (VPN Gate) o el
  tunel se abrio pero sin salida HTTPS (VPNBook). Son nodos de terceros
  anonimos: pueden registrar o alterar trafico y sus archivos `.ovpn` pueden
  ejecutar comandos en tu equipo. No se incorporan ni se descargan mas en este
  repositorio. Si alguien los usa, solo en un entorno aislado y sin credenciales.
- **Proxies publicos gratuitos**: sin garantia de pais ni confidencialidad.

## Otras vias (no probadas)

- Pasarela en contenedor ([tools/gateway](tools/gateway/docker-compose.yml)) con un
  proveedor de pago o plan que permita clientes de terceros.
- VPN en el router (requiere router compatible y perfil exportable; cambia la
  ruta de toda la casa, no solo de la Switch).
- Cliente nativo en la Switch (wireguard-nx): sin integrar ni evaluar; requeriria
  un perfil WireGuard del proveedor y trabajo de sysmodule.
