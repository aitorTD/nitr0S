# Teclado en el aparato

**CONSTRUIDO el 16-12-2026; con palabras sugeridas desde el 25-12-2026.** La primera mitad
de esta página —alcance, qué mueve en el modelo— se escribió antes de que el
aparato pintara un píxel, para que el renderizador y el árbol de vista no se
diseñaran de una forma que lo impidiera después. La segunda mitad es del
16-12-2026, y lo que describe ya está escrito y compila: el nodo, la máquina
de escribir, la rejilla, el renderizador y las apps que la usan.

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

## El teclado (16-12-2026)

Las tres condiciones que esta página puso para empezar están cumplidas: el
panel pinta, hay apps de lista que se leen y hay refresco parcial. Así que
aquí está el teclado.

**Dónde vive cada cosa:**

| | |
|---|---|
| `firmware/nucleo/teclado.h/.c` | la rejilla como DATO y la máquina de escribir |
| `firmware/nucleo/vista.h` | `N0_NODO_ENTRADA`, el nodo diecisiete |
| `firmware/nucleo/render.c` | el dibujo de la rejilla y de la línea de texto |
| `firmware/nucleo/app.h`, `almacen.c` | `crear` y `texto_fijar`, los dos servicios que faltaban |
| `firmware/apps/listas.c`, `tareas.c` | quien lo abre |
| `firmware/esp32/.../nitr0s.c` | la ventana estrecha de refresco |

### Lo que lo hace fácil: el mapa de botones ya da cuatro direcciones

Un teclado en rejilla necesita moverse en cuatro direcciones, y hasta hoy el
aparato solo tenía dos. Al medir el mapa aparecieron las otras dos: GPIO5 y
GPIO2 no eran patas fantasma, eran dos teclas a las que el firmware no daba
ninguna acción. Con ellas salen las cuatro direcciones **sin inventar ningún
modo**:

| Tecla | Dónde está | En el teclado |
|-------|-----------|---------------|
| Lateral izquierda (GPIO0) | lado izquierdo | columna a la **izquierda**, repitiendo |
| Lateral derecha (GPIO7) | lado derecho | columna a la **derecha**, repitiendo |
| Inferior 1 (GPIO9) | abajo, 1ª | **borra** un carácter |
| Inferior 1, mantenida | | cierra y **guarda** |
| Inferior 2 (GPIO8) | abajo, 2ª | **escribe** la celda |
| Inferior 2, mantenida | | escribe su **cara alterna** (la mayúscula) |
| Inferior 3 (GPIO5) | abajo, 3ª | fila de **arriba**, repitiendo |
| Inferior 4 (GPIO2) | abajo, 4ª | fila de **abajo**, repitiendo |

Las dos laterales mueven en horizontal, cada una hacia su lado, y las dos de
abajo a la derecha mueven en vertical aunque estén en fila. Parece del revés
escrito; con el aparato en la mano no lo es, porque las dos de la derecha caen
bajo el pulgar derecho y moverse por las filas es lo que más se repite.

**El teclado no necesita ninguna acción nueva.** Usa las ocho que ya existen
—`ANTERIOR`, `SIGUIENTE`, `IZQUIERDA`, `DERECHA`, `ELEGIR`, `ELEGIR_LARGO`,
`ATRAS`, `ATRAS_LARGO`— y por tanto respeta el mapa que tenga puesto cada uno:
si alguien se cambia las teclas, el teclado se cambia con ellas. Eso es lo que
se gana con que el núcleo solo vea acciones.

Y como son las mismas acciones de siempre, **la barra de cuatro huecos enseña
el teclado sola**, cada etiqueta encima de su tecla de verdad:

```
   Borrar      Escribir    Arriba      Abajo
  ·Guardar   ·Mayúscula
```

No hay que explicar nada. Las dos laterales no salen en la barra porque la
barra está encima de la fila de abajo y solo puede hablar de ella; de las
laterales habla su posición.

### La rejilla

Cinco filas de diez celdas de 48 px: 480 × 240 px pegadas abajo, justo encima
de la barra. Encima de la rejilla, una línea con el texto que se está
escribiendo y un cursor de bloque. El resto de la pantalla sigue siendo la
lista, que no se tapa: ves lo que estás añadiendo y dónde.

```
  a b c d e f g h i j        manteniendo, la mayúscula:  a→A  b→B  …
  k l m n o p q r s t
  u v w x y z . , - ?        los signos dan otro:        ?→ñ
  0 1 2 3 4 5 6 7 8 9        los números, un símbolo de contraseña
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

**La cara larga de cada celda es su MAYÚSCULA, sin excepciones.** Cada celda
la lleva dibujada pequeña en la esquina, así que no hay modo que conmutar ni
nada que recordar: se mantiene y sale la mayúscula. Los símbolos de una
contraseña son la cara larga de los dígitos.

**No hay tildes, y se quitaron el 20-12-2026.** Las había: la cara larga de
`a e i o u` era `á é í ó ú`. Eso dejaba sin forma de escribir `A`, `E`, `I`,
`O` ni `U` mayúsculas, lo que no se nota apuntando lentejas y se notó a la
primera contraseña de wifi: la clave de fábrica de casi cualquier router son
mayúsculas y dígitos. Lo decidió el autor en una frase —«no pasa nada por
escribir palabras sin tildes»— y es la decisión correcta: una lista de la
compra sin tildes se entiende igual, y una clave a la que le falta una letra
no entra.

**La eñe se queda**, en la cara larga del `?`. No es una tilde, es una letra, y
«mañana» o «cumpleaños» son de las cosas que de verdad se escriben aquí. Pierde
el sitio el `¿`, que es el signo que menos falta hace en un aparato donde
escribir cuesta una pulsación por letra.

Lo que NO está: la diéresis (`ü`), las mayúsculas acentuadas y la `Ñ`. Para eso
está la consola.

**Y la mayúscula inicial no la pone el usuario: la pone el campo.** La primera
letra va en mayúscula sola, y después de un punto y un espacio también. Es lo
que se quiere el 95 % de las veces («Lentejas», «Repasar Tema 4») y ahorra un
modo entero.

Pero es una propiedad DEL CAMPO, no del teclado: un artículo de la compra la
lleva y una contraseña de wifi NO, porque ahí una mayúscula de más es una
contraseña mala. Lo decide quien abre la entrada, en un argumento.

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

### Lo que cambió al construirlo

Cuatro cosas, y las cuatro se descubrieron escribiéndolo:

**1. Las flechas no existen.** `←` y `→` no están en JetBrains Mono, así que
la barra dice «Izq.» y «Der.». Dibujarlas habría costado dos glifos más en
flash para decir lo mismo.

**2. La barra enseña lo que hace MANTENER.** Era el agujero de verdad: el
teclado se abre manteniendo «elegir», y mantener un botón estaba documentado
y en ningún sitio del aparato. Ahora cada hueco de la barra puede llevar una
segunda línea con un punto delante —`Marcar` / `·Añadir`— y solo sale si la
pantalla declara las dos cosas y si no son la misma. Esto no es del teclado:
lo arregla en todas las pantallas a la vez.

**3. La ventana estrecha de refresco no hace falta pedirla.** El plan era que
el teclado dijera qué rectángulo había cambiado. Resultó mejor al revés: el
shell guarda una FIRMA por cada columna de bytes del lienzo —240 bytes, no
los 48 KB del lienzo anterior— y después de pintar compara. Si lo que cambió
cabe en 160 px de ancho, manda solo esa franja; si no, barre como siempre. Y
si no cambió nada, no barre: medio segundo de parpadeo para enseñar lo mismo
era el peor gasto que había.

El teclado no sabe nada de esto y no tiene por qué. Cualquier pantalla que
cambie poco en horizontal se abarata sola.

**4. Repetir a 600 ms no servía.** Mantener una tecla emitía una repetición
cada 600 ms, que es el mismo umbral de «esto es una pulsación larga».
Recorrer las diez columnas de la rejilla costaba seis segundos. Ahora la
primera repetición sigue tardando 600 ms —para que un roce no dispare nada—
y las siguientes van a 180, que es la curva de cualquier teclado. Como las
repeticiones se agrupan antes de llegar a la app, una ráfaga sigue siendo un
evento con contador y UN repintado.

### Cómo se abre

Manteniendo **«elegir»**: en Compra añade un artículo y en Recordatorios apunta un
recordatorio. Es la única pulsación larga que quedaba libre en una lista, y
por eso es esa.

**Corregir** una fila que ya existe abre el mismo teclado con su texto puesto.
Hoy no la produce ninguna tecla de fábrica —no queda ninguna libre—, así que
es `N0_ACT_1`, para quien se la ponga en una combinación desde Ajustes. Está
escrita porque el trabajo era el mismo.

Topes: 24 caracteres un artículo, 60 un recordatorio, 240 un renglón de una nota. Se enseñan en la
esquina de la línea de texto, porque un tope invisible es una pared en la
oscuridad.

Un recordatorio escrito en el aparato **va sin hora**. Ponerle una inventada
sería peor que no ponerle ninguna; la hora se pone desde la consola, que es
donde hay con qué elegirla.

### Las palabras sugeridas (25-12-2026)

La rejilla cuesta unas cuatro pulsaciones por letra, y una frase de setenta son casi
trescientas. Encima de ella salen **hasta seis palabras que empiezan por lo que se lleva
escrito**, en dos filas de tres. Se sube con el cursor, «Escribir» pone la palabra entera y su
espacio, y se sigue.

* **Nada cambia de oficio.** Los seis botones hacen lo mismo que en la rejilla, y lo que se
  teclea es lo que se ve: escribir una letra nunca toca las de antes. Quien no mire las
  sugerencias escribe como siempre.
* **Ahorran un 46 % de las pulsaciones**, en las frases de `test_teclado_sugiere`. Una
  fila de tres ahorraba menos, y tres filas de dos, lo mismo que dos de tres.
* **Las tildes y las eñes las pone el diccionario**: «manan» sugiere «mañana». La que ya está
  escrita entera y solo le falta la tilde sale la primera.
* **Con la palabra sin empezar salen las seis más corrientes** (de, la, que, el, en, y), que son
  casi la mitad de una frase. Detrás de un punto, no.
* **Un punto o una coma se pegan a la palabra sugerida**, y Borrar recién puesta la deshace y
  vuelve a las letras que había.
* **Lo que no conoce se aprende** al acabar de escribirlo, y la próxima vez sale detrás de la
  primera. Caben 1 KB; cuando no caben se van las primeras. Se guardan en el aparato, no se
  sincronizan, y en Ajustes › Teclado se pueden olvidar.
* **Las contraseñas ni sugieren ni aprenden**: no están en ningún diccionario, y no tienen que
  acabar en la lista de aprendidas.
* Se pueden quitar en Ajustes › Teclado.

El diccionario son 32 944 palabras en orden alfabético y en bloques de 64; de cada una se guarda
solo lo que no comparte con la de antes. Desde el 25-12-2026 va además comprimido en tiras de 4 KB:
son 73 KB, y buscar abre solo la tira que toca, entre 7 y 20 ms en el aparato.

**Hubo otro, el rápido, del 23 al 25-12-2026**: una pulsación por letra en cuatro teclas de seis u
ocho letras cada una, y el diccionario decidía la palabra. Gastaba la mitad de pulsaciones que
este y no se entendía: pulsabas la de la C y ponía «Católica», y había que fiarse de que al final
saldría lo que querías. Se quitó en cuanto se usó un rato. **Menos pulsaciones no es más rápido si
hay que pararse a pensar en cada una.**

### Lo que queda

**El catálogo como atajo**: que en Compra las sugerencias sean primero los artículos frecuentes.

Lo que tarda el cristal en repintar una tecla está medido en
[fantasmas y refresco](fantasmas-y-refresco.md#medido-en-el-cristal-la-cuenta-de-arriba-estaba-mal-20-12-2026-por-la-noche).

### Lo que no cambia

Nada de esto levanta el alcance de arriba. **Sigue siendo el apaño del súper**:
tope de longitud bajo y visible, la entrada se abre desde una acción explícita
y nunca como paso obligatorio de un flujo, y la consola sigue siendo donde se
escribe de verdad. Que ahora se pueda escribir cómodo no es razón para que haya
que hacerlo.
