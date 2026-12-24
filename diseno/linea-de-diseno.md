# La línea de diseño del aparato

Elegida por el autor el 22-12-2026 con una maqueta de la lista de la compra
(«Opción A: inversión sólida, 1 bit») y esta frase: *«vamos a usar esta línea
de diseño a partir de ahora para todas las apps y pantallas»*.

Por eso no está escrita dentro de Compra: son piezas de `nucleo/render.c`, y
una app nueva sale con este aspecto sin hacer nada. Una app declara un árbol de
vista; cómo se ve lo decide el renderizador.

## Las tres reglas

| Señal | Qué significa |
| --- | --- |
| Borde de 2 px + sombra dura de 2 px | Una cosa: una fila, un botón, un aviso |
| Negro entero | Hecho. En el inicio, la app elegida |
| Entre corchetes, en monoespaciada | Un dato del sistema: `[PENDIENTES: 6/7]` |

## Las piezas

* **Cabecera.** Franja blanca a sangre con regla de 2 px. Cuadradito,
  título en versales y batería. La batería la pone el lanzador:
  ninguna app pide permiso para leer el medidor.
* **Etiqueta de sección.** Nombre en negativo, dato a la derecha, regla debajo.
  Su hueco (`alto_rotulo`) se reserva siempre y cuenta en
  `n0_filas_por_pagina()`.
* **Tarjeta.** 54 px de alto, una cada 64: caben diez. Con casilla de 24 px si
  la lista es de marcar. Lo hecho va en negativo y tachado.
* **Aviso.** Una tarjeta centrada. Con borde doble si tapa una lista.
* **Pie.** Un botón por tecla física, y debajo, con un punto, lo que hace
  mantenerla. «PÁGINA 1 / 2» va bajo los dos botones que la cambian. Un botón
  que no lleva a ninguna página pierde la sombra y se queda en punteado.
* **Relieve.** Curvas de nivel punteadas detrás de las tarjetas, calculadas y
  siempre iguales. No va detrás de lo que se lee seguido: páginas y preguntas.

## Dónde se aparta de la maqueta, y por qué

* **Hay una cuña en el margen izquierdo.** La maqueta no enseña el cursor
  porque está pensada para tocarla, y el aparato no tiene táctil. No puede ser
  una inversión, que ya significa «hecho», y tiene que ser estrecha: en este
  cristal un refresco cuesta según el ANCHO de lo que cambia.
* **El pie tiene cuatro botones y no dos.** Son las cuatro teclas de abajo, y
  la pantalla es el único sitio donde pone qué hace cada una.
* **Los textos pequeños van a 16 px y no a 10.** A 217 PPI, 10 px son 1,2 mm.
* **Las versales, solo donde el nombre es una nota propia.** En la lista de
  redes o en la de libros se respeta lo escrito: «MiCasa» y «MICASA» son dos
  redes distintas.
* **No hay flecha de «atrás» en la cabecera.** Sin táctil parece un botón que no
  se puede pulsar. Volver es la primera tecla de abajo y lo dice el pie.
* **Las apps del inicio son más bajas que anchas** (86 px) y van pegadas al pie.
  El hueco que sobra es de los recordatorios, y la rejilla no cambia de sitio
  cuando entra o sale uno.
* **No hay grises.** Lo que la maqueta apaga en gris aquí se puntea.

## Los recordatorios del inicio

Salen los que caben de los que están **sin hacer** y son **para hoy**, por este orden:

1. los que quedan hoy por venir, del más cercano al más lejano;
2. los vencidos, del más reciente al más viejo, con la hora en negativo;
3. los que no tienen hora.

Los vencidos no van delante a propósito: tres cosas olvidadas hace un mes
taparían para siempre la cita de esta tarde. El contador dice cuántos quedan para
hoy, quepan o no. Si el reloj no es de fiar no se da nada por vencido ni por lejano y
van todos por fecha. Es `n0_almacen_proximos()`.

Lo de mañana no sale hasta mañana. Lo pidió el autor: el inicio dice qué toca, no todo lo
apuntado. Sin ninguno para hoy, el widget no sale.

La app Recordatorios se abre igual, por **Hoy**: lo que se pasó de hora, lo de hoy y lo que no
tiene fecha. Mantener Atrás pasa a **Próximos** y luego a **Completados**, y la barra dice
siempre cuál viene. Al ponerle a uno otra fecha se va detrás de él, a la lista donde cae.

## Temas

Hay once, en Ajustes › Pantalla › Temas del aparato y en **Temas** del panel web. Es una
sola elección para los dos: ver «El tema en el panel web».

| Tema | Cómo es | Letra |
| --- | --- | --- |
| **nitr0S** | El de fábrica: el píxel del logotipo en todo. Banda negra arriba, esquinas mordidas, sombra dura y relieve de fondo | JetBrains Mono y Space Grotesk |
| **Limpio** | Sin cajas ni rayas. Títulos grandes, y una marca corta encima de cada tecla | Inter |
| **Papel** | Un periódico: filetes dobles, y columnas con una raya fina en vez de cajas | Literata |
| **Clásico** | Los ordenadores de 1984: esquinas redondeadas, ventanas con rayas en el título e iconos a píxel gordo. Sin trama de fondo, que dejaba fantasma | Jersey 10 y 15 |
| **Cupertino** | El teléfono: listas en una caja redonda, iconos huecos y lleno el elegido, y las teclas en una cápsula negra | Inter |
| **Windows 95** | El ordenador de 1995: ventanas con el bisel a líneas, escritorio de puntos ralos y barra de tareas | Liberation Sans |
| **Outer Wilds** | Una carta estelar impresa: tinta negra sobre blanco, órbitas de puntos en vez de cajas | Aoboshi One y Space Mono |
| **Abisal** | Una columna de agua: arriba el cielo de fuera, debajo el mar. Las filas se separan con puntos que se abren al bajar | Inter y Geist |
| **Vinilo** | Música: un disco negro y sus surcos. Sin cajas; lo elegido es una pastilla, la casilla es un disco y las barras, una onda | Inter |
| **Alhambra** | Yeso, alicatado y pixel art. Las cajas tienen las esquinas comidas de las cartelas; lo elegido y las casillas son estrellas de ocho puntas, y una cenefa separa el título | Un cálamo propio y Literata |
| **Menhir** | Piedra antigua en un prado de noche. Las cajas son losas con cada esquina saltada de una manera; la casilla es un canto, el título va sobre un surco picado y las barras son muescas | Cantera (Space Grotesk tallada) y Geist |

Cupertino, Windows 95 y Outer Wilds son **a la manera de**: aquí no hay ni un dibujo, ni un logotipo ni una
letra de Apple, de Microsoft o de Mobius Digital. Alhambra es la de Granada, dibujada aquí punto a
punto. Menhir toma el aire de Breath of the Wild, pero sus piedras, sus signos y sus colores son
propios: nada de Nintendo.

**El logotipo es el mismo en todos**, también en el panel: «nitr0S» en Geist Pixel con la S en
su cuadro (`logo.c`). Se dibuja a escala entera, para que cada píxel salga cuadrado. Lo único
que cambia un tema es la forma del cuadro.

**Outer Wilds** tiene paisaje, y está en `cielo.c`. Tres guiños que no cuestan ni un
refresco de más, porque solo cambian cuando la pantalla ya iba a cambiar:

* los planetas del inicio cambian de sitio **cada 22 minutos**. Con pocos recordatorios
  el sistema solar sale entero; si no, en miniatura al lado de la hora;
* la luna que se ve detrás de las listas está en un sitio distinto en cada pantalla;
* al apagar, el logotipo ocupa el lugar del sol. Cada tema tiene su pantalla de apagado.

**Abisal** tiene el suyo en `mar.c`. En el cielo llueve si llueve fuera. El inicio y el
apagado son de noche, con la Vía Láctea; en las demás hay un animal grande y un buceador
diminuto, que da la escala. Van los últimos: si hay dos widgets o una lista larga, no salen.

**Vinilo** tiene el disco en `surcos.c`. A un bit, un surco es un hilo blanco: hay uno entero entre
pista y pista, y dentro de cada una solo se ven los que da la luz, que se abre en dos abanicos. En
el inicio el disco cuelga de la cabecera y baja más o menos según lo que dejan los widgets; en las
listas cortas asoma por una esquina. Lo raro es el disco, así que la letra es Inter, sin más.

**Alhambra** tiene sus dibujos en `patio.c`. El inicio lleva solo adornos, sin ningún edificio: de
la cabecera, negra como la noche, cuelga un fleco de arquillos de mocárabe y, si los widgets dejan
sitio, cinco faroles calados. En las listas cortas sale la fuente de los Leones o media rueda de
lacería. Es pixel art de verdad: se dibuja a la mitad y cada punto son dos por dos en la pantalla.
Cada punto es un material y la luz que le da (`herramientas/alhambra.py`), y de ahí salen el
aparato, a un bit, y el panel, en color. No lleva texto en árabe: lo que parezca una inscripción
es geometría.

**Menhir** tiene los suyos en `menhir.c`, y también es pixel art a la mitad. El inicio es un prado de
noche: la luna, un corro de piedras y una persona diminuta, que da la escala. El paisaje se elige
según el sitio que dejan los widgets, y si no queda, solo sale la loma. Los signos grabados son
cazoletas con anillos. `herramientas/menhir.py` dibuja lo de los dos sitios, como en Alhambra.

**Las apps también cambian**, desde el 23-12-2026. El Calendario y el Pomodoro de nitr0S son
los que eligió el autor; en los demás, cada uno los dibuja a su manera:

| Tema | Pomodoro | Calendario | Apagado |
| --- | --- | --- | --- |
| **nitr0S** | Esfera de marcas, en negro | Como el del iPhone | El logotipo, en negro |
| **Limpio** | Un aro fino con su bolita | Sin rayas, fichas redondeadas | El logotipo en blanco |
| **Papel** | Un reloj de bolsillo, con su aguja | Filetes, como un almanaque | La primera página de un libro |
| **Clásico** | Visor y barra, en una ventana | Una cuadrícula | Un aviso, con el aparato dormido |
| **Cupertino** | Un sol que se pone dentro del aro | Como el del iPhone | La S, como un icono, en una pantalla negra |
| **Windows 95** | Pestañas, visor y barra a bloques | Una ventana con su título | «El aparato está apagado.» |
| **Outer Wilds** | La esfera, entre estrellas | Órbitas: el día elegido tiene su luna | El sistema solar |
| **Abisal** | El aro se llena de agua, con el buceador dentro | Sin rayas, bajo la línea del agua | La Vía Láctea y una ballena |
| **Vinilo** | Un disco sonando: cada surco es un minuto y el brazo va por el que toca. Al acabar, el disco crece hasta comerse la pantalla | El día elegido, en un disco | El disco entero, con el logotipo en la galleta |
| **Alhambra** | Un corro de veinticuatro estrellas que se vacían, con un farol dentro. Al acabar, la pantalla se alicata desde el centro | El día elegido, en una estrella | El patio de los Leones de noche, visto desde la galería |
| **Menhir** | Un corro de piedras que se van encendiendo. Al acabar, los anillos llenan la pantalla | El día elegido, en un canto | Dos piedras grabadas y, entre ellas, la luna saliendo por el corro |

Cambian también los titulares, la barra de lo leído, la tapa de un libro que no trae, la
nota de un test y los bloques de la semana. Lo que **no** cambia, para que se use igual en
todos: dónde está cada cosa, cuántas filas caben, que lo macizo es lo de ahora o lo hecho,
el visto y la X de las respuestas, y la letra de los libros, que decide por qué página vas.

Detrás de lo que se lee seguido —libros, noticias, preguntas, horario— no hay paisaje.

Un tema es una `n0_maqueta_t` de `maquetas.c`: letras y estilo. **Las medidas son las
mismas en todos**, y a propósito: caben las mismas filas, así que ninguna app
cambia de página al cambiar de tema. Las apps no saben qué tema hay puesto.

Al cambiarlo, la pantalla se limpia entera: en tinta electrónica, pasar de blanco a
negro con un refresco rápido deja la imagen anterior asomando.

Para añadir uno: su tabla en `maquetas.c`, su sitio en `n0_temas[]` y, si trae letra,
una línea en `herramientas/gentemas.py` (Alhambra y Menhir tienen el suyo: `genalhambra.py` y `genmenhir.py`). `./nitr0sim <carpeta> -guion N` saca todas las
pantallas en el tema N.

### El tema en el panel web

El panel lleva puesto el mismo tema que el aparato, también en la entrada, y desde él se
cambia. No es un juego de colores: cada tema tiene su propia composición. Dice dónde están
las páginas, qué es una caja, un título, un botón y lo elegido. Con color, que aquí lo hay.

| Tema | En el panel | Las páginas | El logotipo |
| --- | --- | --- | --- |
| **nitr0S** | Un cartel: campo pistacho, rótulos en negativo; solo hace sombra lo que se pulsa | En el campo pistacho | De canto, a lo alto de la ventana |
| **Limpio** | Una sala vacía: sin cajas ni iconos | Una lista; lo elegido lleva un punto negro | Solo, con aire |
| **Papel** | Un diario salmón, con columnas y filetes | En una línea que se queda arriba al bajar | La cabecera del diario, con la S en lacre |
| **Clásico** | Escritorio tramado, ventanas de título a rayas, el botón de borde doble | Una ventana de iconos | Se funde en trama |
| **Cupertino** | Un amanecer a franjas y tarjetas de cristal | En el Dock | La S es un icono, y el nombre está en el fondo |
| **Windows 95** | Escritorio verde, biseles y campos hundidos | Iconos en el escritorio | Con canto, y en el botón de la barra de tareas |
| **Outer Wilds** | Noche; las cifras son planetas | En órbita alrededor de una hoguera | El cero es el fuego |
| **Abisal** | Una columna de agua: arriba el cielo de fuera, con su lluvia o sus estrellas; abajo, el mar y una ballena | Colgadas del cabo de una boya; el buceador está en la que se mira | A flote, en la línea del agua |
| **Vinilo** | El canto de un disco enorme, y toda la luz en sus surcos: cada página tiene su color. La entrada es el disco entero | En lo negro del disco; se enciende el surco de al lado de la que se mira | En blanco sobre el vinilo, y en la galleta al entrar |
| **Alhambra** | Al fondo, la Alhambra y Sierra Nevada, de día o con las ventanas encendidas. La entrada es el patio de los Leones, con la fuente corriendo | En un muro de yeso, entre una ventana y un zócalo de azulejo | En la ventana, bajo su arco |
| **Menhir** | Un prado con niebla de día, y de noche el liquen da luz en los surcos. Las cifras están cada una junto a su piedra. La entrada es la luna saliendo por el corro, con la hierba al viento | Grabadas en una piedra hincada, junto a un surco que se abre en una cazoleta en la que se mira | En lo alto de la piedra |

**El logotipo es siempre el mismo dibujo:** Geist Pixel y la S en su cuadro (`.logo`, en
`consola.css`). Un tema le cambia el tamaño, el sitio y el material. La letra, nunca.

Lo que **no** cambia: qué páginas hay y en qué orden, los textos y lo que hace cada cosa. En
el teléfono las páginas están en el mismo sitio en todos: abajo, y detrás de «Más». Una
página se escribe una vez y no sabe qué tema hay; si algo solo se ve bien en uno, está mal.

`consola.css` es lo común a todos, y `temas.css`, un bloque por tema. Lo que recoloca las
páginas va dentro de `@media (min-width: 901px)`.

Clásico, Windows 95 y Outer Wilds no tienen modo oscuro: son como son, y el botón se quita.

**Que quepa de una vez.** Con ratón y ventana ancha, cada página se ve entera sin bajar en un
portátil de 13 pulgadas (1470 × 750 útiles), salvo las listas largas. Por eso el Inicio, el
Calendario y las Preguntas tests van a tres columnas. Las medidas apretadas están al final de cada hoja,
en `@media (min-width: 901px) and (pointer: fine)`: con el dedo no se aplican.

**El movimiento** es corto y solo cuando pasa algo: se llega a una página, se elige otra o se
marca una cosa. Al ponerse al día sola, la página no se mueve. Cada tema dice cómo entran sus
cajas (`--entra`, `--dura`, `--ritmo`), y lo elegido viaja desde donde estaba. Solo Outer Wilds,
Abisal y las entradas de Vinilo, de Alhambra y de Menhir tienen algo que no para, muy despacio. Todo va
dentro de `prefers-reduced-motion: no-preference`.

**Un tema puede estar antes en el panel que en el aparato**, apuntado en `nuevos` (`ajustes.go`).
Un aparato que no conoce su número sigue con el que lleva. En cuanto el firmware lo trae, el
catálogo lo da por bueno solo. Los diseños de los once están en `disenos/`.

Para añadir uno: su bloque en `estatico/temas.css`, su línea en `pieles` (`aparato_ajustes.go`)
y `python3 herramientas/catalogo.py`, que saca del firmware los nombres, las fichas de las
apps y las capturas.

## Dar la vuelta

Desde el 23-12-2026 moverse es un **bucle**, en listas, rejillas, pestañas y páginas: después
del último va el primero, y antes del primero, el último. Con un salto de página se conserva
la fila, y si solo hay una página lleva al final o al principio.

No da la vuelta lo que se lee —un libro, una noticia, una nota, el repaso de un test—, donde
acabar en la primera página sería perderse, ni el tamaño de letra, que tiene un máximo.

## Los textos

Cortos, como los de un sistema operativo. Un aviso es **qué pasa** en dos o tres
palabras y, si hay algo que hacer, **una frase** que lo dice: «Sin libros ·
Súbelos en el panel web y sincroniza». Sin explicar por qué está
hecho así, sin pedir perdón y sin contar lo que el aparato hace por dentro.

En Ajustes, cada fila es un icono, un nombre y **cómo está**: «Batería · 62 %».

## Noticias

La primera va en grande, con su entradilla; las demás, titular y dos líneas. Dentro, la
fuente y la fecha van sobre el titular, y el pie dice por qué página vas.


## Libros

La estantería y el lector se rehicieron el 22-12-2026.

**La estantería** enseña tres libros por pantalla, con la portada a 128×176: primero los
empezados y luego los demás, por título, que con cientos hay que poder encontrarlos. La
portada sale del propio `.epub`; un `.pbm` con el mismo nombre al lado del libro
manda sobre ella. Un libro sin portada lleva una compuesta con su título, que dice
«no trae» y no «aquí falta algo».

**La página de lectura no lleva cabecera ni botones.** Eran 124 de los 800 píxeles.
Solo texto y un pie con el título y por dónde vas. Es la única pantalla que se salta
el armazón común, y a propósito: se está en ella una hora, no un segundo.

* **Letra Literata**, dibujada para leer en pantalla, en cuatro tamaños (21, 24, 28
  y 32 px; de fábrica, 24). La de los menús es de ancho fijo y cansa en texto seguido.
* **Texto justificado y palabras partidas** por la sílaba. Caben unas cuarenta letras
  por renglón, y sin partir quedaban huecos enormes o el borde en sierra.
* **Sangría en vez de línea en blanco** entre párrafos. Cada capítulo, en página nueva.
* **ELEGIR abre el tamaño de letra**, tapando solo la parte de abajo: el cambio se ve
  en la propia página.
* **ATRÁS vuelve a la estantería; mantenerlo, al inicio.**

Lo que compone la página es `firmware/nucleo/lectura.c`, y mide y pinta con la misma
función: si fueran dos, tarde o temprano se saltaría un renglón al pasar página.

## Clima

Una sola pantalla, sin nada que abrir: el día elegido arriba, sus horas en medio
y la semana abajo, con el día elegido en negativo. Las cuatro teclas de moverse
pasan de día y el botón de elegir vuelve a hoy.

De hoy se enseñan la temperatura de ahora y las próximas veinticuatro horas,
aunque crucen la medianoche. De los demás, el máximo y el día entero. Donde no
va a llover no se pinta barra: el hueco es lo que hace que se vea el día que sí.

Los iconos son nueve cielos, con luna en vez de sol de noche (`n0_cielo_icono`),
y los usa también el inicio. El grosor del trazo crece con el tamaño.
