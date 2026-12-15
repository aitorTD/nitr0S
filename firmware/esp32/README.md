# El puerto al aparato

Aquí vive lo que corre en el ESP32-S3 del Xteink X4 Classic. Hoy solo la ROM
de diagnóstico; nitr0S vendrá después, cuando se sepa a qué pata va cada cosa.

**Si vienes a enchufar el aparato, lo que buscas es
[`CUANDO-LLEGUES.md`](CUANDO-LLEGUES.md)**: el guion de la sesión, en orden, y
qué decide cada resultado. Esto de aquí es el porqué.

El resto del repositorio NO depende de esto: el núcleo en C se compila con
`cc` y corre en el simulador y en el navegador. Esto es solo el destino final.

## Por qué hay una ROM de diagnóstico antes que nitr0S

Porque nitr0S no se puede escribir sin el mapa de GPIO, y ese mapa no está
escrito en ningún sitio. El volcado del firmware de fábrica no lo dice: los
números de pata se compilan como enteros, no como cadenas, y se ha comprobado
buscándolos.

Así que el primer firmware propio sale a averiguarlo, imprimiendo por la
consola serie qué patas cambian cuando se pulsa cada botón.

## La red, antes de nada

Esto se puede hacer porque la unidad está caracterizada (ver
[`../../diseno/dossier-hardware.md`](../../diseno/dossier-hardware.md)):

* **Ni un eFuse quemado.** Sin arranque seguro, sin flash cifrada, modo
  descarga abierto (F-24).
* **Dos ranuras OTA.** De fábrica arranca `app0`; **`app1` está vacía** (F-27).
* **La flash de fábrica está volcada y verificada**, dos lecturas con el mismo
  SHA-256 (F-26).

De ahí sale el procedimiento, y su marcha atrás.

## Cómo se prueba, y cómo se vuelve

```sh
. ~/esp/esp-idf/export.sh
cd firmware/esp32/diagnostico
idf.py set-target esp32s3
idf.py build
```

Eso deja `build/nitr0s_diagnostico.bin`, unos 208 KB: el 3 % de la ranura.

**No se usa `idf.py flash`.** Escribiría el gestor de arranque, la tabla de
particiones y la aplicación en la ranura activa, y las tres cosas están
prohibidas aquí: el gestor es el único fallo del que no se vuelve, la tabla ya
es la correcta en el aparato, y la ranura activa tiene el firmware de fábrica.

Se escriben **dos cosas y nada más**:

```sh
# 1. La aplicación, a app1, que está vacía. Esto NO cambia lo que arranca:
#    después de este paso el aparato sigue arrancando el firmware de fábrica.
esptool --port <puerto> write-flash 0x7f0000 build/nitr0s_diagnostico.bin

# 2. Y ahora sí, el interruptor.
python3 ../../herramientas/otadata.py 1 > otadata-app1.bin
esptool --port <puerto> write-flash 0xe000 otadata-app1.bin
```

### La marcha atrás es un fichero de 8 KB

```sh
esptool --port <puerto> write-flash 0xe000 otadata.bin   # el del respaldo
```

Vuelve a arrancar `app0`, que nunca se tocó. Esa es toda la razón por la que
el volcado del paso 11 no era negociable.

Y si el respaldo no estuviera a mano, `herramientas/otadata.py 0` genera el
mismo fichero: se comprobó que sale **byte a byte igual** al que tiene el
aparato (seq 3, crc `0xed4a5011`). Esa comprobación está dentro del programa y
se niega a escribir si algún día deja de cuadrar.

## Reglas que no se discuten

* **Nunca `erase_flash`.** Destruye el `nvs`, y ahí vive la calibración de
  radio de ESTA unidad, que no se recupera del volcado de nadie más.
* **Nunca `espefuse burn_*`.** Cada bit es de un solo sentido y no hay forma
  de desquemarlo. La unidad está limpia; que siga.
* **Nunca actualizar el bootloader.** Es el único fallo del que no se vuelve.
* **Nunca escribir en `app0`** mientras sea la única copia arrancable del
  firmware de fábrica que hay en el aparato.

## Estado

**Compilado, grabado y ejecutado en el aparato el 15 de diciembre de 2026.**

Lo que encontró está en el dossier de hardware: el mapa de reposo de las 34
patas utilizables (F-30), los botones —GPIO5, canal 4 del ADC1, escalera de
resistencias— y que el I2C **no** está en ninguna de las siete parejas que
probó (F-31).

Compilar, antes de llegar al aparato, cazó tres fallos que cada uno habría
costado un viaje:

1. ESP-IDF supone **2 MB de flash** por defecto y la tabla de fábrica no cabe.
2. En IDF v6 los drivers están **separados en componentes**: `driver/gpio.h`
   lo da `esp_driver_gpio`, no `driver`.
3. Faltaba `spi_flash` para `esp_flash.h`.

Y ejecutarlo cazó otros tres que ningún compilador podía ver: la PSRAM en modo
quad dejaba el aparato en bucle de arranque, el escáner de I2C se creía un bus
pegado y lo contaba como hallazgo, y el ADC medía cada botón desde donde lo
dejó el anterior. Los tres están corregidos y contados en el historial.

### Lo que trae la versión de hoy, sin ejecutar todavía

* **La prueba de tirones.** Dice, pata por pata, si lo que la sujeta es una
  resistencia o un transistor. Es lo que faltaba para poder salir a buscar el
  panel: encontrarlo exige poner patas como SALIDA, y hacerlo sobre una pata
  que otro chip está empujando es la forma realista de romper esta unidad.
  Usa la resistencia interna del ESP32 —45 k, 73 µA— y no escribe en ninguna
  pata, así que la prueba es gratis en riesgo y decide lo caro.
* **El barrido de I2C completo**: las 28 parejas de las ocho candidatas en los
  dos sentidos, generadas y no escritas a mano. Antes eran siete, elegidas por
  cercanía: eso dejaba veintiuna sin mirar por una corazonada sobre el trazado
  de una placa que nadie ha visto.

## nitr0s/ — el firmware de verdad

Está escrito entero menos el driver del panel, y **no espera al mapa de patas
para arrancar**: mientras no lo haya, las pantallas salen por el puerto serie.

| Fichero | Qué resuelve |
|---|---|
| `nitr0s.c` | el arranque y el bucle: la costura, nada más |
| `patas.h` | EL mapa de patas, con la procedencia y la confianza de cada número |
| `botones.c` | la escalera del ADC → eventos del núcleo, con larga y agrupadas |
| `reloj.c` | monótono del `esp_timer`; de pared, de la cabecera `Date` del servidor |
| `guardado.c` | el registro de operaciones en flash, sin borrar para añadir |
| `ajustes.c` | identidad y credenciales en NVS, nunca en la tarjeta |
| `red.c` | wifi a demanda y el `n0_transporte_t` sobre `esp_http_client` |
| `sueno.c` | la única puerta a `esp_sleep`; el árbitro decide, esto obedece |
| `panel.c` | UC8279 por SPI. **Lo único que falta, y solo por las patas** |
| `consolapantalla.c` | el lienzo por el puerto serie mientras no haya panel |

Tres decisiones que conviene no tener que redescubrir:

* **La tabla de particiones no se toca.** La imagen va en `app1` de la tabla de
  fábrica y `app0` sigue teniendo el firmware original, que es el único camino
  de vuelta. Por eso el registro vive en la partición `spiffs` que ya existía,
  en crudo, y no en una partición nueva.
* **Las tablas de forma de onda no están en el repositorio**, y no es un
  olvido: las que se sacaron del firmware de fábrica no se pueden publicar con
  licencia MIT (`TERCEROS.md`). El driver usa la que el propio panel trae
  grabada —LUT desde OTP—, que da refresco completo sin tabla de nadie. El
  parcial entra después, por un camino que las deja fuera.
* **Del sueño profundo despiertan tres botones de cuatro.** «Atrás» deja la
  pata en 2,71 V y el umbral de la entrada digital está en 2,48: se lee como un
  uno. Está bien que no despierte —con el aparato dormido no hay pantalla de la
  que volver— y la alternativa sería dejar el ULP vigilando el ADC, gastando
  siempre para atender el botón que menos falta hace.

Lo que falta, aparte del panel: el medidor de batería (cuelga del I2C, sin
mapear) y la salida a fichero en la tarjeta que pide el paso 14.

### Cómo se revisa sin ESP-IDF y sin el aparato

```sh
firmware/esp32/comprobar-sintaxis.sh   # los once ficheros, con cabeceras de mentira
cd firmware && make consola            # lo que el aparato sacará por la consola
```

La comprobación de sintaxis lee cada `.c` con un compilador normal y unas
cabeceras de mentira. No produce nada ejecutable y no lo pretende: sirve para
que una errata no llegue al aparato, que es un viaje. Hace **dos** pasadas por
`panel.c`, la segunda con unas patas inventadas, porque si no el único código
que toca el hardware sería el único sin leer: sin mapa de patas, el driver
entero queda dentro de un `#if` que no compila nadie.

`make consola` enseña aquí mismo lo que el aparato va a volcar por el puerto
serie, con las pantallas de muestra del proyecto, para poder juzgar si se lee
antes de grabar nada.

Lo de verdad sigue siendo `idf.py build` en el Mac.
