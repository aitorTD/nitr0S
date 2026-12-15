# Cuando llegues a casa y enchufes el aparato

El guion de la sesión. Está escrito para seguirse de arriba abajo sin pensar,
porque pensar delante del aparato enchufado es cuando se cometen los errores
que cuestan un viaje.

**Primero lo importante: el aparato está ahora mismo arrancando NUESTRO
diagnóstico, no el firmware de fábrica.** Lleva así desde las 14:02 del 15 de
diciembre. No duerme, así que está gastando batería, y la pantalla sigue
congelada en lo último que pintó fábrica porque la tinta electrónica retiene y
nuestro firmware no pinta nada.

Eso no es un fallo: es exactamente lo que se escribió. Y se deshace con un
fichero de 8 KB.

---

## 0. Antes de enchufar nada

```sh
cd ~/ruta/donde/tengas/nitr0S    # la tuya; esto NO es copiable
git pull
```

Esto va primero y va solo, porque el 15 de diciembre se grabó una compilación
vieja justo por saltárselo: la ruta de ejemplo del mensaje anterior se pegó
tal cual, el `cd` falló, el `git pull` nunca llegó a correr y nada lo dijo.

Comprueba que ha entrado lo de hoy:

```sh
git log --oneline -1
ls herramientas/aparato.sh        # tiene que existir
```

Y carga ESP-IDF en ESTA terminal (es por terminal, no por máquina):

```sh
. ~/esp/esp-idf/export.sh
idf.py --version                  # si esto no contesta, lo demás tampoco
```

---

## 1. Enchufa y mira qué hay

```sh
herramientas/aparato.sh estado
```

Dice el puerto, el chip, la flash, **qué ranura arranca** y si la marcha atrás
está en su sitio. Es solo lectura: no escribe nada.

Lo que tiene que salir ahora: `-> arranca app1 (NUESTRO firmware)`.

> Si no aparece ningún puerto, lee lo que imprime: con el firmware de fábrica
> corriendo el USB monta la tarjeta y **no hay puerto serie** (dossier F-18).
> Con el nuestro el puerto está siempre, así que ahora mismo tiene que haberlo.

---

## 2. Decide qué quieres hacer en esta sesión

Hay dos caminos y conviene elegir antes de enchufar, no durante.

### Camino A — volver a fábrica y usar el aparato

```sh
herramientas/aparato.sh fabrica
```

Escribe los 8 KB del respaldo en `0xe000`. Desenchufa, vuelve a enchufar, y
arranca el firmware de fábrica. **`app0` no se toca: nunca se tocó, y por eso
esto funciona.**

La señal de que ha ido bien es que el puerto serie desaparece y se monta la
tarjeta.

### Camino B — seguir buscando el mapa de patas

Es lo que bloquea el panel. Ve a la sección 3.

### Camino C — grabar nitr0S y verlo funcionar, sin panel

**Esto es nuevo y es lo que yo haría primero.** El firmware de nitr0S para el
aparato ya está escrito entero menos el driver del panel, y mientras no haya
mapa de patas **saca las pantallas por el puerto serie** en vez de por la
tinta: el mismo renderizador, la misma tipografía, las mismas maquetas y los
datos de verdad bajados del servidor.

**Ya está compilado con ESP-IDF v6.1 de verdad, no solo revisado.** La
compilación enlaza, son 1 078 972 bytes de imagen y deja 90 678 bytes de
memoria libres. Un solo comando hace las dos cosas:

```sh
herramientas/aparato.sh nitr0s          # compila y graba en app1
```

o a mano, si prefieres ver cada paso:

```sh
cd firmware/esp32/nitr0s
idf.py set-target esp32s3
idf.py build
```

Se graba en `app1`, con el mismo interruptor de `otadata` (sección 3.2). La
primera vez pedirá por la consola el `device_id`, el secreto, el wifi y la URL
del servidor; eso se guarda en NVS, **no en la tarjeta**, y no vuelve a
preguntarlo.

**Las dos líneas que hay que mirar en el arranque**, porque la memoria va
justa y es lo único que no se ha podido probar sin el aparato:

```
nitr0s: arranque: encendido, 90678 B de montón
nitr0s: montón: 41234 libres, mínimo histórico 38120
```

La segunda sale después de cada sincronización, y ese «mínimo histórico» es el
suelo del momento más caro de todo el firmware: radio y TLS a la vez. Si
aparece por debajo de unos 10 000, o si ves `sin memoria para el lienzo`,
dímelo con el número: significa que hay que bajar otra cosa, y el sitio por
donde se baja está escrito en `firmware/esp32/README.md`.

Lo que verás por la consola en cada refresco: la pantalla en bloques de 8×16,
para mirarla de un vistazo, y además la pantalla exacta en base64. Para verla
como imagen:

```sh
herramientas/aparato.sh consola | tee sesion.txt
herramientas/pantalla.py sesion.txt
open pantalla-01.pbm
```

El PBM que sale de ahí es **byte a byte el mismo** que escribe el simulador
para esa pantalla: está comprobado de ida y vuelta, no es una aproximación.

Los botones sí funcionan en este camino: cuelgan de GPIO5 por la escalera de
resistencias y eso ya está medido. Así que puedes navegar el aparato de verdad
—Compra, Tareas, Ajustes, sincronizar— mirando la consola.

Puedes hacer B o C y terminar con A: son quince segundos.

---

## 3. La sesión de verdad: encontrar el panel

### 3.1 Primero, lo que no necesita el aparato

Esto se puede correr **ahora mismo, sin enchufar nada**, y si sale bien ahorra
la parte arriesgada:

```sh
python3 herramientas/mapa-de-patas.py ~/Desktop/nitr0S-respaldo-flash/flash-completa.bin
```

Busca dentro del firmware de fábrica los sitios donde un número de pata
sobrevive a la compilación: las direcciones de registro del IO_MUX, las
estructuras de configuración en `.rodata` y las máscaras de `gpio_config`.

Lee el apartado **«En qué queda»** del final. Si dice `NADA`, no ha
encontrado nada y lo dice en vez de inventarse un ganador —se probó contra un
binario conocido justo para que no lo hiciera—.

### 3.2 Graba el diagnóstico nuevo

Ya está en app1 el de ayer; el de hoy trae dos cosas que no tenía.

```sh
herramientas/aparato.sh diagnostico
```

Compila, dice de qué commit sale y cuánto mide, lo escribe en `app1` y luego
cambia el interruptor. Después:

```sh
herramientas/aparato.sh consola
```

Pulsa el reinicio del aparato: lo interesante se imprime al arrancar y este
firmware no repite.

### 3.3 Qué mirar en la salida, por orden

**a) `¿QUIÉN SUJETA CADA PATA?`** — esto es lo nuevo y es lo que decide si se
puede seguir. Enciende la resistencia interna del ESP32 (45 k, 73 µA, no
estropea nada) y mira quién gana:

| Sale | Quiere decir | Qué se puede hacer |
| --- | --- | --- |
| `LIBRE` | solo hay una resistencia sujetándola | **se puede usar como salida** |
| `NO TOCAR` | hay un transistor empujándola | es una salida de otro chip: para nosotros, entrada |
| `RARO` | cambió entre las dos medidas | repítelo |

Mira **solo las ocho candidatas: 11, 12, 13, 17, 18, 21, 38, 39.**

Esto es lo que faltaba para poder salir a buscar el panel. Encontrarlo exige
escribir en patas —pulsar su reset, hablarle por SPI— y hacerlo a ciegas sobre
ocho candidatas es la forma realista de romper esta unidad, que es la única
que hay. Con esta tabla deja de ser a ciegas.

**b) `I2C`** — ahora prueba **las 28 parejas en los dos sentidos**, no las
siete que había escritas a mano. Si algo contesta y son pocas direcciones, es
un chip de verdad. Si contestan 112, es el bus al aire y el programa ya lo
descarta solo.

**c) `BOTONES`** — ya se sabe la respuesta (GPIO5, canal 4 del ADC1); sirve de
comprobación de que el instrumento sigue midiendo bien.

### 3.4 Y al terminar

```sh
herramientas/aparato.sh fabrica
```

Déjalo de fábrica siempre que no vayas a seguir en el rato siguiente: nuestro
diagnóstico no duerme y se come la batería.

---

## Lo que NUNCA se hace

No son consejos. Cada una tiene su motivo y los tres primeros no tienen
vuelta:

* **Nunca `erase_flash`.** Borra el `nvs`, y ahí vive la calibración de radio
  de ESTA unidad. No se recupera del volcado de nadie más.
* **Nunca `espefuse burn_*`.** Cada bit va en un solo sentido. La unidad está
  limpia —ni uno quemado, dossier F-24— y el proyecto entero vive de eso.
* **Nunca actualizar el gestor de arranque.** Es el único fallo del que no se
  vuelve.
* **Nunca `idf.py flash`.** Escribe el gestor, la tabla de particiones y la
  aplicación en la ranura activa: las tres cosas prohibidas de una vez.
* **Nunca escribir en `app0`** mientras sea la única copia arrancable del
  firmware de fábrica.

`herramientas/aparato.sh` no hace ninguna de las cinco, y es la razón de que
exista: que la regla la cumpla el procedimiento y no la memoria.

---

## Si algo va mal

**El aparato no arranca y no hay puerto.** Mantén pulsado BOOT y enchufa: el
ESP32 entra en modo descarga por ROM, que no depende de nada que haya en la
flash. `DIS_DOWNLOAD_MODE` está a `False` (dossier F-24), así que esa puerta
está abierta y no se puede cerrar sola. Desde ahí:

```sh
esptool --port <puerto> write-flash 0xe000 ~/Desktop/nitr0S-respaldo-flash/otadata.bin
```

**No encuentro el respaldo.** `herramientas/otadata.py 0` genera el mismo
fichero: se comprobó que sale byte a byte igual al del aparato (seq 3, crc
`0xed4a5011`), y el programa se niega a escribir si algún día deja de cuadrar.

**Quiero saber qué arranca sin reiniciar a ciegas.**

```sh
esptool --port <puerto> read-flash 0xe000 0x2000 /tmp/ota.bin
python3 herramientas/otadata.py --leer /tmp/ota.bin
```

---

## Lo que viene después, cuando se sepan las patas

Por orden, y ninguno antes del anterior:

1. **El panel.** Un `esp_lcd` para el UC8279 de 480×800 a 1 bit, con el
   refresco parcial que esta unidad sí tiene (F-32). Es lo único que hace
   falta para que el núcleo que ya existe —y que ya corre en el simulador y en
   el navegador— pinte en la tinta.
2. **Los botones**, que ya están medidos: escalera de resistencias en GPIO5,
   canal 4 del ADC1, con los umbrales de fábrica (`adcBACK` 3580, `adcOK`
   2728, `adcUP` 1514, `adcDOWN` 0).
3. **El sueño**, que es del árbitro y ya está escrito y probado con 12 710
   comprobaciones. Aquí solo hay que conectarle el `esp_sleep`.
4. **La red y la sincronización**, que también están escritas: el mismo
   `sinc.c` que pasa la prueba cruzada contra el servidor.

Es decir: **lo que falta del firmware es la capa de abstracción de hardware, y
nada más.** Por eso el mapa de patas es lo que bloquea, y por eso toda la
sesión de hoy va de eso.
