# La pantalla de inicio

El tablero que ve el aparato al despertar. El árbol de vista y el renderizador
están en `nucleo/render.c` (función `tablero`) y lo dibuja distinto cada tema.

## Qué hay hoy

Franja de estado con el logotipo y la batería, los widgets que se hayan elegido, la rejilla de
aplicaciones con icono y rótulo, y pie. Lo que no se sabe se pinta como **hueco marcado** —una
raya— y nunca como un valor de ejemplo.

El tablero tiene maqueta propia: no pasa por cabecera/cuerpo/barra como el resto de pantallas.

Para verlo sin aparato, desde `firmware/`:

    make sim && mkdir -p /tmp/pant && ./nitr0sim /tmp/pant
    cd ../herramientas/pbm2png && go run . /tmp/pant/0-inicio*.pbm

Hay dos muestras: `inicio`, sin datos, e `inicio-lleno`, con datos de mentira. El número de delante
es el del tema.

## Los widgets y la pantalla de apagado

Lo que va debajo de la hora se elige en *Ajustes › Pantalla › Widgets del inicio*: hasta
dos, entre recordatorios, horario, compra, calendario y clima. De fábrica, recordatorios
solo.

**Llenan el sitio que hay.** Uno solo se queda la pantalla entera; varios se la reparten, y
el que tiene menos que enseñar le deja sus filas a los demás. Una fila mide lo que toque
entre 28 y 84 px:

- si no cabe todo, se aprietan, y las listas sin nada a la derecha —la compra— van en dos
  columnas;
- si sobra, se sueltan. Desde 46 px la letra crece, y lo que no cabe en un renglón va en dos;
- **el que no tiene nada que enseñar no sale**, y su sitio es para los otros. Vuelve solo en
  cuanto lo tenga: sigue elegido en Ajustes;
- el horario, si está solo, sigue con lo de mañana.

Los recordatorios son los de hoy: ver [la línea de diseño](linea-de-diseno.md).

Al apagar se puede dejar puesta una hoja con hasta tres de ellos, en *Pantalla de
apagado*. Sin ninguno elegido, o si ninguno de los elegidos tiene nada que enseñar, sale la
portada del tema. La hoja es **la del momento de
apagar**, y solo cambia si se sincroniza apagado, por la mañana. Por eso lleva el día, y el horario enseña el de
mañana cuando hoy ya no queda nada.

Cada uno es un `n0_trozo_t` de `nucleo/trozos.c`: título, cuenta y filas. El renderizador
no sabe cuál pinta, así que añadir otro es escribir de dónde salen sus filas.

## El orden de las apps

En *Ajustes › Pantalla › Aplicaciones del inicio*, desde la 0.9.14, sobre la misma rejilla:
OK coge una, las cuatro direcciones se la llevan —las de en medio se corren— y OK la suelta.
Atrás la deja donde estaba. Solo salen las que están puestas; mantener OK quita la que se
señala. Desde la 0.9.16 se ponen y se quitan en la **App Store** (ver
[las apps](las-ocho-apps.md)). **Ajustes y la App Store no se pueden quitar**: es donde se
vuelven a poner las demás. Una app quitada conserva sus datos.

Se guardan tres números de 32 bits en el aparato: `ocultas` y las dos mitades del orden,
`orden` y `orden2`. El orden va en base factorial (`n0_orden_leer`): cero es el de fábrica,
cualquier número es un orden válido y una app nueva sale la última sin tocar lo elegido. Con
trece apps ya no cabía en uno. Las apps se nombran por su puesto en
`apps/registro.c`, así que **ninguna puede cambiar de número**: las nuevas, al final.

Al cerrar una app, el cursor vuelve a ella esté donde esté.

## La pasada de diseño del 16-12-2026

El autor dio cuatro pegas el 16-12-2026: que no se parecía a la maqueta, que
los iconos eran de poca calidad, que había texto que se cortaba y que las
tipografías elegidas no salían. Las cuatro están hechas. Queda escrito aquí lo
que se decidió, no solo lo que se cambió.

### La tipografía de nitr0S es JetBrains Mono

Esto es de cuando había un solo tema. Hoy cada uno trae sus letras: ver
[la línea de diseño](linea-de-diseno.md).

La tabla que había aquí antes —Geist Pixel para el logo, Michroma para
títulos, Cantata One para el resto, JetBrains Mono para los datos— era del
cuaderno y **no era lo que dice la maqueta**. Al mirar
`maqueta-pantalla-principal.html` clase por clase, resulta que casi todo lleva
`font-mono`: el reloj, la temperatura, los rótulos de sección, las filas de
recordatorios, los nombres de las apps y el pie. Inter solo está como familia
por defecto de la página, y Cantata One no aparece en ningún sitio.

Así que el aparato va entero en JetBrains Mono, en tres pesos: Medium a 16 px
para rótulos y valores, Regular a 22 px para el texto de las filas, Bold a
30 px para los titulares y la temperatura, y el reloj como ya estaba, Bold a
62 px. Inter y Michroma se quedan en la consola web, que es donde la maqueta
las usa.

Michroma se probó para los titulares y se descartó con una medida: «Teclas y
combinaciones» a 34 px ocupa 512 px y el panel tiene 480.

El logotipo no sale de esa letra: es Geist Pixel, dibujado por `nucleo/logo.c` a escala entera para
que cada píxel caiga cuadrado. Es el mismo en todos los temas.

De paso: pasar de DejaVu a JetBrains Mono **ahorra** 3,7 KB de flash, y el
texto de las filas bajó de 26 px a 22 px sin perder legibilidad, porque una
monoespaciada necesita menos cuerpo para el mismo ancho de columna.

### Los iconos: el problema era el grosor, no el dibujo

`nucleo/iconos.c` pintaba cada trazo dos veces, la segunda desplazada **solo en
x**. Para una línea vertical eso da dos píxeles de ancho; para una horizontal
da la misma línea de un píxel, un poco más larga. O sea: el grosor del trazo
dependía de su dirección, y por eso los dibujos salían con unos lados gordos y
otros finos. Ahora hay un pincel de 2x2 y todos los trazos miden igual.

Lo demás vino detrás: la rejilla pasó de 24 a 48 —la celda mide unos 45 px, así
que a 24 cada unidad caía casi en un píxel y el redondeo se comía los
detalles—, y se añadió un primitivo de **arco** por el método del punto medio,
con máscara de octantes. Las ruedas del carro y la esfera del cronómetro eran
octógonos y ahora son circunferencias; el sol y la nube, que eran una polilínea
abollada de ocho tramos, son tres lóbulos y un arco, como en el SVG de la
maqueta.

### Lo que se corta

«GRANADA · ESTACIÓN CENTRAL» ya no existe: es «GRANADA», que es lo que el autor
dijo que bastaba.

Queda texto que se recorta con elipsis en las filas largas de Recordatorios y Tests
—«Entregar la práctica…»—, y **eso se queda así**. El reparto de la fila ya le
da a la etiqueta todo el ancho que el valor de la derecha no usa; el título
simplemente no cabe. Una elipsis es la respuesta correcta a eso, no un defecto
de acabado. El defecto sería recortar algo que sí cabía, y de eso hay una
prueba (`n0_etiqueta_cabe`).

## Decisiones ya tomadas que conviene no deshacer sin pensarlo

- **Lo que no hay se marca.** Un 100 % de batería inventado es exactamente lo
  que impide notar que la batería se está yendo.
- **El icono se elige por el ID de la app**, no por su posición en la rejilla:
  cambiarla de sitio o de rótulo no le cambia el dibujo.
- **El pie sustituye a la barra de acciones.** El tablero no dibuja las
  etiquetas de los botones; las acciones siguen declaradas en el árbol, para la
  consola web y para el validador, pero en el aparato ya no se ven. Es una
  deuda, no un descuido: hay que decidir si el inicio las necesita.
