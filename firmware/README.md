# Núcleo y simulador de nitr0S

El núcleo en C que acabará en el aparato, y un simulador de escritorio que lo
ejecuta tal cual y lo saca a ficheros de 480×800 y 1 bit.

Que sea **el mismo código** es el punto entero: §12.3 del brief pide revisar las
propuestas visuales «con el mismo renderizador que acabará en el aparato, no con
una maqueta que luego no se parece».

## Qué hay

| Parte | Estado |
| --- | --- |
| `nucleo/gfx.c` — lienzo de 1 bit, recorte, invertir | hecho |
| `nucleo/vista.c` — árbol de vista, conjunto cerrado de 17 nodos, validación | hecho |
| `nucleo/fuente.c` — UTF-8, glifos de mapa de bits, recorte con elipsis | hecho |
| `nucleo/render.c` — árbol de vista → lienzo, con la maqueta como datos | hecho |
| `nucleo/maquetas.c` — los **ocho temas**, como datos | hecho |
| `nucleo/teclado.c` — la rejilla de escribir y la máquina de entrada | escrito, **sin probar en el aparato** |
| `sim/` — simulador y salida PBM | hecho |
| `nucleo/lanzador.c` — pila de pantallas, presupuestos, cuarentena, arena | hecho |
| `apps/` — **las tres apps de v1**: Listas, Tests y Estado | hechas contra un almacén de mentira |
| `sim/guion.c` — ejecuta el lanzador con un guion de pulsaciones | hecho |
| `pruebas/` — 532 del núcleo y 12.710 del árbitro, más la cruzada y la de extremo a extremo | en verde |
| `nucleo/opfmt.c` — codificación canónica, **los mismos bytes que el servidor** | hecha |
| `nucleo/fusion.c` — motor de fusión con las mismas reglas que el servidor | hecho |
| **Prueba cruzada**: C y Go fusionan el mismo registro y convergen | **en verde** |
| `nucleo/almacen.c` — la API de datos de las apps, sobre el registro | hecha |
| **Las apps corren sobre el almacén de verdad**, no sobre uno de mentira | hecho |
| `nucleo/sha256.c` — SHA-256 y HMAC, contra los vectores de FIPS y RFC 4231 | hecho |
| `nucleo/sinc.c` — el sobre y el ciclo de sincronización | hecho |
| **Sincronización de extremo a extremo contra el servidor de verdad** | **en verde** |
| `nucleo/arbitro.c` — el único autorizado a dormir | hecho |
| **Pruebas exhaustivas de la máquina de estados del árbitro** | **en verde** |
| `esp32/` — panel, botones, reloj, batería, wifi, tarjeta y sueño | hecho, en el aparato |

## Usar

```sh
make                     # compila todo y pasa las pruebas y la cruzada
make arbitro             # 4000 secuencias aleatorias contra el invariante de sueño
make e2e                 # levanta un servidor de verdad y sincroniza contra él
./nitr0sim .             # un .pbm por maqueta y pantalla, para la fase visual
./nitr0sim . -guion      # ejecuta las apps de verdad con un guion de pulsaciones
go run ../herramientas/pbm2png -escala 2 *.pbm
```

Para regenerar el material de la prueba cruzada, desde `servidor/`:

```sh
NITR0S_FIXTURE=$PWD/../firmware/pruebas/datos go test ./internal/merge/ -run Fixture
```

## La tipografía

Desde el 16-12-2026 el aparato va entero en **JetBrains Mono**, que es lo que
pide la maqueta de la pantalla principal: ahí todo —el reloj, la temperatura,
los rótulos, las filas de recordatorios y los nombres de las apps— es
monoespaciada, y hasta entonces el aparato pintaba DejaVu, que era un marcador
de posición. Inter se queda donde la maqueta la usa de verdad, que es la
consola web, no el aparato.

| Fichero | Peso | Tamaño | Para qué |
|---|---|---|---|
| `fuente_pequena.c` | Medium | 16 px | rótulos, valores de fila, barra de acciones, rejilla |
| `fuente_cuerpo.c` | Regular | 22 px | el texto de las filas |
| `fuente_titulo.c` | Bold | 30 px | el titular de cada pantalla y la temperatura |
| `fuente_reloj.c` | Bold | 62 px | **solo** el reloj del tablero; 13 glifos |
| `fuente_logo.c` | Bold | 20 px | **solo** la palabra «nitr0S»; 6 glifos |

Los demás temas, menos Noche, traen las suyas, veintidós tablas juntas en
`fuente_temas.c`. Esas las genera `herramientas/gentemas.py`; ver
[la línea de diseño](../diseno/linea-de-diseno.md#temas).

Los cinco de la tabla están **generados** por `herramientas/genfuente`, así que cambiar de
familia o de tamaño es regenerarlos, sin tocar el renderizador:

```sh
go run ../herramientas/genfuente -ttf <tu-fuente.ttf> -px 22 \
  -nombre n0_fuente_cuerpo -salida nucleo/fuente_cuerpo.c
```

Cuesta unos 3 KB de flash a 16 px y 6,5 KB a 30 px, con 120 glifos que incluyen
la cobertura obligatoria del español: acentos, `ñ`, `¿` y `¡`. Las dos de
cobertura reducida (`-runas`) cuestan 2 KB y 250 bytes.

El logotipo **no** va en Geist Pixel, aunque la maqueta pida una tipografía de
píxeles ahí. Su rejilla de píxeles cae en 1000/38 unidades por em, así que solo
sale limpia a 26 px y múltiplos, que a esa altura de la franja de estado es
demasiado grande; y su cero lleva barra, que choca con el cero con punto del
resto de la pantalla. La marca va en el mismo palo que todo lo demás, un peso
por encima, que es lo que la distingue.

## Lo que el núcleo exige y no se puede saltar

Son las propiedades de la sección 13 del brief convertidas en comprobaciones, y
el renderizador **se niega a pintar** un árbol que las incumpla:

* Un estado vacío sin «qué hacer» no es un estado vacío diseñado.
* Un error sin «qué puede hacer el usuario», tampoco.
* Ninguna pantalla puede presentar cero acciones posibles.
* Siempre hay vuelta atrás.
* El árbol tiene un tope de 256 nodos y pasarse se detecta, no corrompe memoria.

## Lo que el lanzador garantiza

* **Un error devuelto y un plazo agotado se tratan igual**: deja la app, pinta
  una pantalla legible con el código y la app culpable, y el sistema sigue.
* **Nunca se devuelve un lienzo sin pintar.** Si la app falla, o devuelve un
  árbol inválido, o la pila está vacía, se pinta la pantalla de error, que
  cumple las mismas reglas que el núcleo exige a las apps.
* **Cuarentena a los dos fallos consecutivos**, y «consecutivos» significa sin
  una sesión terminada limpiamente en medio. La cuarentena de una app no toca
  a las demás.
* **Desenrollar no pregunta y no puede fallar**: vacía la pila y libera los
  cerrojos de vigilia, que son del sistema y nunca de la app. Un fallo de app
  no puede impedir dormir.
* **La arena es del sistema** y se tira entera al abandonar la app, que es lo
  que hace que matarla sea recuperable en vez de una fuga.
* **Una capacidad desconocida o un `api_required` fuera de rango se rechazan al
  CARGAR**, no al llamar.

## Por qué existe la prueba cruzada

El servidor fusiona en Go y el aparato en C. Son **dos implementaciones
distintas de las mismas reglas**, y nada obliga a que coincidan salvo que se
compruebe. `make cruzado` coge el registro que generó el servidor, lo fusiona
con el núcleo, y exige que el volcado del estado sea **idéntico carácter por
carácter**, conflictos y motivos incluidos.

El registro de prueba lleva a propósito los casos que separan una
implementación correcta de una que lo parece: empates de versión que gana el
aparato, un borrado que sobrevive a que se edite otro campo, una resurrección
explícita, una creación del asistente que no puede perder, ediciones sucesivas
del mismo autor que **no** son conflictos, y texto con acentos y `ñ`.

Si esta prueba se rompe, la sincronización está rota de una forma que en
producción no se nota hasta meses después, cuando ya hay historial que perder.

## Presupuesto de memoria

El simulador corre en un portátil, así que nada impide escribir estructuras
enormes sin enterarse. Por eso hay un tope comprobado:

```
memoria: fusión 36912 B, lanzador 856 B, vista 10248 B, framebuffer 48000 B
```

Existe porque ya pasó: el estado fusionado guardaba el valor de cada campo en
línea, con el tope de 4 KB que admite una operación, y ocupaba **3,6 MB** —
imposible en un ESP32-S3, que tiene 512 KB de SRAM. Lo encontró un segfault en
las pruebas, no una revisión. Ahora los valores viven en un almacén aparte que
pone quien llama, y el tope se comprueba en cada ejecución.

## La prueba de extremo a extremo

`make e2e` hace el camino entero, sin atajos:

1. Compila y arranca el servidor en Go con una base de datos limpia.
2. Da de alta un aparato y escribe su `provision.json`.
3. **Entra en la consola web y crea tres ítems**, con `curl`, como lo haría una
   persona con un navegador.
4. El simulador lee ese `provision.json`, crea dos ítems propios, y sincroniza:
   sube los suyos y baja los de la consola, con el sobre firmado con HMAC.
5. Comprueba que un segundo ciclo no duplica nada.
6. Comprueba que un sobre con firma mala da **401 con la hora del servidor
   dentro**, que es el camino de recuperación por desvío de reloj.
7. Y vuelve a la consola a comprobar que **lo que escribió el aparato aparece
   allí**.

Y después, el **recorrido completo** (`-completo`): las tres apps, el lanzador,
el árbitro y la sincronización **en una sola ejecución**. El autor abre Listas y
está vacía; entra en Estado y pulsa Sincronizar; vuelve a Listas y ya están los
ítems de la consola; marca uno, lo que escribe en el registro de salida; vuelve
a sincronizar y la marca sube; y al terminar el árbitro decide dormir.

Eso es lo que pide la Puerta 1, y hasta aquí las apps se probaban en un sitio y
la sincronización en otro.

Es decir: consola → servidor → aparato → servidor → consola, con las dos
implementaciones hablando por HTTP.

## El árbitro de sueño

Es el **único componente autorizado a dormir**. Nada más en el sistema llama a
dormir: todo lo demás **pide estar despierto, con nombre y con caducidad**.

No existe forma de pedir un cerrojo eterno. Un cerrojo sin caducidad es un
aparato que no duerme, y «el aparato se quedó sin batería porque nunca durmió»
es el modo de fallo que el brief señala como más probable.

Lo que garantiza, comprobado con **4000 secuencias aleatorias** de peticiones,
sueltas y saltos de reloj:

* **Pasado el techo del despertar se duerme a la fuerza**, haya los cerrojos
  que haya. Esa línea es el invariante.
* **Un sueño forzado siempre nombra a un culpable.** Si no queda ningún cerrojo
  vivo, se culpa a quien dejó caducar el suyo: soltar un cerrojo es devolverlo,
  dejarlo caducar es que el sistema tuvo que quitárselo.
* **Abandonar una app le quita sus cerrojos**, sin esperar a que caduquen. Es
  lo que hace cierto que un fallo de app nunca pueda impedir dormir.
* **El IMU está racionado** y el botón nunca: una pulsación ignorada es
  indistinguible de un aparato muerto.
* **Por debajo del suelo de batería no se enciende la radio**, y cargando el
  suelo baja.
* **Al quinto fallo seguido de sincronización, espera creciente** acotada a una
  hora, en vez de otro reintento.
