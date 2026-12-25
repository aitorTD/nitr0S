# nitr0S en el aparato

Cómo se graba en un Xteink X4 Classic, cómo se vuelve atrás y qué hay en esta carpeta.

> **Solo para el X4 Classic con ESP32-S3** (placa `ESP32S3_X4_CLA`, panel UC8279). El otro X4, el
> del ESP32-C3, tiene otra pantalla y otros botones, y esto no le vale. Está probado en una sola
> unidad. Si grabas la tuya, lo haces bajo tu responsabilidad.

## Lo que no se hace nunca

`herramientas/aparato.sh` cumple estas reglas por ti. Si grabas a mano, cúmplelas tú.

* **No borrar la flash entera** (`erase_flash`). Ahí está la calibración de radio de tu unidad,
  que no se recupera de ningún sitio.
* **No tocar el gestor de arranque ni la tabla de particiones.** Es el fallo del que no se vuelve.
  Por eso **no se usa `idf.py flash`**, que escribe las dos cosas.
* **No escribir en `app0`.** Es el firmware de fábrica y el camino de vuelta.
* **No quemar eFuses** (`espefuse burn_*`). No se pueden desquemar.

## Grabarlo

Hacen falta [ESP-IDF v6.1](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/get-started/),
el cable del aparato y macOS o Linux. En cada terminal, primero:

```sh
. ~/esp/esp-idf/export.sh
```

**1. Mira si tu unidad se deja.** Tiene que decir ESP32-S3 y 16 MB. En el resumen de eFuses,
`SECURE_BOOT_EN`, `DIS_DOWNLOAD_MODE` y `ENABLE_SECURITY_DOWNLOAD` tienen que estar en `False`, y
`SPI_BOOT_CRYPT_CNT`, en `Disable`. Leerlos no cambia nada. Si alguno no está así, no sigas.

```sh
herramientas/aparato.sh estado
espefuse --port <puerto> summary
```

Con el firmware de fábrica en marcha el cable monta la tarjeta y **no hay puerto serie**. El
puerto aparece un momento al enchufar: lanza el comando antes y enchufa después. Si no lo coge,
enchúfalo con la tecla lateral izquierda (GPIO0) pulsada, que arranca en modo de grabación.

**2. Guarda una copia de la flash.** Sin ella, los comandos que graban no siguen.

```sh
herramientas/aparato.sh respaldo
```

Queda en `~/Desktop/nitr0S-respaldo-flash` (se cambia con `RESPALDO=…`). **No la publiques:** lleva
el firmware del fabricante y puede llevar la clave de tu wifi.

**3. Trae el certificado de tu Pi**, para que el aparato se fíe de ella en casa. Antes hay que
tener [el servidor instalado](../../despliegue/README.md).

```sh
scp usuario@pi:/etc/nitr0s/ca.crt firmware/esp32/nitr0s/main/ca-de-casa.pem
```

**4. Compila y graba.** Va a `app1`, que de fábrica está vacía, y luego se cambia cuál arranca.

```sh
herramientas/aparato.sh nitr0s
```

**5. Dalo de alta en el servidor.** Crea su secreto y se lo mete por el cable, sin enseñarlo. El
número lo eliges tú; con un solo aparato vale el 1.

```sh
python3 herramientas/aprovisionar.py usuario@pi --device-id 1 --puerto <puerto>
```

**6. Dile a qué wifi y a qué servidor.** Abre la consola, reinícialo y, en los tres segundos que
da, pulsa una tecla y Enter; luego, `3`.

```sh
herramientas/aparato.sh consola
```

La dirección del servidor es la pública, `https://<tu-nombre>.ts.net:8443`, o la de casa,
`https://<ip-de-la-pi>:9443`. Con la pública sincroniza en cualquier sitio, y en casa va directo
por la red local. La wifi se cambia después en *Ajustes › Wifi*.

Para probarlo, pulsa a la vez las dos teclas laterales: calibra la pantalla y sincroniza.

## Una versión nueva, sin cable

```sh
herramientas/aparato.sh publicar usuario@pi
```

Compila, comprueba y lo deja en la Pi. Solo publica lo que está en un commit. El aparato se lo baja
al sincronizar y lo ofrece en *Ajustes › Versión*, donde también se vuelve a la anterior. Nunca se
pone solo.

Las tres copias de nitr0S —la que corre, la que espera y la anterior— caben en `app1`. Si la nueva
se reinicia tres veces sin aguantar en pie, al cuarto arranque vuelve la de antes. Si se va la luz
durante los segundos que dura la copia, arranca el firmware de fábrica y hay que grabar con el
cable. `ensayo-relevo/` lo ensaya en un emulador, cortes incluidos.

## Volver al firmware de fábrica

```sh
herramientas/aparato.sh fabrica     # con el cable
```

Escribe los 8 KB que dicen cuál arranca; las dos versiones se quedan donde están. Para volver a
nitr0S, `aparato.sh nitr0s`. Sin ordenador también debería poderse, enchufándolo con «Atrás» (la
primera tecla de abajo) pulsado, pero esa vía está escrita y sin probar.

Si el aparato no arranca nada, enchúfalo con la tecla lateral izquierda (GPIO0) pulsada. Entra en modo de
grabación, y desde ahí `aparato.sh fabrica` funciona.

## Las herramientas

| | |
| --- | --- |
| `aparato.sh` | `estado`, `respaldo`, `nitr0s`, `fabrica`, `publicar`, `consola`, `pantallas`, `botones` y `diagnostico` |
| `aprovisionar.py` | Alta en el servidor, o un secreto nuevo si contesta 401 |
| `capturar-arranque.py` | Reinicia y guarda el arranque desde el primer byte |
| `otadata.py` | Fabrica o lee lo que dice qué ranura arranca |
| `en-la-ram.py` | Comprueba que la copia de una versión nueva no usa nada de la flash que está pisando |

`PUERTO=…` elige el puerto si hay varios. En Linux es `/dev/ttyACM*`; en macOS, `/dev/cu.usbmodem*`.

## Qué hay aquí

`nitr0s/` es el firmware. `diagnostico/`, uno mínimo que solo dice qué hay conectado a cada pata: es
por donde se empieza si la placa es otra.

| En `nitr0s/main/` | Qué hace |
| --- | --- |
| `nitr0s.c` | El arranque y el bucle. Une todo lo demás |
| `patas.h` | El mapa de patas, con la procedencia de cada una |
| `panel.c`, `panel_transponer.c` | La pantalla UC8279 por SPI, completa, rápida y por ventana |
| `botones.c` | Siete teclas digitales: antirrebote, largas y combinaciones |
| `sueno.c`, `reloj.c`, `bm8563.c` | Dormir, y la hora: la lleva el chip de reloj de la placa |
| `energia.c` | Batería (CW2017) y si está cargando |
| `red.c`, `redes.c`, `contenido.c` | Wifi a ratos, elegir red, peticiones firmadas y lo que se baja por su hash |
| `ajustes.c` | Identidad, redes y ajustes, en la NVS. Nunca en la tarjeta |
| `guardado.c` | El registro de operaciones en flash. No depende de la tarjeta |
| `tarjeta.c`, `repasos_sd.c` | La microSD y las respuestas de los tests |
| `libroteca.c`, `epub.c`, `tapa.c` | Los libros: de EPUB a texto, y la portada a 1 bit |
| `librospi.c` | Los que se suben al panel: bajarlos a la tarjeta y quitar los que ya no estén |
| `actualiza.c`, `relevo.c` | Bajar una versión nueva y cambiarse por ella |
| `selector.c` | Volver a la fábrica con una tecla |
| `consolapantalla.c` | La pantalla por el puerto serie, si el panel no contesta |

### Tres cosas que conviene saber

* **La tabla de particiones es la de fábrica.** El registro del aparato va en `spiffs` y lo que baja
  de la Pi en `coredump`, las dos en crudo, porque no hay otro sitio sin cambiar la tabla.
* **La forma de onda es la que trae grabada el panel.** Las del fabricante serían más rápidas, pero
  no se pueden publicar ([`TERCEROS.md`](../../TERCEROS.md)).
* **De la tarjeta solo se escribe en `/nitr0s`.** Los libros, en `/Pushed Books`, solo se leen, y
  una tarjeta que no se pueda montar no se formatea.

Lo medido en la placa está en el [dossier de hardware](../../diseno/dossier-hardware.md).

## Revisarlo sin el aparato

```sh
firmware/esp32/comprobar-sintaxis.sh     # sin ESP-IDF: ¿es C válido?
cd firmware && make                      # botones, reloj, EPUB, portadas y el giro del lienzo
cd firmware/esp32/nitr0s && idf.py set-target esp32s3 && idf.py build
```

La imagen ocupa unos 1,4 MB de los 2,5 que tiene cada copia.
