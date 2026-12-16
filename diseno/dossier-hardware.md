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

> **Hay un nivel más, añadido el 2026-12-16: DE FUERA.** Ingeniería inversa de
> terceros sobre esta misma placa, confirmada en su hardware pero no en esta
> unidad. Es de donde sale el mapa de patas (F-34), y va marcado así tanto aquí
> como en `patas.h` porque un hecho que funciona no es lo mismo que un hecho
> medido: funciona hasta que un día no, y entonces hay que saber a quién
> preguntarle. El 2026-12-16 además **se refutaron dos hechos** que estaban
> marcados como medidos, F-05 y F-29; se quedan tachados en su sitio en vez de
> borrados, que es para lo que sirve que cada hecho lleve identificador.

---

## Lo que decide la arquitectura

| | Hecho | Valor | Qué desbloquea |
| --- | --- | --- | --- |
| **F-01** | SoC | `ESP32S3_X4_CLA` | Confirma ESP32-S3 y la variante Classic. |
| **F-02** | Controlador de panel | **UC8279**, `chipTag` SSD1677 | **Cierra la mayor incógnita del brief.** Eran tres candidatos y se temía un rediseño; es uno solo. Y es el que NO toca la rama GPL de GxEPD2 (§14.3). |
| **F-03** | Panel | 480 × 800, `panelId` 104, variante `ZHX 4.28` | Coincide exactamente con `nucleo/panel.h`, que estaba escrito a ciegas. |
| **F-04** | Profundidad | 1 bit | Deducido de F-07: los framebuffers de fábrica son de 1 bpp. Confirma la decisión de §12.1. |
| ~~**F-05**~~ | ~~Botones por escalera de resistencias~~ | ~~`adcBACK 3580`, `adcOK 2728`, `adcUP 1514`, `adcDOWN 0`~~ | **REFUTADO el 2026-12-16 — ver F-33.** La escalera no existe. Lo que vale de aquello es solo que **son cuatro acciones**, y eso sigue en pie. |
| ~~**F-29**~~ | ~~La pata de los botones: GPIO5~~ | ~~canal 4 del ADC1~~ | **REFUTADO el 2026-12-16 — ver F-33.** Iba marcado como «medido ejecutando código propio», que es la etiqueta más fuerte del dossier, y aun así estaba mal. De ahí la lección de F-33. |
| **F-33** | **Botones: GPIO digitales, no ADC** | seis teclas, cada una su pata, activas en bajo con subida interna | **Corrige F-05 y F-29.** Lo zanjó el aparato: con nuestro firmware leyendo la escalera **no funcionaba ni una tecla**, y una escalera de verdad en GPIO5 habría hecho funcionar al menos una. De la medida vieja solo eran reales los extremos (4095 en reposo = la subida, 0 = pulsado); los valores de en medio eran rebote que el diagnóstico leyó como peldaños **porque iba buscando peldaños**. |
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

**F-31. El I2C sigue sin localizar, y lo de hoy fueron artefactos.**
*(Cerrado el 2026-12-16 por F-34: son GPIO38 y GPIO39.)* Probar
parejas «plausibles» a ciegas dio doce buses pegados de trece, y las dos
parejas que «encontraban» algo decían las dos `0x08` —la primera dirección que
se sondea— y una de ellas incluía GPIO5, que es el ADC de los botones. No era
un chip. Queda anotado para que nadie lo apunte como hallazgo.

**F-33. Los botones son GPIO digitales.** Seis teclas, cada una con su pata,
activas en bajo y con resistencia de subida interna:

| Tecla | Pata | Sitio |
| --- | --- | --- |
| Arriba | GPIO0 | lateral, la de arriba |
| Abajo | GPIO7 | lateral, la de abajo |
| OK | GPIO8 | inferior |
| Atrás | GPIO9 | inferior |
| *(sin asignar)* | GPIO5 | inferior |
| *(sin asignar)* | GPIO2 | inferior |
| Encendido | GPIO3 | — |

Dos quedan sin asignar a propósito: el núcleo tiene cuatro acciones y no hay
nada que darles todavía. Y GPIO5, que F-29 declaraba «el ADC de los botones»,
resulta ser una tecla más, digital como las demás.

> **La lección, que es lo que más vale de este hecho.** El fallo no fue medir
> mal, fue medir **buscando** algo. El diagnóstico iba a encontrar peldaños de
> una escalera, así que encontró peldaños: 3580, 2728, 1514 eran rebote de un
> contacto mecánico, y los interpretó como niveles porque era lo que esperaba.
> Un diagnóstico que pregunta «¿cuánto vale este canal?» da una respuesta
> honesta; uno que pregunta «¿cuáles son los peldaños?» ya ha decidido que los
> hay. Por eso `botones_vigilar()` no clasifica: solo dice qué pata baja.

**F-34. El mapa de patas del panel, la SD y el I2C.** Procedencia distinta de
todo lo demás del dossier, y por eso lleva nivel propio —**DE FUERA**— en
`patas.h`: sale del SDK de FreeInk (MIT), ingeniería inversa del firmware de
fábrica de **esta misma placa**, hecha por terceros y confirmada en su hardware,
pero **no medida en esta unidad**. Que aplica a este aparato está probado: el
perfil `XTEINK_X4_CLASSIC` describe la misma etiqueta de placa `ESP32S3_X4_CLA`
que aparece en el volcado de fábrica del autor (F-01).

| Cosa | Patas |
| --- | --- |
| Panel (SPI) | SCK 12, MOSI 11 (sin MISO, es de solo escritura), CS 13, DC 14, RST 10, OCUPADO 18, raíl 1 |
| microSD | CLK 41, CMD 42, D0 40, encendido 6 (activo en **bajo**) |
| I2C | SDA 39, SCL 38, a 400 kHz |
| Carga | GPIO21 (`STAT`, alto mientras carga) |

En el I2C hay tres chips: batería CW2017 en `0x63`, reloj BM8563 en `0x51` e
IMU QMI8658 en `0x6B`. **Esto cierra F-31**, que dejaba el I2C sin localizar
después de que sondear parejas a ciegas diera doce buses pegados y dos falsos
`0x08`. Las patas reales, 38 y 39, están las dos en la lista corta de once
altas de F-30 —como tenía que ser, porque una línea de I2C en reposo está
arriba—, así que aquel razonamiento era bueno y lo que faltaba era la fuente.

## La geometría del panel, que no es la que se ve

**F-35. El panel no se direcciona como se mira.** Son **800 fuentes × 600
puertas direccionables**, de las cuales **solo 480 son visibles**, y empiezan
en la **puerta 120**. El lienzo se queda en 480 × 800 y se **transpone** al
volcarlo.

Esto costó dos síntomas seguidos y ninguno de los dos decía la causa: primero
la pantalla salió **girada 90°**, y al arreglar el giro salió **cubriendo solo
el 60%**, que es exactamente 480/800. F-03 decía «480 × 800» y es verdad para
lo que se ve; no lo es para lo que se escribe.

**F-36. El orden del refresco completo importa, y no es el intuitivo.**
Sacado de la ingeniería inversa del firmware de fábrica:

    planos → CDI → CCSET → TSSET → PON → PSR → DRF

Dos cosas contraintuitivas, las dos necesarias:

* **Los datos van ANTES de encender.** No después.
* **PSR va DESPUÉS de PON**, porque PON recarga los ajustes desde la MTP y se
  lleva por delante lo que se hubiera escrito antes.

**F-37. El bit 5 del PSR es de dónde sale la forma de onda.** `0x20`: a uno,
del registro (tabla externa); a cero, de la OTP. Para refrescos por OTP el
valor es `0x17`. Con `0x37` —bit 5 a uno— el panel se queda esperando para
siempre una tabla que nunca le mandamos, y el síntoma es
`el panel no soltó la línea de ocupado en 5000 ms`: un cuelgue que parece de
hardware y es de un bit.

**F-38. El refresco rápido, y la trampa que lo acompaña.** Valores:
`CDI 0xD7`, `TSSET 0x5A`, más reescribir `PFS` y el barrido de puertas, y
envolverlo en `PTIN` (0x91) + ventana `PTL` (0x90) + `PTOUT` (0x92). En rápido
no se escribe DTM1 **antes** del barrido, solo DTM2.

**F-38b. Pero el plano viejo hay que reescribirlo al TERMINAR, y eso no es
opcional.** Este cristal **no** promociona solo el plano nuevo a viejo cuando
acaba el barrido: el driver de fábrica lo reescribe a mano al final, en los dos
caminos. O sea que **las dos subidas de plano por SPI son el suelo fijo del
coste**: lo que ahorra el refresco rápido es la **forma de onda**, no el SPI.

Si falta, el síntoma no aparece hasta el **segundo** refresco, y no se parece a
su causa: después de un completo el plano viejo se queda en blanco entero, así
que el siguiente rápido ve «blanco → blanco» en los píxeles que eran negros, no
los mueve, y deja negro rancio pegado al cristal. A partir de ahí cada rápido
compara contra algo que no es lo que hay en pantalla.

> **El firmware de fábrica NUNCA manda PTIN sin un PTL detrás.** Sin ventana
> el barrido corre entero y **no revela nada**: pantalla en blanco, sin error y
> sin pista. Es el tipo de fallo que se tarda dos tardes en encontrar porque
> no se parece a un fallo, se parece a que no has mandado nada.

**F-38c. Para limpiar fantasmas, la semilla blanca no vale.** Hay dos barridos
completos distintos, y la diferencia la documentan los de FreeInk como una
regresión que sufrieron ellos:

| Semilla del plano viejo | Para qué |
| --- | --- |
| **Blanco entero** | El destello limpio del **primer** pintado, cuando no se sabe qué hay en el cristal. |
| **El complemento de la imagen** | La **limpieza periódica**. Cada píxel pasa por una transición, el fondo incluido. |

Con semilla blanca el barrido **solo redibuja los píxeles que van a negro** y
deja el fondo aparcado con su carga vieja, o sea con el fantasma puesto: era
exactamente lo que se pretendía quitar. Nuestra limpieza cada ocho rápidos
usaba la semilla blanca hasta el 2026-12-16; ahora usa
`panel_pintar_limpiando()`.

**F-39. Un refresco cortado a medias deja la pantalla invertida.** Después de
`DRF` hay que **esperar a que el panel coja la línea de ocupado** antes de
mirarla. Con una espera fija —100 ms y a comprobar—, si el panel tardaba más
en cogerla, dábamos el refresco por bueno y mandábamos `POF` en mitad del
barrido: congelaba un estado intermedio, y el intermedio de la forma de onda
completa es el negativo. El síntoma era «la pantalla invierte colores cuando
le doy a un botón» y parecía un problema de planos; era de reloj.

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

## La consecuencia de la transposición, que no es evidente

**F-40. La ventana parcial sirve para franjas verticales, no para filas de
menú.** Es consecuencia directa de F-35, y conviene tenerla escrita porque la
intuición dice justo lo contrario.

El panel está montado **girado** respecto a cómo usamos el aparato. Una línea
del panel —un *gate*— es una **columna** del lienzo en vertical, no una fila.
Así que una fila de menú, que es una banda horizontal de ancho completo:

* **toca los 480 gates**, o sea que el barrido de la forma de onda los recorre
  todos igual que si se refrescara la pantalla entera;
* **toca las 600 líneas del panel**, así que tampoco se puede ahorrar SPI
  saltándose líneas: todas contienen parte de la banda.

O sea que **refrescar «solo el elemento seleccionado» no ahorra casi nada en
vertical**, aunque en el mismo panel apaisado ahorraría mucho. Lo que sí
estrecharía el barrido es una franja **vertical** estrecha, y una fila de menú
es exactamente lo contrario.

> Esto no dice que la ventana `PTL` sobre: hace falta igual, porque sin ella el
> barrido rápido no revela nada (F-38). Dice que **estrecharla a la selección
> no es la palanca** que parece.

**F-41. Dónde se va el tiempo, MEDIDO el 2026-12-16.** Desde que sueltas la
tecla hasta que cambia el cristal pasan unos 865 ms, repartidos así:

| | ms | % | Qué es |
| --- | --- | --- | --- |
| Forma de onda | **489** | 57 % | El barrido rápido del panel. No se ha movido un milisegundo en ninguna build. |
| Subida de planos | **198** | 23 % | Dos planos completos (F-38b). ~96 de SPI y ~100 de CPU transponiendo. |
| Pintar el lienzo | **~150** | 17 % | `n0_pintar` más el malloc de 48 KB. **No estaba contado**: apareció al cuadrar los tiempos del log. |
| Antirrebote | 30 | 3 % | |

Dos cosas que se aprendieron midiendo y no se habrían acertado razonando:

* **Agrupar el SPI sirvió menos de lo previsto**: los planos bajaron de 114 a
  98 ms, no a los ~51 que salían de contar solo el coste por transacción. Lo
  que queda no es SPI sino **CPU**: la transposición lee el lienzo saltando de
  60 en 60 bytes y destroza la caché. 384 000 lecturas dispersas por plano.
* **Había un tramo entero sin contar.** El registro del panel mide desde que
  empieza a hablar con el controlador, así que los ~150 ms de pintar el lienzo
  eran invisibles. Se dedujeron de que las cuentas del log no cuadraban con el
  instante de la pulsación.

> El reloj de 10 MHz **no es nuestro**: es el del perfil de fábrica de esta
> placa. El controlador está especificado hasta 20, pero con el SPI siendo ya
> menos de la mitad del coste de los planos, subirlo compra poco.

**F-42. La latencia percibida no es la duración del refresco.** Medido el
2026-12-16: las teclas de navegar emitían su acción al SOLTAR, no al pulsar,
así que regalaban los 150-200 ms que dura la pulsación en CADA movimiento.
Arriba y abajo no tienen acción larga propia —mantenerlas repite— así que no
hay nada que esperar a ver y pueden emitir al pulsar. OK y Atrás no: sin
esperar al soltar no se distingue la pulsación larga.

**F-43. Un manejador de evento tiene plazo.** El lanzador mide cada gancho y
devuelve `N0_ERR_PLAZO` (APP-04) si se pasa del presupuesto. Calibrar tarda
6 249 ms, así que hacerlo dentro del manejador sacaba «la app estado falló».
Lo que tarda segundos se PIDE desde la app y lo ejecuta el bucle.

> El reloj de 10 MHz **no es nuestro**: es el que trae el perfil de fábrica de
> esta placa, recuperado de su imagen. El controlador está especificado hasta
> 20 MHz, así que subirlo es una posibilidad real si los planos resultan ser lo
> caro — pero es desviarse de lo que hace el fabricante, y eso en este panel ya
> nos ha costado dos tardes. Primero la medida.

> **Nota al margen, por cómo empezó el error de los botones.** El mismo fichero
> de perfiles de FreeInk marca el X4 **Classic** como `DigitalButtons` y el
> *otro* X4 —el de ESP32-C3 con SSD1677— como `XteinkAdcLadder`. La escalera de
> resistencias existe de verdad: en otra placa.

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

* **Cuánto tarda cada refresco**, el completo y el rápido, en milisegundos
  medidos. El firmware ya los escribe por consola (`refresco completo en N ms`,
  `refresco rápido en N ms`); falta leerlos. Que **hay** parcial ya no es duda:
  está implementado (F-38).
* **Cada cuántos rápidos hace falta un completo de verdad.** Ahora mismo son
  ocho, y ocho es un número elegido, no medido. Se mide mirando la pantalla.
* **Las tres corrientes de sueño**, incluido el raíl de la tinta.
* **Las dos teclas inferiores sin asignar** (GPIO5 y GPIO2 de F-33): qué serán
  cuando el núcleo tenga más de cuatro acciones.
* **Confirmar F-34 en esta unidad.** El mapa de patas funciona, que es la mejor
  prueba práctica que hay, pero sigue siendo DE FUERA y no MEDIDO. Lo que está
  en marcha es el mapa de **botones**, con `botones_vigilar()`.
* **Las otras dos copias del volcado**, en la Pi y fuera de casa.
