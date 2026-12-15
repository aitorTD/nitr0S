# El puerto al aparato

Aquí vive lo que corre en el ESP32-S3 del Xteink X4 Classic. Hoy solo la ROM
de diagnóstico; nitr0S vendrá después, cuando se sepa a qué pata va cada cosa.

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

**Compila. No se ha ejecutado nunca en el aparato.**

Compilado con ESP-IDF v6.1 para esp32s3: 208 160 bytes, y la tabla de
particiones que genera es idéntica partición por partición a la leída del
aparato. Compilar cazó tres fallos que cada uno habría costado un viaje:

1. ESP-IDF supone **2 MB de flash** por defecto y la tabla de fábrica no cabe.
2. En IDF v6 los drivers están **separados en componentes**: `driver/gpio.h`
   lo da `esp_driver_gpio`, no `driver`.
3. Faltaba `spi_flash` para `esp_flash.h`.

Lo que sigue sin comprobarse es lo único que no se puede comprobar sin el
aparato: que las patas que mira sean las correctas, que el I2C esté en alguna
de las parejas que prueba, y que no haya una pata prohibida de más. Para eso
hay que enchufarlo.
