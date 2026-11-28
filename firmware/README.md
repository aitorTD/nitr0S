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
| `nucleo/vista.c` — árbol de vista, conjunto cerrado de 12 nodos, validación | hecho |
| `nucleo/fuente.c` — UTF-8, glifos de mapa de bits, recorte con elipsis | hecho |
| `nucleo/render.c` — árbol de vista → lienzo, con la maqueta como datos | hecho |
| `nucleo/maquetas.c` — **tres propuestas** para la fase visual | hecho, **ninguna aprobada** |
| `sim/` — simulador y salida PBM | hecho |
| `nucleo/lanzador.c` — pila de pantallas, presupuestos, cuarentena, arena | hecho |
| `apps/` — **las tres apps de v1**: Listas, Tests y Estado | hechas contra un almacén de mentira |
| `sim/guion.c` — ejecuta el lanzador con un guion de pulsaciones | hecho |
| `pruebas/` — 97 del núcleo y 12.710 del árbitro, más la cruzada y la de extremo a extremo | en verde |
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
| Capa de abstracción de hardware, panel | pendiente, necesita el aparato |
| Capa de abstracción de hardware, panel, sueño | pendiente, necesita el aparato |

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

## La tipografía es un marcador de posición

`fuente_cuerpo.c` y `fuente_titulo.c` están **generados** por
`herramientas/genfuente` a partir de DejaVu, y **no son una propuesta visual**:
la familia, los pesos y los tamaños son decisiones del autor (§12.2). Cambiarlos
es regenerar esos ficheros, sin tocar el renderizador:

```sh
go run ../herramientas/genfuente -ttf <tu-fuente.ttf> -px 18 \
  -nombre n0_fuente_cuerpo -salida nucleo/fuente_cuerpo.c
```

Cuesta unos 4 KB de flash a 18 px y 6 KB a 26 px, con 119 glifos que incluyen
la cobertura obligatoria del español: acentos, `ñ`, `¿` y `¡`.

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

## El aparato en el navegador

`make wasm` compila **el mismo núcleo** —gfx, árbol de vista, fuentes,
renderizador, lanzador, árbitro, almacén y las tres apps— a WebAssembly, y
`wasm/aparato.html` lo hospeda **a pantalla completa y táctil**, sin un solo
adorno alrededor: lo que se ve es el framebuffer real de 480×800 y 1 bit.

### Llena la pantalla del móvil

El **ancho** es siempre el del panel (480), para que el texto salga al mismo
tamaño relativo y el diseño sea el mismo. El **alto** lo dice el móvil al
arrancar: se estira hasta la proporción de la pantalla, descontando lo que el
sistema se queda para la isla dinámica y el indicador de inicio. Así no hay
bandas negras, y lo único que cambia es **cuántas filas caben** — el reparto
lo calcula el mismo renderizador de siempre, con el mismo
`n0_filas_por_pagina`.

En apaisado, que no es la orientación del aparato, se queda en los 800 del
panel y se ve centrado.

### Gestos: la parte que SÍ es del móvil

El Xteink tiene cuatro botones y una barra que dice qué hace cada uno. En el
móvil no hay botones, así que **no se pinta la barra** (`sin_barra` en la
maqueta, que las maquetas del aparato dejan siempre en falso) y las acciones
se hacen sobre lo que se ve:

| Gesto | Acción |
| --- | --- |
| Tocar una fila | Elegirla: marcar, abrir, empezar, responder |
| Tocar el cuerpo | Elegir, en pantallas sin lista (p. ej. «Reintentar») |
| Mantener pulsado | Elegir largo |
| Deslizar a la derecha | Atrás |
| Arrastrar hacia arriba | Página siguiente |
| Arrastrar hacia abajo | Página anterior, o **actualizar** si ya está en la primera |

Lo que **no** cambia es a dónde van a parar. En todo el proyecto solo existen
cuatro acciones semánticas —anterior, siguiente, elegir, atrás— y son las
mismas que el aparato recibirá por sus botones: el gesto es la entrada, la
acción y lo que hace cada pantalla son idénticas.

Ninguna se queda sin gesto. «Arriba» y «abajo» sobran porque se toca la fila
directamente, y «dormir» no tiene sentido en un móvil, que se apaga solo: en
la pantalla de inicio, deslizar hacia atrás no hace nada.

Tocar una fila **no es un invento del móvil**: el núcleo tiene `N0_EV_FILA`
porque la selección directa ya estaba prevista como plan B, el lanzador y las
tres apps la tratan igual venga de donde venga, y en el aparato el mismo
evento lo produce la navegación con los botones.

Y lo que decide si un gesto hace algo lo dice **el firmware, no JavaScript**:
si esta pantalla tiene «atrás», en qué página va la lista, dónde empieza cada
fila. Deslizar hacia atrás donde no hay atrás no hace nada porque el firmware
dice que no lo hay, no porque la página lleve una lista escrita a mano.

**Las zonas de la barra las dice el firmware**, no se inventan en JavaScript:
la página pregunta al núcleo cuántas acciones tiene la pantalla actual y
cuáles son. Así tocar donde pone «Marcar» hace lo que pone, y sigue
cuadrando cuando la maqueta cambie.

Y el arrastre aprovecha una regla que ya existía: el núcleo **agrupa** las
pulsaciones en vez de descartarlas, así que un arrastre largo es un salto de
N filas y **un** repintado, igual que cinco pulsaciones rápidas en el aparato.

No es una reimplementación parecida: **son los mismos ficheros `.c`** que se
compilan para el simulador y que irán en el Xteink. Si una pantalla cambia en
el aparato, cambia en el móvil, porque es el mismo código.

No hace falta Emscripten. El núcleo no toca el sistema operativo —no abre
ficheros, no reserva memoria, no mira el reloj por su cuenta—, así que lo único
que le falta en un navegador son unas 200 líneas de `wasm/libc.c` y tres
cabeceras que declaran exactamente lo que usa. El módulo entero pesa **55 KB**,
fuentes incluidas.

Lo que entra por la costura, igual que en el aparato entrará por la capa de
hardware: el reloj lo da JavaScript, y la red la dará `fetch`.

**El móvil es OTRO aparato, no una copia del mismo.** Tiene su propio
`device_id` y su propio registro de operaciones, y sincronizará como cualquier
otro cliente. Dos clientes con el mismo identificador generarían operaciones
distintas con el mismo `op_id` y corromperían el registro: la duplicación tenía
que ser de comportamiento, no de identidad.

### Sincroniza, y lo hace sin sacar el formato de C

El ciclo de `nucleo/sinc.c` es síncrono y `fetch` no lo es, así que el ciclo va
**partido por el transporte**: `n0_sinc_preparar` deja el sobre firmado,
JavaScript lo manda, y `n0_sinc_respuesta` lo verifica y lo fusiona. El formato
del sobre y el HMAC siguen estando **solo en C**, y el ciclo síncrono del
simulador es ahora esas dos mitades con el transporte en medio: no hay dos
copias que puedan separarse.

El móvil se sirve desde la Pi en `/aparato/`, **detrás de la misma sesión de
consola**, y pide sus credenciales a `/aparato/credenciales`. Quien puede
entrar en la consola puede dar de alta un cliente, que en un sistema de un solo
usuario es exactamente el criterio correcto.

Sincroniza al abrir, cada dos minutos, al volver a la pestaña, y cuando se
pulsa «Sincronizar» en la app de Estado: la app levanta una bandera, JavaScript
pone la red. La app no sabe nada de sobres ni de `fetch`.

`pruebas/e2e_movil.sh` lo comprueba entero: levanta un servidor limpio, escribe
tres ítems desde la consola web, carga el móvil, y verifica **en los píxeles**
que la lista llegó.

### Se instala en la pantalla de inicio y abre sin red

El aparato de verdad es offline-first: guarda en su tarjeta y sincroniza
cuando puede. Una versión web que se quedara en blanco sin cobertura no sería
el mismo aparato, sería una página que lo imita cuando hay wifi. Así que
`/aparato/` trae **manifiesto, iconos y trabajador de servicio**: se añade a
la pantalla de inicio, abre a pantalla completa sin barra de navegador, y
arranca sin red con lo último que tenía.

La regla del trabajador es corta: el armazón —página, `.wasm`, iconos— se
sirve de la caché y se refresca por detrás; **todo lo que sean datos o
identidad va siempre a la red y no se guarda nunca**. Servir operaciones
viejas como si fueran de ahora sería mentir sobre el estado de la
sincronización, que es justo lo que la app de Estado existe para no hacer.

Servir de la caché tiene una consecuencia que hay que decir: **un despliegue
nuevo no se usa hasta la siguiente apertura**. Que eso pasara en silencio
sería estar usando una versión vieja sin saberlo, así que al arrancar la
página compara los bytes con los que arrancó con los que haya quedado en la
caché y, si no coinciden, avisa: «hay una versión nueva; ciérrala y vuelve a
abrirla». No se recarga sola, que podría pasar en mitad de un test a medio
responder.

El icono es el propio aparato —un panel vertical con sus filas y su barra de
selección invertida— y no un logotipo: la fase visual está sin hacer, y
dibujar una marca ahora sería decidirla por la puerta de atrás.

Las pruebas de `servidor/internal/consola/aparato_test.go` comprueban contra
el directorio de verdad que **el armazón entero se sirve**, con sus tipos de
contenido, que el trabajador se sirve sin caché de navegador —si se guardara,
un despliegue no llegaría nunca al móvil—, que todo lo que el manifiesto y el
trabajador prometen existe, y que nada de ello se sirve sin sesión.

### El `.wasm` está en el repositorio a propósito

Es salida de compilación, que normalmente no se versiona. Está porque el
despliegue a la Pi lo copia tal cual y así **no hace falta un compilador de C
en la máquina desde la que se despliega** — que en Windows no lo hay. `make
wasm` lo regenera, y `desplegar.sh` lo recompila solo si encuentra `clang`.
