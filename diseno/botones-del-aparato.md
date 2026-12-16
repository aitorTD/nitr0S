# Los botones del aparato

Qué teclas tiene el Xteink X4 Classic, a qué pata va cada una, qué hace hoy y
qué es suposición. Escrito el 16-12-2026 con el aparato delante y repasado el
mismo día, cuando el mapa pasó a darle una acción a **todas** las teclas.

---

## El mapa

Siete entradas digitales, todas **activas a nivel bajo** con resistencia de
subida: en reposo se lee 1 y pulsada 0. No hay escalera de resistencias ni ADC
—eso se midió mal y está refutado en el dossier (F-05 y F-29 tachados)—.

| Pata | Nombre en la consola | Dónde está | Qué hace hoy | ¿Comprobado? |
|------|----------------------|------------|--------------|--------------|
| GPIO0 | `lateral-izq?` | Lateral izquierdo | **Arriba** | Sí, responde |
| GPIO7 | `lateral-der?` | Lateral derecho | **Abajo** | Sí, responde |
| GPIO5 | `inferior-1?` | Inferior, 1ª | **Izquierda** | **No: nunca se ha visto cambiar** |
| GPIO2 | `inferior-2?` | Inferior, 2ª | **Derecha** | **No: nunca se ha visto cambiar** |
| GPIO8 | `inferior-3?` | Inferior, 3ª | **OK / Abrir** | Sí, responde |
| GPIO9 | `inferior-4?` | Inferior, 4ª | **Atrás / Dormir** | Sí, responde |
| GPIO3 | `encendido?` | Encendido | **Apagar y encender** | **No: nunca se ha leído en esta unidad** |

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
| **Repetir** | **180 ms** | A partir de la primera. A 600 ms, recorrer las diez columnas del teclado costaba seis segundos |
| **Agrupar** | **250 ms** | Dos pulsaciones iguales seguidas van en un evento con contador, no en dos |

La repetición tiene dos tiempos a propósito: la PRIMERA tarda los 600 ms de
la pulsación larga, para que un roce no dispare una ráfaga, y las siguientes
van a 180, que es la curva de repetición de cualquier teclado. Como se
agrupan antes de llegar a la app, una ráfaga sigue siendo un evento con
contador y UN repintado.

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
| Inferior 1 (GPIO5) | `IZQUIERDA` | repite `IZQUIERDA` |
| Inferior 2 (GPIO2) | `DERECHA` | repite `DERECHA` |
| Inferior 3 (GPIO8) | `ELEGIR` | `ELEGIR_LARGO` — en las listas, **abre el teclado** |
| Inferior 4 (GPIO9) | `ATRAS` | `ATRAS_LARGO` |

**El mapa sale de dónde está cada tecla, no de un orden cualquiera.** Las dos
laterales están en el canto vertical, así que mueven en vertical: arriba la de
arriba, abajo la de abajo. No necesitan rótulo porque su posición ya lo dice.
Las cuatro de abajo están en fila debajo de la barra de acciones, y se leen de
izquierda a derecha igual que se lee la barra: izquierda, derecha, elegir,
atrás. Que la tecla de «izquierda» sea la que está más a la izquierda no es una
convención: es lo único que no hay que aprenderse.

Dos combinaciones de fábrica:

* **Las dos laterales a la vez sincronizan** (`N0_ACT_SINCRONIZAR`). Enciende
  la radio, sube lo que haya, baja lo que haya y la apaga.
* **Las dos de abajo más separadas —inferior 1 e inferior 4— apagan**
  (`N0_ACT_APAGAR`). Es la red de seguridad del botón de encendido: si resulta
  que el MCU no llega a ver GPIO3, se puede apagar igual. Son las dos más
  separadas a propósito, que no se dan juntas por accidente.

Las otras dos combinaciones vienen vacías.

`SINCRONIZAR` es la primera acción que **no la ve ninguna app**: la atiende el
lanzador antes de repartir el evento, igual que «atrás», porque su sentido no
depende de dónde estés. Una app no tiene por qué saber que hay una radio para
que tú puedas encenderla.

**Lo que mantener una tecla hace ya no se elige: se deduce.** Las de mover
repiten; `ELEGIR` y `ATRAS` tienen su acción larga propia porque el núcleo la
tiene; cualquier otra cosa no hace nada al mantenerla, que es lo correcto para
algo que no se debe repetir —mantener «sincronizar» encendería la radio cada
600 ms—.

El núcleo solo ve acciones: no sabe que hay siete botones ni cómo están
cableados. La lista está **cerrada** y son quince: `SIGUIENTE`, `ANTERIOR`,
`ELEGIR`, `ATRAS`, `MENU`, `1`, `2`, `3`, `4`, `ELEGIR_LARGO`, `ATRAS_LARGO`,
`SINCRONIZAR`, `IZQUIERDA`, `DERECHA`, `APAGAR`. `MENU` y las cuatro numeradas
existen en el núcleo y **hoy no las produce ninguna tecla de fábrica**: son
exactamente los huecos a los que puede ir a parar una tecla o una combinación.

**Las acciones nuevas se añaden siempre al final de la lista**, y eso no es
pereza: el número de la acción es lo que se guarda en la NVS dentro del mapa de
teclas. Meter una en medio le cambiaría el significado a todos los mapas ya
guardados, y el aparato arrancaría haciendo otra cosa con las mismas teclas.

Y `IZQUIERDA` y `DERECHA` se llaman así —direcciones— y no «página anterior» o
«página siguiente» a propósito: en una lista significan página, en el editor de
teclas significan «el valor de antes / el de después», y en el teclado que
viene significarán columna. Una acción que se llama por su dirección sirve en
las tres; una que se llama por lo que hace en las listas, no.

Qué hace cada acción depende de la pantalla. En el inicio, `ATRAS` es
«Dormir». En Ajustes, `ELEGIR_LARGO` sobre la fila de la pantalla es «Calibrar
pantalla».

## La barra de abajo son cuatro huecos, uno por tecla

La barra de acciones se repartía antes entre las acciones que declarase la
pantalla, y la primera solía ser «Arriba». Pero «Arriba» la hace una tecla
**lateral**, no la fila de abajo que la barra tiene justo encima: la barra
estaba señalando a la tecla equivocada. Eso explica buena parte del «no me
entero de cuál es cuál».

Ahora la barra tiene **siempre cuatro huecos del mismo ancho**, uno encima de
cada tecla de abajo, y cada etiqueta se pinta en el hueco de la tecla que de
verdad la produce (`n0_tecla_de_accion` lo busca en el mapa que haya puesto, no
en el de fábrica). Si una acción no la produce ninguna tecla de abajo —porque
la hace una lateral o una combinación— **no se pinta**: un hueco vacío no dice
nada, y una etiqueta en el primer hueco libre diría que ese botón hace algo que
no hace.

Consecuencia práctica, y conviene no olvidarla: cada hueco mide 480/4 = 120 px
menos el relleno, y la tipografía de la barra gasta unos 10 px por carácter, así
que **una etiqueta de barra no pasa de unos 10 caracteres**. «Sincronizar» no
cabe y «Sinc. ya» sí. No hay que acordarse: `n0_etiqueta_cabe` lo comprueba en
las pruebas sobre todas las pantallas de muestra, y falla si alguien se pasa.

### Y una segunda línea para lo que hace MANTENER

Lo que hace mantener un botón estaba en esta página y en ningún sitio del
aparato, que es justo lo que no sirve. Era un agujero de verdad: el teclado se
abre manteniendo «elegir», y nada en la pantalla lo decía.

Ahora cada hueco puede llevar **dos líneas**: arriba lo que hace pulsar y
abajo, con un punto delante, lo que hace mantener.

```
   Pág. -      Pág. +      Marcar      Atrás
                          ·Añadir
```

El punto es lo que distingue «mantener» de «pulsar» sin gastar una palabra, y
cabe en un hueco de diez caracteres. La segunda línea solo sale si la pantalla
declara las dos acciones y si no son la misma: las teclas de mover repiten al
mantenerlas, y «·Abajo» debajo de «Abajo» sería ruido. Cuando ningún hueco
tiene segunda línea, la barra se centra como antes; cuando alguno la tiene,
todas las primeras líneas se alinean con ella, porque una barra a dos alturas
se lee como dos cosas distintas.

## Cambiar el mapa

**Ajustes › Teclas y combinaciones.** Doce filas, una página, el mapa entero a
la vez: una fila por tecla, una por combinación, una para restaurar fábrica, y
arriba del todo **«¿Cuál es cuál?»**.

Arriba y abajo mueven, **izquierda y derecha cambian el valor de la fila en un
sentido y en el otro**, `ELEGIR` lo pasa hacia delante como antes, `ATRAS`
guarda y sale, `ATRAS_LARGO` sale sin guardar y relee lo que tenga el aparato.
Los dos sentidos hacen falta desde que hay dieciséis valores por los que pasar:
con uno solo, bajarse una posición costaba quince pulsaciones.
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

## El botón de encendido

**Mantenerlo apaga el aparato. Volverlo a mantener lo enciende.** Un roce no
hace nada: hay que aguantar **1,2 s** (`BOTONES_APAGAR_MS`).

Al apagar, por ese orden: se cierran las apps —cada una recibe su `parar()` y
guarda—, se vuelca el registro a la flash, se pinta la **pantalla de apagado**
con un refresco completo, se apaga la radio, se duerme el panel y se entra en
sueño profundo. La pantalla se pinta **antes** de dormir el panel porque la
tinta no gasta nada en mantener lo que tiene: lo que quede en el cristal es lo
que se va a ver durante días. Y se usa el refresco completo, aunque tarde 1,3 s,
porque es la pantalla que más tiempo va a estar puesta y un fantasma aquí se
queda semanas.

Al encender, el botón despierta el aparato por `ext1` y lo primero que hace el
arranque es **volver a mirar si se sigue apretando** durante esos 1,2 s. Si no,
vuelve al sueño sin pintar nada: el aparato apagado en un bolsillo no se
enciende solo. Si sí, el arranque se trata a sí mismo como un arranque en frío,
que es lo que es.

**Apagar es dormir, y no es una trampa.** En este aparato no puede ser otra
cosa: GPIO3 es una pata de *strapping* y no se puede sacar como salida, así que
no hay forma de que el firmware corte la corriente. Pero es que tampoco hace
falta: el cristal no gasta nada en mantener la imagen y el ESP32 en sueño
profundo consume decenas de µA. La diferencia que sí se nota es otra: **del
sueño normal despierta cualquier tecla; de apagado despierta solo el botón de
encendido**, y solo si se mantiene. La marca de «estoy apagado» vive en
`RTC_DATA_ATTR`, que es la única memoria que sobrevive al sueño profundo, y un
sueño normal la borra.

El botón de encendido está **fuera del mapa configurable** a propósito, y no es
una excepción caprichosa: tiene que seguir funcionando con el aparato apagado,
y apagado no hay mapa que leer porque no hay firmware corriendo. Lo mira
`botones.c` con su propio reloj, al lado del muestreo de los demás.

**Y lo que no está comprobado:** que el MCU llegue a leer GPIO3. Está en
`PATA_PROHIBIDA` —es pata de arranque y selector de JTAG—, leerla como entrada
después de arrancar es inofensivo, pero que el botón del plástico llegue hasta
ella sale del perfil del SDK FreeInk, donde figura como «DE FUERA», no de una
medida. Si resulta que no llega, esto simplemente no se dispara nunca y queda
la combinación de fábrica (inferior 1 + inferior 4) para apagar. Lo cierra el
mismo experimento de un minuto de arriba: `botones_vigilar()` ya mira las siete
patas, GPIO3 incluida.

## Las teclas fuera del firmware

Dos cosas pasan antes de que el firmware tenga nada que decir:

* **Mantener Atrás (GPIO9) al arrancar** devuelve el aparato al **firmware de
  fábrica**. Lo mira `selector.c` nada más arrancar, tres veces con 20 ms de
  separación para no confundir un rebote del enchufe con una intención. Es el
  camino de vuelta y por eso se mira lo primero, antes de que corra código que
  pueda fallar. *Escrito y grabado, nunca probado.*
* **Despertar del sueño profundo** lo hacen GPIO0, 7, 8, 9 y el de encendido
  (GPIO3) por `ext1`, cualquiera a nivel bajo. El de encendido entra en la
  máscara del sueño normal porque si no, mantenerlo con el aparato dormido no
  haría nada y parecería averiado; estando, despierta como cualquier otra tecla
  y, si se sigue manteniendo, el bucle ve el aguante y apaga de verdad. GPIO5 y
  GPIO2 **no despiertan** el aparato; si se confirma que existen habrá que
  añadirlas a esa máscara.

Y una advertencia que está en el código y conviene no perder: **GPIO0 es el
botón BOOT**. Leerlo como entrada es lo que hace el firmware de fábrica y no
afecta al arranque; lo que no se puede es escribirlo ni tenerlo a masa en el
instante del reinicio.

## Lo que viene

El editor está escrito y compila; **falta probarlo en el aparato**, y falta lo
único que no se puede hacer desde aquí:

1. Cerrar el mapa físico con el experimento de arriba, y averiguar si GPIO5 y
   GPIO2 son teclas de verdad. Ahora importa más que antes: de fábrica llevan
   `IZQUIERDA` y `DERECHA`, y de ellas depende que el teclado tenga navegación
   en cuatro direcciones sin modos.
2. Si GPIO5 y GPIO2 resultan ser teclas, añadirlas a la máscara de `ext1` para
   que también despierten del sueño profundo.
3. Comprobar en el aparato si se lee GPIO3. De eso depende que mantener el
   botón de encendido apague y encienda, o que haya que apagar con la
   combinación.
