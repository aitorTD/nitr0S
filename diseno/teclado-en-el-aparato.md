# Teclado en el aparato

**Decisión tomada, construcción aplazada.** Se escribe ahora para que el
renderizador y el árbol de vista no se diseñen de una forma que lo impida
después; eso cuesta diez minutos hoy y un rediseño si se descubre tarde.

---

## Qué lo hace posible

Dos hechos del aparato de verdad, no suposiciones:

* **F-32: hay refresco parcial, y es cómodo a la vista.** Es la condición
  necesaria. Con refresco completo en cada tecla —uno o dos segundos de
  destello— escribir sería inviable y esta página no existiría.
* **El firmware de fábrica ya lo hace.** En la tarjeta hay un `XTData/ime`:
  alguien ya escribió un método de entrada para este panel y estos cuatro
  botones. No es una pregunta de si el hardware da para ello.

## El coste de verdad no es pintar: es navegar

Cuatro botones. Cualquier teclado en pantalla acaba siendo un cursor moviéndose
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

## Lo que hace falta construir

* **Un tipo de nodo nuevo en el árbol de vista.** Son doce y están cerrados a
  propósito; el decimotercero es una decisión, no un detalle. Tendrá que
  describir *qué se está editando y con qué tope*, no *cómo se dibuja el
  teclado*: lo segundo es del renderizador, y en el móvil será el teclado del
  sistema, no una rejilla.
* **Dos renderizadores, como todo lo demás.** En el aparato, rejilla y cursor.
  En el móvil, un `<input>`. Es justo el caso donde la separación entre árbol
  y renderizador se paga sola.
* **Refresco parcial de verdad en el renderizador en C**, que hoy no existe:
  se pinta el framebuffer entero. El teclado es la primera pantalla que lo
  necesita de verdad, y por eso no es la primera que hay que escribir.

## Cuándo

**No ahora.** El aparato todavía no sabe pintar un píxel: faltan las patas del
panel. El teclado es la pantalla más exigente de todo el proyecto —cursor,
rejilla, refresco parcial bien usado— y sería la primera que se escribe. Mal
orden.

El orden que sí: patas del panel → pintar algo → una app de lista que se lea →
refresco parcial → y entonces el teclado.
