# Teclado en el aparato

**Diseñado entero, construcción pendiente.** La primera mitad de esta página
—alcance, qué mueve en el modelo— se escribió antes de que el aparato pintara
un píxel, para que el renderizador y el árbol de vista no se diseñaran de una
forma que lo impidiera después. La segunda mitad, «El diseño, ya concreto», es
del 16-12-2026, cuando se cumplieron las tres condiciones que faltaban.

---

## Qué lo hace posible

Dos hechos del aparato de verdad, no suposiciones:

* **F-32: hay refresco parcial, y es cómodo a la vista.** Es la condición
  necesaria. Con refresco completo en cada tecla —uno o dos segundos de
  destello— escribir sería inviable y esta página no existiría.
* **El firmware de fábrica ya lo hace.** En la tarjeta hay un `XTData/ime`:
  alguien ya escribió un método de entrada para este panel y estos botones. No
  es una pregunta de si el hardware da para ello.

## El coste de verdad no es pintar: es navegar

Seis botones. Cualquier teclado en pantalla acaba siendo un cursor moviéndose
por una rejilla, y una palabra de ocho letras son del orden de **cuarenta
pulsaciones**.

Eso está bien para `Lentejas` y es una tortura para
`Repasar Tema 4 de Historia`.

**De ahí sale el alcance, y el alcance es la decisión importante de esta
página:**

> El teclado del aparato es **el apaño del súper**: añadir una cosa corta que
> falta, o arreglar una palabra mal escrita. No es «ahora el aparato también
> tiene teclado».
>
> La consola sigue siendo donde se escribe de verdad, y eso no es una
> limitación que haya que levantar: es donde hay un teclado de verdad.

Lo que se sigue de ahí, cuando toque construirlo:

* Un tope de longitud **bajo y visible**, no el `MaxTexto` del registro.
* La entrada se abre desde una acción explícita, nunca como paso obligatorio
  de un flujo. Si para completar algo hay que teclear, el flujo está mal.
* El catálogo de ítems frecuentes (`owner: device`, ya en el esquema) vale más
  que el teclado: elegir «Leche» de una lista son dos pulsaciones y teclearlo
  son veinticinco. **El teclado es el último recurso, no el primero.**

## Lo que mueve en el diseño, dicho de frente

El brief justificaba la tabla de propiedad con esta frase:

> «"Hecho / no hecho" quiere autoridad del aparato, mientras que "existe y se
> llama así" quiere autoridad de la consola, **porque solo la consola tiene
> teclado**.»

**Esa razón deja de ser verdad.** Conviene decirlo en vez de dejar una
justificación que ya no se sostiene y que alguien leerá dentro de un año.

**Lo que NO cambia es la regla, ni el mecanismo.** Las dos entidades siguen
siendo `shared` y el aparato sigue ganando los empates:

* **Las creaciones nunca son conflicto.** Un artículo escrito en el aparato que
  el servidor no ha visto nunca entra y punto. Esa línea del modelo de fusión
  ya cubría al agente, y cubre al teclado igual.
* **La fusión es por campo.** Un texto escrito en el aparato se funde con el
  `hecho` que venga de otro lado sin pelearse con él.
* **Y nada se descarta en silencio.** Si los dos lados tocan el mismo texto a
  la vez, el aparato gana y lo de la consola queda en el registro de
  conflictos, visible.

La justificación nueva, que se sostiene sola:

> La consola gana en «se llama así» **porque es donde se escribe con comodidad
> y donde se mira la lista entera**, no porque el aparato no pueda. Y el
> aparato gana los empates porque es el que tienes en la mano cuando la
> realidad y la lista no coinciden.

## El diseño, ya concreto (16-12-2026)

Las tres condiciones que esta página puso para empezar están cumplidas: el
panel pinta, hay apps de lista que se leen y hay refresco parcial. Así que aquí
está el teclado, decidido. **Falta construirlo**, pero ya no falta pensarlo.

### Lo que lo hace fácil: el mapa de botones ya da cuatro direcciones

Un teclado en rejilla necesita moverse en cuatro direcciones, y hasta hoy el
aparato solo tenía dos. Al darle `IZQUIERDA` y `DERECHA` a las dos teclas de
abajo que no tenían uso —que están justo a la izquierda y a la derecha de la de
elegir— salen las cuatro **sin inventar ningún modo**:

| Tecla | Dónde está | En el teclado |
|-------|-----------|---------------|
| Lateral arriba (GPIO0) | canto izq. | fila de arriba, repitiendo |
| Lateral abajo (GPIO7) | canto der. | fila de abajo, repitiendo |
| Inferior 1 (GPIO5) | abajo, 1ª | columna a la izquierda, repitiendo |
| Inferior 2 (GPIO2) | abajo, 2ª | columna a la derecha, repitiendo |
| Inferior 3 (GPIO8) | abajo, 3ª | **escribe** la celda |
| Inferior 3, mantenida | | escribe su **cara alterna** (la tilde) |
| Inferior 4 (GPIO9) | abajo, 4ª | **borra** un carácter |
| Inferior 4, mantenida | | cierra y guarda |

**El teclado no necesita ninguna acción nueva.** Usa las ocho que ya existen
—`ANTERIOR`, `SIGUIENTE`, `IZQUIERDA`, `DERECHA`, `ELEGIR`, `ELEGIR_LARGO`,
`ATRAS`, `ATRAS_LARGO`— y por tanto respeta el mapa que tenga puesto cada uno:
si alguien se cambia las teclas, el teclado se cambia con ellas. Eso es lo que
se gana con que el núcleo solo vea acciones.

Y como son las mismas acciones de siempre, **la barra de cuatro huecos enseña
el teclado sola**: `←` · `→` · `Escribir` · `Borrar`, cada etiqueta encima de
su tecla. No hay que explicar nada.

### La rejilla

Cinco filas de diez celdas de 48 px: 480 × 240 px pegadas abajo, justo encima
de la barra. Encima de la rejilla, una línea con el texto que se está
escribiendo y un cursor de bloque. El resto de la pantalla sigue siendo la
lista, que no se tapa: ves lo que estás añadiendo y dónde.

```
  a b c d e f g h i j
  k l m n o p q r s t
  u v w x y z . , - ?
  0 1 2 3 4 5 6 7 8 9
  ␣ ␣ ␣ ␣ ␣ ␣ ␣ ␣ ⌫ ✓
```

**Alfabético, no QWERTY, y es una decisión, no pereza.** QWERTY sirve cuando
hay diez dedos y memoria muscular; con un cursor lo único que importa es poder
contestar «¿dónde está la eme?» sin buscarla, y eso lo contesta el abecedario.
Encima, quien escriba tres palabras a la semana no va a construir memoria
muscular de ninguna distribución: la findabilidad gana a la optimalidad.

**La fila del espacio ocupa ocho celdas.** El espacio es, de largo, el carácter
más frecuente, y así se llega a él bajando desde cualquier columna de la fila de
los números: no hay que apuntar. `⌫` y `✓` están además en la rejilla aunque ya
estén en las teclas de abajo; la redundancia aquí no sobra, es lo que hace que
se descubran.

**Las tildes son la cara larga de la vocal**, no una fila aparte ni un modo:
mantener elegir sobre la `a` escribe `á`, sobre la `n` escribe `ñ`, sobre la `c`
escribe `ç`. Cada celda lleva su cara alterna dibujada pequeña en la esquina,
así que no hay nada que recordar.

**Y las mayúsculas no las pone el usuario: las pone el campo.** La primera
letra va en mayúscula sola, y después de un punto y un espacio también. Es lo
que se quiere el 95 % de las veces («Lentejas», «Repasar Tema 4») y ahorra un
modo entero. Una mayúscula en mitad de una palabra es trabajo de la consola.

**Atrás con el campo vacío cierra**, que es lo que hace cualquier teléfono y
evita tener que gastar otra tecla en «cancelar».

### Por qué va a ir fluido en tinta electrónica

Aquí está el hallazgo que hace que esto sea viable, y conviene no perderlo:
**en el UC8279 el coste de un refresco escala con el ANCHO de la ventana, no
con su alto**, porque una compuerta es una columna del lienzo. Un refresco de
toda la pantalla cuesta 1339 ms y uno rápido 607 ms; una ventana estrecha en X
cuesta una fracción.

Y resulta que **todo lo que cambia mientras se escribe es estrecho en X**:

* **Mover el cursor** cambia dos celdas contiguas. En horizontal son 96 px de
  ancho; en vertical, 48 px. Baratísimo las dos.
* **Escribir una letra** la añade a la derecha de lo que ya había: la ventana
  es el ancho de un carácter, unos 14 px. Borrar, igual.
* Lo único caro es **abrir y cerrar** el teclado, que es cuando aparece y
  desaparece la rejilla entera.

O sea: una palabra no cuesta cuarenta refrescos de pantalla, cuesta **dos
refrescos anchos y cuarenta ventanitas**. Eso es exactamente lo contrario de lo
que esta página temía cuando se escribió.

Y hay un segundo mecanismo que ya existe y que aquí se paga solo: **agrupar**.
Dos pulsaciones iguales dentro de 250 ms llegan como un evento con contador, así
que mantener «derecha» mueve el cursor varias celdas y repinta **una vez**, en
vez de pelear por repintar en cada paso. Lo que haría lento al teclado no es la
tinta: sería repintar una vez por pulsación.

Lo que sí hay que tocar: **el repetir de 600 ms es demasiado lento para
navegar una rejilla**. Dentro del teclado tiene que bajar al entorno de 200 ms
—primera repetición algo más tarde, para no disparar al rozar—. Es un número a
ajustar con el aparato delante, no desde aquí.

### Lo que hay que construir, por orden

1. **`N0_NODO_ENTRADA`, el nodo trece del árbol de vista.** Describe *qué se
   está editando, con qué tope y qué lleva escrito*; **no** describe la
   rejilla. La rejilla es cosa del renderizador del aparato, porque en el móvil
   esto es un `<input>` y el teclado lo pone el sistema.
2. **El renderizador del aparato**: rejilla, cursor, línea de edición, y la
   barra con sus cuatro etiquetas.
3. **Las ventanas parciales**, usando `panel_pintar_parcial`, que está escrito
   y **sin comprobar en el aparato**. Hasta que no se compruebe, el teclado va
   a parecer lento aunque esté bien: el primer paso de verdad es medir ese
   refresco.
4. **El renderizador del móvil**: un `<input>` con el mismo tope.
5. **Después, y solo después, el catálogo como atajo**: enseñar encima del
   teclado hasta tres sugerencias del catálogo de artículos frecuentes
   (`owner: device`, ya en el esquema). Elegir «Leche» de una lista son dos
   pulsaciones y teclearlo son veinticinco; el teclado sigue siendo el último
   recurso, no el primero.

### Lo que no cambia

Nada de esto levanta el alcance de arriba. **Sigue siendo el apaño del súper**:
tope de longitud bajo y visible, la entrada se abre desde una acción explícita
y nunca como paso obligatorio de un flujo, y la consola sigue siendo donde se
escribe de verdad. Que ahora se pueda escribir cómodo no es razón para que haya
que hacerlo.
