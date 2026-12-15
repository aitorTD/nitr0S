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
| **F-29** | **La pata de los botones** | **GPIO5** = canal 4 del ADC1 | **Medido ejecutando código propio en el aparato**, no leído de un fichero. Es el reposo del canal el que delata: 3759 cuando los otros nueve están a 4095, porque lleva el divisor de la escalera colgando. |
| **F-06** | Datos por los pines pogo | **sí, USB nativo** (VID 0x303A, Espressif) | Q3 resuelta, y con la mejor respuesta: esptool sin hardware extra. El ciclo de desarrollo deja de ser «solo OTA». |
| **F-20** | SoC exacto | ESP32-S3 (QFN56) **revisión v0.2**, cristal 40 MHz, MAC `b8:1f:3f:…` | Medido con esptool, no deducido. |
| **F-21** | Flash | **16 MB**, fabricante `0b`, dispositivo `4018`, quad, 3,3 V | El brief avisaba de que «16 MB» venía del NOMBRE DE UNA PLACA de PlatformIO y no de una medición. Ahora está medido y coincide. |
| **F-22** | PSRAM | **8 MB**, eFuse `PSRAM_CAP = 8M`, vendedor AP_3v3, 85 °C | Lo mismo: era un nombre de placa, ahora es un eFuse. |
| **F-23** | Modo USB del chip | **USB-Serial/JTAG** | Es la ROM quien habla, no un CDC de la aplicación. De ahí salen JTAG y gdb. |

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

## Los eFuses: el sí o no del primer día

**F-24. NO HAY NI UN BIT QUEMADO. El proyecto vive en esta unidad.**

Los siete que el brief listaba como capaces de matarlo, leídos con
`espefuse summary` el 2026-12-15:

| eFuse | Valor | Qué habría significado quemado |
| --- | --- | --- |
| `SECURE_BOOT_EN` | **False** | El firmware propio no arranca. Proyecto muerto. |
| `DIS_DOWNLOAD_MODE` | **False** | No se puede entrar a grabar. |
| `ENABLE_SECURITY_DOWNLOAD` | **False** | No hay copia posible. |
| `SPI_BOOT_CRYPT_CNT` | **Disable** | Flash cifrada. |
| `DIS_USB_SERIAL_JTAG` | **False** | Sin el puerto por el que entramos. |
| `DIS_USB_JTAG` / `DIS_PAD_JTAG` | **False** | Sin depuración. |
| `WR_DIS` / `RD_DIS` | **0** | Habría bloques ya cerrados. |

Además `SECURE_VERSION = 0` (sin anti-rollback), los seis `KEY_PURPOSE` en
`USER` y los seis bloques de clave a ceros: no hay ninguna clave quemada.

**F-25.** No hace falta buscar el modo descarga a botonazos: **esptool
reinicia el chip él solo** por USB-Serial/JTAG («Hard resetting via RTS pin»).
La pregunta «qué botón baja GPIO0» deja de bloquear nada.

## La flash de fábrica

**F-26.** Volcada entera y **verificada**: 16 777 216 bytes, dos lecturas a
velocidades distintas, **mismo SHA-256 byte a byte**
(`e8af506f857f7a5c…`). Byte 0 = `0xe9`, la magia de imagen ESP. El paso 11 del
brief —el último reversible— está hecho.

**F-27. Tabla de particiones: DOS ranuras OTA y ninguna `factory`.**

| Nombre | Tipo | Desplazamiento | Tamaño |
| --- | --- | --- | --- |
| `nvs` | data/nvs | `0x9000` | 20 KB |
| `otadata` | data/ota | `0xe000` | 8 KB |
| `app0` | app/ota_0 | `0x10000` | 7,875 MB |
| `app1` | app/ota_1 | `0x7f0000` | 7,875 MB |
| `spiffs` | data/spiffs | `0xfd0000` | 80 KB |
| `coredump` | data/coredump | `0xfe4000` | 112 KB |

**Esto cambia el diseño de recuperación, y a mejor.** El brief lo planteaba
como la primera incógnita a despejar —«si es una sola partición `factory` sin
ranura libre, la primera escritura destruye el firmware original»— y la
respuesta es la buena: hay dos ranuras enteras.

* `otadata` tiene la secuencia 3 activa, así que **arranca `app0`**.
* `app0` es la de fábrica: `dragon_example`, ESP-IDF **v6.1**, compilada el
  11-12-2026, ocupa el 84,9 % de su ranura. (El nombre es de un proyecto de
  ejemplo y está compilada desde un árbol sucio, `-dirty`.)
* **`app1` está vacía.**

De donde sale el camino de desarrollo: **nitr0S va a `app1`, se cambia
`otadata`, y el firmware de fábrica sigue intacto en `app0`.** Si nitr0S no
arranca, se devuelve `otadata` y el aparato vuelve a ser el de la caja. La
recuperación por SD sigue mereciendo la pena para el día que no haya
ordenador delante, pero deja de ser lo que bloquea empezar.

**F-28.** No hay partición `phy_init`: en este diseño la calibración de radio
vive dentro de `nvs`. Archivado aparte, como pide el brief: `nvs.bin` (20 KB)
y `otadata.bin` (8 KB), que son lo irrepetible de ESTA unidad y no se
recuperan del volcado de nadie más.

> Dónde está la copia: `~/Desktop/nitr0S-respaldo-flash/` en el Mac del autor.
> **No va al repositorio**, y no por tamaño: lleva el firmware de fábrica
> entero —con las tablas de forma de onda que ningún MIT cubre— y un `nvs` con
> credenciales de esta unidad. Faltan las otras dos copias que pide el brief,
> en la Pi y fuera de casa.

## El mapa de patas

**F-30. Nivel en reposo de las 34 patas utilizables**, medido con el
diagnóstico propio, con tres lecturas por pata para separar lo estable de lo
que flota:

| | Patas |
| --- | --- |
| **Altas** (11) | 0, 11, 12, 13, 17, 18, 21, 38, 39, 43, 44 |
| **Bajas** (17) | 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 14, 15, 16, 40, 41, 42, 45 |
| **Flotando** | **ninguna** |

Dos lecturas que valen:

* **Que no flote ninguna quiere decir que está todo conectado a algo.** En una
  placa de desarrollo la mitad estarían al aire; aquí no sobra ni una.
* **Las once altas son la lista corta.** Una línea con resistencia de subida
  tiene algo colgando: el I2C son dos de ellas, y las bajas quedan descartadas
  sin probarlas, porque una línea de I2C en reposo no está a cero.

De esas once, tres tienen dueño conocido: **GPIO0** es el pin de arranque y
**GPIO43/44** son el UART0. Quedan ocho candidatas: 11, 12, 13, 17, 18, 21,
38 y 39.

**F-31. El I2C sigue sin localizar, y lo de hoy fueron artefactos.** Probar
parejas «plausibles» a ciegas dio doce buses pegados de trece, y las dos
parejas que «encontraban» algo decían las dos `0x08` —la primera dirección que
se sondea— y una de ellas incluía GPIO5, que es el ADC de los botones. No era
un chip. Queda anotado para que nadie lo apunte como hallazgo.

## El panel en movimiento

**F-32. Hay refresco parcial en esta unidad, y es cómodo a la vista.**
Observado por el autor usando el aparato con su firmware de fábrica el
2026-12-15: el panel se percibe «fluido y grande».

Esto toca la mayor incógnita del brief —el refresco parcial condicionaba si la
abstracción de pantalla era un cambio de política o un rediseño— y la contesta
a favor. También es lo que hace pensable un teclado en el propio aparato: con
refresco completo en cada tecla, escribir sería inviable.

> **Es una OBSERVACIÓN, no una medida.** El brief pide el dato de verdad con
> un vídeo a 240 fps de un cambio de página y un resaltado de menú (§15, paso
> 7), más el tiempo de BUSY cronometrado en todos los modos y a unos 5 °C,
> porque las formas de onda dependen de la temperatura y este aparato sale a
> la calle. «Se ve fluido» y «tarda X ms» no son la misma frase, y el diseño
> de la interfaz necesita la segunda.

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

* **Si hay refresco parcial** y cuánto tarda, en los modos del UC8279.
* **Las tres corrientes de sueño**, incluido el raíl de la tinta.
* **El mapa de GPIO**: qué pata va a cada cosa del panel, la SD y el ADC de los
  botones. Es lo siguiente que hace falta, y sale de la ROM de diagnóstico
  (paso 14) o de leer el volcado de fábrica.
* **Las otras dos copias del volcado**, en la Pi y fuera de casa.
