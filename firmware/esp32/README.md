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

Eso deja `build/nitr0s_diagnostico.bin`. **No se usa `idf.py flash`**, que
escribiría en la ranura activa y se llevaría por delante el firmware de
fábrica. Se escribe a mano en la ranura libre:

```sh
# 1. A app1, que está vacía. Esto NO cambia lo que arranca.
esptool --port <puerto> write-flash 0x7f0000 build/nitr0s_diagnostico.bin

# 2. Y ahora sí, decirle al gestor de arranque que arranque app1.
#    (otadata nuevo; ver abajo)
```

**La marcha atrás es un fichero de 8 KB.** `otadata.bin` del respaldo es el
estado de fábrica, el que dice «arranca app0»:

```sh
esptool --port <puerto> write-flash 0xe000 otadata.bin
```

Con eso el aparato vuelve a ser el de la caja, con su firmware intacto en
`app0`, que nunca se tocó. Esa es toda la razón por la que el volcado del
paso 11 no era negociable.

## Reglas que no se discuten

* **Nunca `erase_flash`.** Destruye el `nvs`, y ahí vive la calibración de
  radio de ESTA unidad, que no se recupera del volcado de nadie más.
* **Nunca `espefuse burn_*`.** Cada bit es de un solo sentido y no hay forma
  de desquemarlo. La unidad está limpia; que siga.
* **Nunca actualizar el bootloader.** Es el único fallo del que no se vuelve.
* **Nunca escribir en `app0`** mientras sea la única copia arrancable del
  firmware de fábrica que hay en el aparato.

## Estado

**Escrito y sin compilar.** No hay ESP-IDF instalado todavía, así que estas
220 líneas no han pasado por un compilador ni se han ejecutado en el aparato.
Lo que afirman de la unidad —las patas prohibidas, los 8 MB de PSRAM, la tabla
de particiones— sí está medido; lo que hace el programa, no.
