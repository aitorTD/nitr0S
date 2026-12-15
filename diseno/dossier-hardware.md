# Dossier de hardware

Hechos **medidos** en la unidad del autor, no estimaciones. El brief (§207)
pide que las decisiones lleven sus dependencias de evidencia: cada hecho tiene
identificador para poder escribir `depende_de: [F-03]` y, el día que un hecho
cambie, buscar por él y saber exactamente qué hay que revisar.

* **Unidad:** Xteink X4 Classic del autor.
* **Fecha:** 2026-12-15, día de llegada.
* **Cómo:** leyendo la microSD que el aparato monta por USB. Todo de solo
  lectura. No se ha escrito nada en la flash ni en la tarjeta.

> Procedencia: casi todo sale de `XTCache/ota_config.json`, que el firmware de
> fábrica escribe en la tarjeta. Es lo que el aparato cree de sí mismo, que es
> mejor evidencia que una hoja de características de internet y peor que una
> medida con instrumento. Donde haga falta medirlo de verdad, se dice.

---

## Lo que decide la arquitectura

| | Hecho | Valor | Qué desbloquea |
| --- | --- | --- | --- |
| **F-01** | SoC | `ESP32S3_X4_CLA` | Confirma ESP32-S3 y la variante Classic. |
| **F-02** | Controlador de panel | **UC8279**, `chipTag` SSD1677 | **Cierra la mayor incógnita del brief.** Eran tres candidatos y se temía un rediseño; es uno solo. Y es el que NO toca la rama GPL de GxEPD2 (§14.3). |
| **F-03** | Panel | 480 × 800, `panelId` 104, variante `ZHX 4.28` | Coincide exactamente con `nucleo/panel.h`, que estaba escrito a ciegas. |
| **F-04** | Profundidad | 1 bit | Deducido de F-07: los framebuffers de fábrica son de 1 bpp. Confirma la decisión de §12.1. |
| **F-05** | Botones | **escalera de resistencias leída por ADC**, cuatro: `adcBACK 3580`, `adcOK 2728`, `adcUP 1514`, `adcDOWN 0` | No son GPIO sueltos. Cambia cómo se leen y **confirma que son cuatro**, que es sobre lo que está diseñada la barra de acciones. |
| **F-06** | Datos por los pines pogo | **sí, USB nativo** (VID 0x303A, Espressif) | Q3 resuelta, y con la mejor respuesta: esptool sin hardware extra. El ciclo de desarrollo deja de ser «solo OTA». |

## Formatos de fichero de fábrica

| | Hecho | Detalle |
| --- | --- | --- |
| **F-07** | `.xbf` — imagen de pantalla completa | Magia `XWD1`, cabecera de 64 B, longitud del contenido en u32 LE en el desplazamiento 0x10. 480×800÷8 = 48 000 B. Es el fondo de pantalla y la pantalla de apagado. |
| **F-08** | `.xic` — imagen pequeña | Magia `XIC\0`, luego ancho y alto en u16 LE (`0x00a8`=168, `0x0118`=280), banderas, y longitud en u32 LE. Cabecera de 24 B; 168×280÷8 = 5 880 B exactos. |
| **F-09** | `.xtapp` — paquete de aplicación | Magia `XTAP`. Manifiesto JSON **en claro** al principio; el resto **cifrado**. |
| **F-10** | `.bin` de actualización | Magia `XTUP`. El de esta unidad dice `XT Licorice 20261212`: nombre en clave y fecha de la compilación. |

## La plataforma de aplicaciones de fábrica

**F-11.** El aparato tiene una plataforma de apps, y vive en la tarjeta:
`XTApps/u-<id>/app.xtapp`, con `XTData/apps_layout.json` como pantalla de
inicio. Seis apps instaladas en la unidad del autor.

**F-12.** Las apps **están escritas en Lua** (`"entry":"index.lua"`), con una
API versionada (`"api":"2.31"`), capacidades declaradas (`"requires":["ui"]`) y
**permisos** (`"permissions":["net","folders"]`).

> Vale la pena decirlo: el brief descartó una capa de apps en Lua por inventar
> complejidad, y el firmware de fábrica es exactamente eso. No cambia la
> decisión —sigue sin aportar nada a un autor con cuatro pantallas de lista—
> pero conviene saber que el fabricante llegó a la conclusión contraria.

**F-13. La plataforma está CERRADA.** El código del paquete va cifrado con una
clave envuelta por ECDH P-256 (`dek_wrap_alg: P256-ECDH-HKDF-SHA256-AESKW`) y
autenticado con HMAC (`hmac_code`, `hmac_assets`, `hmac_data`).

**Consecuencia, que es la que importa:** no hay atajo. No se puede escribir un
`.xtapp` y dejarlo en la tarjeta para que nitr0S entre sin tocar el firmware.
El camino sigue siendo el del brief: reemplazar el firmware.

## Energía y comportamiento de fábrica

| | Hecho | Valor |
| --- | --- | --- |
| **F-14** | Dormir / apagar | `sleepTime` 5, `shutdownTime` 20 (minutos, a confirmar) |
| **F-15** | Pulsación larga | 300 ms |
| **F-16** | Frecuencia de la SD | 20 MHz |
| **F-17** | Refresco completo cada | `refreshInte` 20 (pasos, a confirmar) |

**F-18.** El USB tiene **dos modos y no a la vez**: con la aplicación de
fábrica corriendo monta la microSD como almacenamiento masivo y **no hay
`/dev/cu.*`**; al arrancar hubo un `/dev/cu.usbmodem1101` que desapareció
después. La hipótesis es que la ROM enumera su puerto serie-JTAG y la
aplicación toma el USB uno o dos segundos más tarde. **Sin confirmar.**

---

## Aviso de seguridad

**F-19.** `XTCache/ota_config.json` guarda el **SSID y la contraseña del WiFi
en texto plano**, en una tarjeta FAT que se automonta en cualquier ordenador al
que se conecte el aparato. Quien lo coja un minuto se lleva la red de casa.

Lo escribe el firmware de fábrica, así que reaparece mientras ese firmware se
use. Dos cosas que se siguen de aquí:

* Cambiar la contraseña del router cuando el aparato salga de casa.
* Y una decisión para nitr0S: **las credenciales de red no van en la tarjeta en
  claro.** El aparato ya tiene NVS, que es donde van.

---

## Lo que sigue sin saberse

* **Los eFuses.** `espefuse summary` no se ha podido ejecutar todavía porque
  hace falta un puerto serie. Es el sí o no del proyecto en esta unidad y sigue
  pendiente: no saber no es estar bien.
* **Cómo se entra en modo descarga de ROM.** Qué botón o combinación baja
  GPIO0 durante el reinicio.
* **El tamaño real de la flash**, que hace falta para el volcado (paso 11).
* **Si hay refresco parcial** y cuánto tarda, en los modos del UC8279.
* **Las tres corrientes de sueño**, incluido el raíl de la tinta.
