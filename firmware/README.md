# El firmware

El núcleo en C, las apps, un simulador de escritorio y lo que es propio del ESP32-S3. El
simulador ejecuta **el mismo código** que el aparato y saca cada pantalla a un fichero de
480×800 y 1 bit: lo que se ve en el ordenador es lo que saldrá en la tinta.

| Carpeta | Qué hay |
| --- | --- |
| `nucleo/` | Todo lo que no depende del aparato. C11 sin bibliotecas de fuera |
| `apps/` | Las apps. La lista, y su orden, están en `registro.c` |
| `sim/` | El simulador: pantallas sueltas, un guion de pulsaciones y la sincronización de verdad |
| `pruebas/` | Las pruebas y sus datos |
| `esp32/` | Panel, botones, reloj, batería, wifi, tarjeta y sueño. Tiene [su propio documento](esp32/README.md) |

## Usarlo

Hace falta un compilador de C y `make`; Python 3 para una comprobación y Go para ver las capturas.

```sh
make                          # compila el simulador y pasa todas las pruebas
make e2e                      # levanta el servidor de verdad y sincroniza contra él
make consola M=tareas         # una pantalla en bloques de texto, como la saca el puerto serie

mkdir -p /tmp/pantallas
./nitr0sim /tmp/pantallas              # las pantallas de muestra en los diez temas
./nitr0sim /tmp/pantallas -guion 6     # recorre las apps pulsando teclas, en el tema 6

cd ../herramientas/pbm2png
go run . -escala 2 /tmp/pantallas/*.pbm      # a PNG, para mirarlas
```

Los temas, por su número: 0 nitr0S, 1 Limpio, 2 Papel, 3 Clásico, 4 Cupertino, 5 Windows 95,
6 Outer Wilds, 7 Abisal, 8 Vinilo y 9 Alhambra.

## Cómo está hecho

**Una app no dibuja: describe.** Devuelve un árbol de nodos (pantalla, lista, fila, barra,
estado vacío…) y `render.c` lo convierte en píxeles con las medidas y las letras del tema. Por
eso ninguna app sabe qué tema hay puesto. El conjunto de nodos es cerrado y está en `vista.h`.

| Fichero | Qué hace |
| --- | --- |
| `vista.c`, `render.c`, `gfx.c` | El árbol, su validación y el dibujo en un lienzo de 1 bit |
| `maquetas.c` | Los diez temas, como tablas de datos |
| `cielo.c`, `mar.c`, `surcos.c`, `patio.c`, `logo.c` | Los paisajes de Outer Wilds y Abisal, el disco de Vinilo, los adornos y el patio de Alhambra, y el logotipo |
| `lanzador.c` | La pila de pantallas, los plazos de cada app y la cuarentena |
| `almacen.c`, `opfmt.c`, `fusion.c` | Los datos: se guardan operaciones y se fusionan por campo |
| `sinc.c`, `sha256.c` | El sobre firmado y el ciclo de sincronización |
| `arbitro.c`, `agenda.c` | Cuándo se duerme y cuándo se busca red |
| `teclas.c`, `teclado.c`, `palabras.c` | Qué hace cada tecla, el teclado y las palabras que sugiere |
| `banco.c`, `planificador.c`, `repasos.c` | Los tests y cuándo vuelve a tocar cada pregunta |
| `lectura.c` | Componer la página de un libro |

### Lo que el renderizador se niega a pintar

* Un estado vacío que no diga qué hacer, o un error sin salida.
* Una pantalla sin ninguna acción posible.
* Un árbol de más de 256 nodos. Se detecta; no corrompe memoria.

Si una app devuelve algo así, sale una pantalla de error con su nombre, y el sistema sigue.

### Lo que garantiza el lanzador

* **Un error y un plazo agotado se tratan igual:** se deja la app y se pinta qué ha pasado.
* **A los dos fallos seguidos, cuarentena** para esa app. Las demás no se enteran.
* **Cerrar una app no puede fallar.** Su memoria y sus permisos para seguir despierto son del
  sistema, y se los quita.
* **Lo que no cuadra se rechaza al cargar**, no al llamar: una capacidad desconocida o una
  versión de la API que no toca.

### El árbitro de sueño

Es **el único código que puede dormir el aparato**. Los demás piden seguir despiertos con
nombre y caducidad; nadie puede pedirlo para siempre. Pasado el tope se duerme igual y queda
apuntado quién lo estaba impidiendo. Se prueba con 4 000 secuencias al azar de peticiones,
sueltas y saltos de reloj.

Con la batería baja no se enciende la radio, y si la Pi no contesta los intentos se van
espaciando hasta uno por hora.

## La prueba cruzada

El servidor fusiona en Go y el aparato en C: son dos implementaciones de las mismas reglas.
`make cruzado` coge un registro generado por el servidor, lo fusiona en C y exige que el estado
sea **idéntico carácter a carácter**, conflictos incluidos. Si se rompe, la sincronización está
rota de una forma que en uso real tardaría meses en notarse.

Para volver a generar el material, desde `servidor/`:

```sh
NITR0S_FIXTURE=$PWD/../firmware/pruebas/datos go test ./internal/merge/ -run Fixture
```

`make e2e` hace el camino entero por HTTP: escribe en la consola web, sincroniza el simulador,
marca algo en él, vuelve a sincronizar y comprueba que aparece en la consola. También que un
segundo ciclo no duplica nada y que una firma mala recibe un 401 con la hora del servidor.

## Las letras

Son tablas de mapa de bits generadas: a 1 bit no hay suavizado, así que cada tamaño se rasteriza
aparte. **Ninguna se edita a mano.** Las originales están en `crudo/`, legibles, y no se compilan:
lo que lleva el firmware es lo mismo comprimido, en `nucleo/fuentes_datos.c`.

| En `crudo/` | Letra | Se generan con |
| --- | --- | --- |
| `fuente_pequena`, `cuerpo`, `titulo`, `reloj`, `pila` | JetBrains Mono | `herramientas/genfuente` |
| `fuente_fuerte` | Space Grotesk | `herramientas/genfuente` |
| `fuente_mes`, `mes_titulo` | Inter | `herramientas/genfuente` |
| `fuente_contador` | Big Shoulders | `herramientas/genfuente` |
| `fuente_lectura` | Literata, en cuatro tamaños | `herramientas/genlectura.py` |
| `fuente_temas` | Las de los otros temas | `herramientas/gentemas.py` |
| `fuente_aviso` | La grande de los recordatorios, una por familia | `herramientas/genaviso.py` |
| `fuente_propuesta`, `fuente_mar` | El logotipo y las del rediseño de los temas | Se quedan como están: su generador no está en el repositorio |

```sh
cd herramientas
go run ./genfuente -ttf <tu-fuente.ttf> -px 22 -nombre n0_fuente_cuerpo \
  -salida ../firmware/crudo/fuente_cuerpo.c
python3 prensa.py
```

`prensa.py` comprime también los dibujos de Abisal y Alhambra y las palabras del teclado, y va
detrás de cualquiera de los generadores. En el aparato lo abre `nucleo/prensado.c` la primera vez
que hace falta: cada letra se queda abierta en la PSRAM.

Las licencias, en [`TERCEROS.md`](../TERCEROS.md).

## La memoria

En un portátil nada impide escribir una estructura enorme sin enterarse, así que las pruebas
miden las grandes y fallan si se pasan de su tope:

```
memoria: fusión 190016 B, lanzador 1832 B, vista 12368 B, framebuffer 48000 B
```

En el aparato, la fusión y el registro van en los 8 MB de PSRAM; el lienzo, en la memoria interna.

## Añadir una app

1. Su fichero en `apps/`, con sus funciones y su ficha (`n0_ficha_t`), que es lo que enseña la
   App Store.
2. Su línea en `apps/registro.c`, **al final**: el orden que elige cada uno se guarda por ese número.
3. Su fichero en `Makefile` y en `esp32/nitr0s/main/CMakeLists.txt`.
4. `python3 herramientas/capturas.py` y `python3 herramientas/catalogo.py`, para la captura de su
   ficha y para que el panel web la conozca.

Lo que hace cada una está en [las apps](../diseno/las-ocho-apps.md), y cómo se ven, en
[la línea de diseño](../diseno/linea-de-diseno.md).

## Publicar una versión

1. El número, en `VERSION`.
2. Lo que trae, en `servidor/internal/versiones/versiones.json`, la primera de la lista. De ahí sale
   la página *Versiones* del panel y las *Notas del parche* del aparato.
3. `python3 herramientas/cambios.py`, que lo copia al firmware (`make catalogo` avisa si falta).
4. Desplegar el panel antes de publicar el firmware: es el panel quien anuncia las notas de la
   versión que aún no se ha instalado.
