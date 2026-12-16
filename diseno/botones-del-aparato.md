# Los botones del aparato

Qué teclas tiene el Xteink X4 Classic, a qué pata va cada una, qué hace hoy y
qué es suposición. Escrito el 16-12-2026 con el aparato delante.

---

## El mapa

Siete entradas digitales, todas **activas a nivel bajo** con resistencia de
subida: en reposo se lee 1 y pulsada 0. No hay escalera de resistencias ni ADC
—eso se midió mal y está refutado en el dossier (F-05 y F-29 tachados)—.

| Pata | Nombre en la consola | Dónde está | Qué hace hoy | ¿Comprobado? |
|------|----------------------|------------|--------------|--------------|
| GPIO0 | `lateral-izq?` | Lateral izquierdo | **Arriba** | Sí, responde |
| GPIO7 | `lateral-der?` | Lateral derecho | **Abajo** | Sí, responde |
| GPIO5 | `inferior-1?` | Inferior, 1ª | *nada* | **No: nunca se ha visto cambiar** |
| GPIO2 | `inferior-2?` | Inferior, 2ª | *nada* | **No: nunca se ha visto cambiar** |
| GPIO8 | `inferior-3?` | Inferior, 3ª | **OK / Abrir** | Sí, responde |
| GPIO9 | `inferior-4?` | Inferior, 4ª | **Atrás / Dormir** | Sí, responde |
| GPIO3 | `encendido?` | Encendido | Lo lleva el hardware | No se usa desde el firmware |

**Lo que sabemos y lo que suponemos.** Que GPIO0, 7, 8 y 9 son teclas está
comprobado: se pulsan y la consola lo dice. **Dónde está cada una en el
plástico es una suposición** heredada del perfil del SDK FreeInk; por eso los
nombres llevan interrogación. Y de GPIO5 y GPIO2 solo sabemos que existen en el
perfil: en ninguna sesión han cambiado de estado, así que no está decidido si
son dos teclas que nadie ha pulsado todavía o dos teclas que esta unidad no
lleva.

**El experimento que lo cierra, y cuesta un minuto:** enchufar, abrir la
consola (`herramientas/aparato.sh consola nitr0s`) y pulsar una por una todas
las teclas del plástico de izquierda a derecha. Cada cambio escribe una línea
`botones: patas: GPIO7(lateral-der?)`. Lo que salga es el mapa de verdad de
ESTA unidad, y entonces se quitan las interrogaciones de la tabla.

Esa vigilancia está siempre encendida y solo escribe cuando algo cambia, así
que no ensucia nada.

## Cómo se comportan

### Los tiempos

| | | Por qué |
|---|---|---|
| **Muestreo** | cada **5 ms** | En su propio temporizador, no en el bucle. El bucle se bloquea 600 ms pintando y antes se comía las pulsaciones cortas |
| **Antirrebote** | **30 ms** | Hacen falta dos muestras seguidas iguales |
| **Pulsación larga** | **600 ms** | «A propósito» sin llegar a «se me ha quedado pillado» |
| **Agrupar** | **250 ms** | Dos pulsaciones iguales seguidas van en un evento con contador, no en dos |

Agrupar y no descartar es deliberado: la tinta tarda 600 ms en refrescar y en
ese rato caben cuatro «abajo». Descartarlos hace que el aparato parezca roto;
agruparlos hace que baje cuatro filas de una vez, que es lo que se pidió.

### Cuándo se emite la acción

No es igual para todas, y la diferencia se nota:

* **Una tecla cuya pulsación corta y la larga hacen lo mismo, y que no
  aparece en ninguna combinación, emite AL PULSAR.** No hay nada que esperar a
  ver. Es el caso de arriba y abajo de fábrica: mantenerlas repite cada 600 ms.
  Esperar al soltar regalaba los 150-200 ms que dura la pulsación en cada
  movimiento del menú, encima de los 600 del refresco.
* **Cualquier otra emite AL SOLTAR**, o a los 600 ms si sigues apretando. No
  queda otra: emitir al pulsar haría imposible distinguir la pulsación larga,
  o dispararía la tecla sola justo antes de la combinación que la incluye.

Esto ya no está cableado a «arriba y abajo»: lo decide `responde_al_pulsar()`
mirando el mapa que haya puesto. Si le pones una acción larga distinta a la
tecla de bajar, esa tecla pasa sola a emitir al soltar.

### Dos a la vez

**Si las dos teclas forman una combinación configurada, se dispara la
combinación** —una sola vez, mientras sigan apretadas— y al soltar no se emite
ninguna de las dos por separado. Si no forman ninguna, no pasa nada hasta que
sueltes, y entonces no se emite nada: dos dedos a la vez sin combinación
asignada sigue siendo un accidente, no una intención.

El antirrebote se aplica a la **máscara entera**, no a cada tecla por su lado,
que es lo que permite que dos teclas pulsadas con unos milisegundos de
diferencia cuenten como simultáneas.

**Y una tecla que está en una combinación espera 80 ms en vez de 30.** Es el
precio de que las dos laterales sincronicen sin dejar de responder al pulsar.
Dos pulgares no caen a la vez: caen con unas decenas de milisegundos entre
medias, así que hay que esperar un poco a ver si llega la segunda. Esperar a
soltar habría costado los 150-200 ms que dura una pulsación, y justo en las dos
teclas que más se usan.

Si la segunda llega más tarde de esos 80 ms salen las dos cosas: el movimiento
suelto y la combinación. Es el precio de responder rápido.

## Lo que hace cada acción

De fábrica:

| Tecla | Corta | Larga |
|-------|-------|-------|
| Lateral izq. (GPIO0) | `ANTERIOR` | repite `ANTERIOR` |
| Lateral der. (GPIO7) | `SIGUIENTE` | repite `SIGUIENTE` |
| Inferior 1 (GPIO5) | sin uso | sin uso |
| Inferior 2 (GPIO2) | sin uso | sin uso |
| Inferior 3 (GPIO8) | `ELEGIR` | `ELEGIR_LARGO` |
| Inferior 4 (GPIO9) | `ATRAS` | `ATRAS_LARGO` |

Y una combinación de fábrica: **las dos laterales a la vez sincronizan**
(`N0_ACT_SINCRONIZAR`). Enciende la radio, sube lo que haya, baja lo que haya y
la apaga. Las otras tres combinaciones vienen vacías.

`SINCRONIZAR` es la primera acción que **no la ve ninguna app**: la atiende el
lanzador antes de repartir el evento, igual que «atrás», porque su sentido no
depende de dónde estés. Una app no tiene por qué saber que hay una radio para
que tú puedas encenderla.

**Lo que mantener una tecla hace ya no se elige: se deduce.** Las de mover
repiten; `ELEGIR` y `ATRAS` tienen su acción larga propia porque el núcleo la
tiene; cualquier otra cosa no hace nada al mantenerla, que es lo correcto para
algo que no se debe repetir —mantener «sincronizar» encendería la radio cada
600 ms—.

El núcleo solo ve acciones: no sabe que hay seis botones ni cómo están
cableados. La lista está **cerrada** y son once: `SIGUIENTE`, `ANTERIOR`,
`ELEGIR`, `ATRAS`, `MENU`, `1`, `2`, `3`, `4`, `ELEGIR_LARGO`, `ATRAS_LARGO`.
`MENU` y las cuatro numeradas existen en el núcleo y **hoy no las produce
ninguna tecla de fábrica**: son exactamente los huecos a los que puede ir a
parar una tecla sin uso o una combinación.

Qué hace cada acción depende de la pantalla. En el inicio, `ATRAS` es
«Dormir». En Ajustes, `ELEGIR_LARGO` sobre la fila de la pantalla es «Calibrar
pantalla».

## Cambiar el mapa

**Ajustes › Teclas y combinaciones.** Doce filas, una página, el mapa entero a
la vez: una fila por tecla, una por combinación, una para restaurar fábrica, y
arriba del todo **«¿Cuál es cuál?»**.

Arriba y abajo mueven, `ELEGIR` da la vuelta al valor de la fila, `ATRAS`
guarda y sale, `ATRAS_LARGO` sale sin guardar y relee lo que tenga el aparato.
Mantener `ELEGIR` solo sirve en una fila de combinación, y la propia fila lo
dice mientras esté vacía.

### «¿Cuál es cuál?»

Las teclas de este aparato no llevan nada escrito y **su posición en el
plástico es una suposición**, así que ningún rótulo puede contestar a esa
pregunta. La contesta el aparato: eliges esa fila, pulsas una tecla, y te dice
cuál es y te lleva hasta su fila.

Por debajo es `teclas_escuchar()`, el único servicio que entrega una pulsación
EN CRUDO —`N0_EV_TECLA`, con un mapa de bits de todo lo que llegó a estar
pulsado a la vez—. Es la excepción a «el núcleo nunca ve botones» y está
acotada por los dos lados: llega UNA y se desarma sola, y además **caduca a los
diez segundos** aunque nadie pulse. Mientras está armada las teclas no hacen lo
suyo, así que esa caducidad no es comodidad: es lo que impide que el aparato se
quede mudo porque la app que lo pidió se fue.

La misma máquina sirve para las dos preguntas: con una tecla contesta «cuál es
esta», y con dos a la vez contesta «qué dos teclas son», que es como se monta
una combinación sin tener que adivinar qué es «Inferior 2».

### El seguro contra quedarse fuera

Un mapa que no tenga alguna forma de hacer `ELEGIR`, `ATRAS`, `SIGUIENTE` y
`ANTERIOR` deja el aparato inmanejable, y encima inmanejable *para siempre*,
porque tampoco se puede volver a esta pantalla a arreglarlo. Hay **tres
puertas** y todas comprueban lo mismo (`n0_teclas_utilizable`):

1. El editor se niega a guardar y dice en pantalla qué acción falta.
2. El servicio del firmware lo vuelve a comprobar antes de tocar la NVS.
3. Al arrancar, si lo guardado no es utilizable **se descarta** y se queda el
   mapa de fábrica. Un mapa roto por una escritura a medias o por una versión
   vieja no puede dejar el aparato muerto.

Una combinación cuenta como forma de hacer una acción; una combinación vacía,
no.

## Las teclas fuera del firmware

Dos cosas pasan antes de que el firmware tenga nada que decir:

* **Mantener Atrás (GPIO9) al arrancar** devuelve el aparato al **firmware de
  fábrica**. Lo mira `selector.c` nada más arrancar, tres veces con 20 ms de
  separación para no confundir un rebote del enchufe con una intención. Es el
  camino de vuelta y por eso se mira lo primero, antes de que corra código que
  pueda fallar. *Escrito y grabado, nunca probado.*
* **Despertar del sueño profundo** lo hacen las cuatro teclas mapeadas —GPIO0,
  7, 8 y 9— por `ext1`, cualquiera a nivel bajo. GPIO5 y GPIO2 **no despiertan**
  el aparato; si se les da uso habrá que añadirlas a esa máscara.

Y una advertencia que está en el código y conviene no perder: **GPIO0 es el
botón BOOT**. Leerlo como entrada es lo que hace el firmware de fábrica y no
afecta al arranque; lo que no se puede es escribirlo ni tenerlo a masa en el
instante del reinicio.

## Lo que viene

El editor está escrito y compila; **falta probarlo en el aparato**, y falta lo
único que no se puede hacer desde aquí:

1. Cerrar el mapa físico con el experimento de arriba, y averiguar si GPIO5 y
   GPIO2 son teclas de verdad. Mientras no se sepa, el editor las enseña como
   «Inferior 1» e «Inferior 2» sin uso: darles una acción es inofensivo si no
   existen, pero tampoco servirá de nada.
2. Si GPIO5 y GPIO2 resultan ser teclas, añadirlas a la máscara de `ext1` para
   que también despierten del sueño profundo.
