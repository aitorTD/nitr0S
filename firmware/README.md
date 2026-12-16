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
| `nucleo/maquetas.c` — **tres propuestas** para la fase visual | hecho, **ninguna aprobada** |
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

Los cinco están **generados** por `herramientas/genfuente`, así que cambiar de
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

## El aparato en el móvil

`make wasm` compila **el mismo núcleo** —árbol de vista, lanzador, árbitro,
almacén, sincronización y las tres apps— a WebAssembly, y `wasm/aparato.html`
lo convierte en una aplicación de móvil: mismas pantallas, mismos textos,
mismos datos, pero pintadas con HTML y manejadas con el dedo.

No es una reimplementación parecida: **son los mismos ficheros `.c`** que se
compilan para el simulador y que irán en el Xteink. Si una pantalla cambia en
el aparato, cambia en el móvil, porque es el mismo código. Lo único que no
comparten es quién pinta.

### El segundo renderizador: HTML, no píxeles

Esto era un **emulador de píxeles**: el móvil pintaba el framebuffer de un bit
del e-ink en un lienzo. Se veía igual que el aparato y se usaba fatal — no
sabías en qué pantalla estabas, ni qué habías seleccionado, ni qué respuesta
habías marcado.

El diseño ya decía qué hacer, y decía justo lo contrario de lo que yo había
hecho: **un esquema de vista declarativo con dos renderizadores**, C para el
e-ink y HTML para lo demás, y rechaza expresamente el emulador píxel a píxel.
Copiar en un móvil las limitaciones de un panel de un bit no da fidelidad: da
una aplicación peor.

Así que el móvil pinta el **mismo árbol de vista** con HTML. El núcleo, el
lanzador, el árbitro, el almacén, la sincronización y las tres apps siguen
siendo los mismos ficheros `.c`; lo único que cambia es quién pinta.

Lo que eso trae, que un lienzo de un bit no podía dar:

* **Cabecera con el título, siempre.** «Compra», «Pregunta 2 de 10», «Estado».
* **Lo elegido se ve elegido**, y la opción marcada de un test se ve marcada
  antes de confirmarla.
* **La acción principal es un botón con el nombre que le da la app** —«Marcar»,
  «Empezar», «Responder», «Sincronizar»—, que es la que en el aparato lleva un
  botón físico.
* **Desplazamiento de verdad**: en el aparato una lista se pagina porque un
  e-ink no se desplaza; aquí la lista entera está en la pantalla.
* Tipografía del sistema, modo oscuro, zonas de toque de 50 px, roles de
  accesibilidad.

El árbol se lee nodo a nodo desde el wasm (`v_tipo`, `v_a`, `v_hijo`…) en vez
de serializarlo: así no hay un formato nuevo que mantener al día ni un segundo
sitio donde pueda desincronizarse del tipo.

### El estilo viene del aparato; la técnica, del móvil

Papel, tinta, ángulos rectos, versalitas monoespaciadas, sombra dura sin
difuminar y acuse de recibo por inversión. El móvil no se parece a un e-ink
por limitación —aquí hay millones de colores— sino **por familia**: es el
mismo aparato.

Lo que no se trae es la técnica. Los iconos no son manchas de un bit
ampliadas: son **trazos de SVG** escritos para esta pantalla, en una retícula
de 24 con grosor 1,8 y remates cuadrados, y viven dentro de `aparato.html`
como `<symbol>`. Cuando exista el Xteink habrá que componer los suyos a un
bit; entonces lo que se comparta será el dibujo, no los píxeles.

**Nada de esta página sale a la red para pintarse.** Ni tipografías de un CDN
ni imágenes de fondo: la aplicación promete abrirse sin cobertura, y una
promesa que depende de `fonts.googleapis.com` no es una promesa. Las letras
son las del sistema y el relieve del fondo son degradados repetidos.

### La portada, y qué pinta el armazón

La portada es lo único que pinta el armazón y no el árbol de vista, y la
frontera es la que tiene que ser: **solo lo que C no puede saber**. La hora la
da el móvil, la carga la da el móvil y el clima lo sirve la Pi.

Las aplicaciones de la rejilla **sí** salen del árbol: son la lista del
lanzador con otra forma. Tocar un icono hace exactamente lo que hacía tocar su
fila, y si mañana hay una app más aparece sola.

El medidor de carga es el del móvil y **solo se enseña donde el navegador lo
da** —Chrome en Android sí, Safari no—. Un medidor inventado sería peor que no
tener medidor.

La línea de «sincronizado a las 12:30» **es** el botón de sincronizar. Un
elemento con dos trabajos que son el mismo trabajo: ni hay que explicar cuál
es el botón, ni hay dos sitios que puedan discrepar.

En la portada no se pinta el botón de «Abrir» del pie. En el aparato esa
acción lleva un botón físico; aquí el botón físico es el propio icono, y
repetirla sería decir dos veces lo que el dedo acaba de hacer.

### Ajustes y el reinicio simulado

Ajustes es **del armazón, no del árbol de vista**, y la frontera es nítida:
ahí solo entra lo que trata de esta copia en el navegador —su identidad, su
conexión, su caché—. Nada que sea un dato del aparato: eso lo decide C y se ve
en sus pantallas. Si algún día hace falta un ajuste del aparato, su sitio es
una app, no este panel.

**Reiniciar enseña la pantalla de arranque y después recarga de verdad.** No
es una animación: el wasm vuelve a arrancar, el árbol se reconstruye y el
registro se restaura del almacenamiento, que es exactamente lo que pasa cuando
el Xteink se reinicia. Un botón que solo pintara el logo y volviera estaría
mintiendo sobre lo que hace.

Lo que **no** hace es borrar nada: ni el registro, ni las credenciales, ni la
caché. Reiniciar un aparato no es formatearlo. Y lo guardado se escribe antes
de recargar, así que un reinicio no pierde ni lo que se marcó hace un segundo.

### El clima lo baja la Pi

`GET /aparato/tiempo`, detrás de la misma sesión de consola que el resto. Lo
baja el servidor y no el navegador porque el Xteink solo sabe hablar con la
Pi, y de paso el origen ve una petición cada media hora en vez de una por cada
vez que alguien abre la portada. Está en `servidor/internal/tiempo`.

La portada dice la edad del dato en cuanto pasa de dos horas. El clima
**siempre** es una copia de hace un rato, y enseñar 13° sin matizar es afirmar
algo que no se sabe.

### Casilla o flecha, y quién lo decide

Una fila de la lista de la compra se **marca**; una fila de la pantalla de
inicio **abre** una app. Son cosas distintas y el renderizador no debe
adivinarlo, así que ahora lo dice la app: `n0_lista` lleva un modo,
`N0_LISTA_ABRE` o `N0_LISTA_MARCA`. De ahí sale la casilla o la flecha.

Faltaba en el árbol de vista y es información **semántica**, no visual: no es
«píntalo así», es «esto es lo que pasa al elegirlo».

Una lista con `sel = -1` es **informativa** y sus filas no son botones. La
pantalla de Estado lo es: sus cuatro filas son información y «elegir»
sincroniza mires la que mires, así que tener ahí una selección que no
seleccionaba nada era ruido — en el aparato movía un recuadro que no cambiaba
qué hacía el botón, y en el móvil convertía en botones unas filas que no lo
son.

### Gestos

El Xteink tiene cuatro botones y una barra que dice qué hace cada uno. En el
móvil no hay botones, así que no hay barra:

| Gesto | Acción |
| --- | --- |
| Tocar una fila | Marcarla o abrirla, según lo que diga la lista |
| Tocar una opción | Elegirla (responder es el botón de abajo) |
| Botón de abajo | La acción principal, con su nombre |
| Deslizar a la derecha, o «‹» | Atrás |
| Tirar hacia abajo, o «↻» | Sincronizar |

En todo el proyecto solo existen **cuatro acciones semánticas** —anterior,
siguiente, elegir, atrás— y son las mismas que el aparato recibirá por sus
botones. «Arriba» y «abajo» sobran porque se toca directamente, y «dormir» no
significa nada en un móvil, que se apaga solo.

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

### Por qué un despliegue se ve, y qué hay que subir para que se vea

Tres cosas tenían que estar bien a la vez, y las tres fallaron la primera vez
que se desplegó el estilo nuevo:

**1. La lista de lo que viaja.** `desplegar.sh` e `instalar.sh` enumeran los
ficheros del armazón uno a uno, a propósito: un glob silencioso dejaría el
móvil sin icono y el fallo solo se vería al instalarlo en la pantalla de
inicio. El precio es que **un fichero nuevo hay que añadirlo a las dos
listas**. Las tipografías y el relieve no estaban, así que nunca llegaban a
`/var/lib/nitr0s/web` y el móvil se abría con la letra del sistema: la
disposición nueva y la tipografía vieja, que es justo lo que parece «el estilo
no se ha aplicado».

**2. La página va primero a la red.** Antes TODO el armazón iba primero a la
caché y se refrescaba por detrás. Al abrir después de desplegar se servía la
página vieja y la nueva se guardaba para la próxima: el estilo no aparecía
hasta la **segunda** vez que se abría, y nadie tenía forma de saberlo. Ahora
la página pide la red primero y cae a la copia guardada si no hay; el resto
del armazón —wasm, tipografías, iconos, relieve— sigue yendo primero a la
caché, que es lo que de verdad hace que abra sin cobertura.

**3. El vigilante miraba solo el `.wasm`.** Un despliegue que cambia el estilo
o el JavaScript no mueve un byte del wasm, así que el aviso de «hay una
versión nueva» no saltaba nunca. Ahora mira también la marca `ARMAZON_VER` de
la página.

**`ARMAZON_VER` sube en cada despliegue que toca el armazón, y hay que subirlo
en `aparato.html` y en `sw.js`.** Si no coinciden, la página abre una caché
que no existe y el vigilante deja de avisar en silencio. Al subirlo,
`activate` borra la caché anterior entera, que es lo único que garantiza que
no quede nada viejo sirviéndose por detrás.

### El `.wasm` está en el repositorio a propósito

Es salida de compilación, que normalmente no se versiona. Está porque el
despliegue a la Pi lo copia tal cual y así **no hace falta un compilador de C
en la máquina desde la que se despliega** — que en Windows no lo hay. `make
wasm` lo regenera, y `desplegar.sh` lo recompila solo si encuentra `clang`.
