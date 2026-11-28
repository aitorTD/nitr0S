# nitr0S — diseño de pantallas

**Todo el diseño visual, en un sitio y en orden.** Cada pantalla se boceta a
mano, se diseña aquí y se queda aquí hasta el día de aplicarla al aparato.

**Nada de este archivo está aplicado al código.** Ni al firmware, ni a la app
del móvil, ni a las maquetas. Es el plano, no la obra.

Las imágenes están dibujadas con las tipografías reales, a 480 × 800 y
umbralizadas a un bit, que es exactamente lo que hace el e-ink. Son lo que se
verá, no una idea de lo que se vería.

Para regenerarlas: `python3 generar.py` (las instrucciones para bajar las tres
tipografías están al principio de ese fichero).

| Pantalla | Estado |
| --- | --- |
| [01 — Arranque](#01--arranque) | cerrada |
| [02 — Inicio](#02--inicio) | propuesta |

---

# Sistema

Lo que vale para todas las pantallas. Si algo se repite en dos, vive aquí.

## El panel

480 × 800, **un bit**, 217 PPI, vertical. Sin táctil, cuatro botones. Los
números salen de `firmware/nucleo/panel.h`, donde está también de dónde se
dedujeron.

No hay grises. Lo que en una pantalla normal sería un gris, aquí es **negro,
blanco o trama**. Eso no es una limitación a sortear: es el material.

## Tipografías

| Uso | Familia | Licencia |
| --- | --- | --- |
| Logo `nitr0S` | **Geist Pixel** | OFL |
| Títulos y textos secundarios | **Michroma** | OFL |
| Resto de textos | **Cantata One** | OFL |

Las tres están en Google Fonts y las tres son **OFL**, comprobado en los
`METADATA.pb` del repositorio de Google Fonts, y las tres cubren el español
entero —acentos, eñe, signos de apertura—, también comprobado. La OFL permite
empotrarlas y redistribuirlas con dos condiciones que aquí aplican: no
venderlas por separado y no usar los nombres reservados en una versión
modificada. El aparato no embarca la fuente sino un mapa de bits generado a
partir de ella, que es obra derivada: hay que conservar copyright y licencia
junto a los ficheros generados, como ya se hace en `firmware/nucleo/fuente_*.c`.

### Lo que hay que saber de cada una

**Geist Pixel es matricial**: sus trazos son puntos cuadrados separados. En
positivo y a tamaño grande se ve como un contorno punteado; **en negativo los
puntos se cierran y forman trazo sólido**. Por eso el logo va en blanco sobre
negro y no al revés. El cero sale **barrado**: el logo se lee `nitrØS`,
aceptado a sabiendas.

**Michroma es ancha.** Medido sobre los 456 px útiles:

| | a 20 px | a 26 px |
| --- | --- | --- |
| Michroma, mayúsculas | ~24 caracteres | — |
| Michroma, minúsculas | — | 27 caracteres |
| Cantata One | — | 33 caracteres |

Para etiquetas cortas sobra sitio; para textos largos va justa. Rinde bastante
mejor **en mayúsculas y con el espaciado abierto**, que es como se usa aquí: a
eso se debe el aire de panel de instrumentos, sin añadir ni un adorno.

**Cantata One** es la que lleva el contenido: nombres de cosas, frases, y los
números que son el dato de la pantalla. Un número grande con gracias se lee de
lejos mejor que uno geométrico.

## Iconos: una retícula de 16 × 16

Todos los iconos se dibujan en **16 × 16 puntos** y se pintan a ×4 (64 px en el
panel). No es nostalgia: el logo es matricial, y un icono vectorial suavizado
al lado cantaría. Todo el aparato habla el mismo idioma de puntos.

A 217 PPI un punto mide 0,47 mm y el icono entero 7,5 mm: se distingue de un
vistazo y de lejos, que es como se mira algo que llevas en el bolsillo.

Están en `iconos.py`, como 16 cadenas de 16 caracteres, para poder cambiarlos
sin herramientas. El manifiesto de app ya reserva el campo `icon` apuntando a
un `.1bpp` (§ del documento de manifiesto); **lo que faltaba era el tamaño, y
esta es la propuesta: 16 × 16.**

## Motivos

**El marco de esquinas.** Corchetes en las cuatro esquinas y dos tics en los
laterales. Es el único adorno y hace dos cosas de verdad: dice dónde acaba el
área útil —en un panel sin bisel visible eso no es evidente— y le da al aparato
una cara propia que no cuesta ni un gramo de legibilidad.

**La inversión es el acuse de recibo.** Lo que tiene el foco se pinta en
negativo. Es lo más barato que admite un e-ink y ya es el idioma del aparato en
las listas.

**El aire es silencio, no falta.** Un bloque pegado a un borde deja un agujero
en el centro y parte la pantalla en dos; centrado en el espacio libre, el mismo
hueco se lee como calma. Las pantallas de este archivo centran sus bloques.

## Reglas que no se negocian

Salen del §13 del brief y son las que separan una pantalla bonita de una buena:

1. **Ninguna pantalla te deja sin saber qué pasa.** Si el aparato sabe algo
   —que el reloj no está ajustado, que el tiempo es de hace seis horas, que
   lleva un día sin sincronizar—, lo dice.
2. **Nada se recorta en silencio.** Si un texto no cabe, se arregla el reparto
   o se acorta el texto; no se tapa con puntos suspensivos.
3. **Un vocabulario.** Lo mismo se llama igual en el aparato y en la consola.
   Si un nombre no cabe en una celda, el problema es de la celda.
4. **Un error necesita código, frase y qué hacer.** Lo que no cabe en una
   línea no se resume: se entrega a la pantalla de error.

---

# 01 — Arranque

**Cerrada.** Del boceto del 28-11-2026, con las dos decisiones tomadas ese
mismo día: el logo es `nitr0S` con cero, y la línea de aviso entra.

![Arranque](arranque-aparato.png)

| Elemento | Valor |
| --- | --- |
| Fondo | negro, los 480 × 800 píxeles |
| Logo | `nitr0S` en Geist Pixel, blanco |
| Tamaño | **112 px** |
| Ancho que ocupa | 336 px — el 70 % del panel, 72 px libres a cada lado |
| Centro óptico | **46 %** del alto (y ≈ 368), no el geométrico |
| Línea de aviso | Michroma 20 px, blanca, centrada, base en y = 742 |

**Por qué 112 px.** Es una medición. A 96 px el logo ocupa el 60 % del ancho y
se queda pequeño para una pantalla que no tiene nada más; a 128 px deja 48 px
de margen y aprieta. A 112 px ocupa el 70 % y los puntos caen enteros.

![Tamaños](arranque-tamanos.png)

## La línea de aviso

![Con aviso](arranque-aparato-aviso.png)

Normalmente está vacía: en el arranque normal la pantalla es exactamente la
del boceto. Dice **qué está pasando**, nunca un error — un error va a la
pantalla de error, que tiene sitio para las tres cosas que necesita.

El conjunto es **cerrado**:

| | |
| --- | --- |
| *(vacía)* | arranque normal |
| `LEYENDO LA TARJETA` | el paso lento, el único que se nota |
| `APROVISIONANDO` | primera vez: se está importando `provision.json` |
| `INSTALANDO` | se instala o actualiza una app desde la tarjeta |

![Avisos](arranque-avisos.png)

Cerrado **a propósito**: siendo cuatro, cada uno puede ir **pre-renderizado en
flash** como una tira de 480 × 28, igual que el fondo. Entonces el arranque
puede decir qué hace **sin tener levantado el renderizador de texto**, que es
justo el momento en que todavía no lo está. Un conjunto abierto obligaría a lo
contrario.

El más largo mide 315 px de los 456 útiles.

## El móvil

![Móvil](arranque-movil.png)

La misma pantalla mientras carga el WebAssembly, con el logo al mismo peso
relativo. El manifiesto ya declara `background_color` negro, así que la
pantalla de carga del sistema es negra y el logo aparece sin salto.

## Variante descartada

![Con regla](arranque-aparato-regla.png)

Una regla blanca bajo el logo. Añade apoyo, pero el boceto no la pide y en un
arranque la limpieza vale más.

## Notas técnicas

**Esta es la pantalla que más pide ir pre-renderizada en flash.** Son 48 000
bytes en crudo a 1 bpp, leíbles con `esp_partition_read` en 2–5 ms, sin tocar
la tarjeta ni FATFS.

**Negro a pantalla completa es el refresco más caro de un e-ink**: hay que
empujar tinta en los 384 000 píxeles. Pasa una vez por arranque, así que no es
un problema; sí es la razón para no usar este fondo en ninguna pantalla de uso
diario.

**Un e-ink conserva la imagen sin corriente.** Lo que quede al apagarse se
queda ahí.

## Abierto

* **¿Esta pantalla es también la de apagado?**

---

# 02 — Inicio

**Propuesta.** Del boceto del 28-11-2026.

![Inicio](inicio-aparato.png)

Lo que pide el boceto: reloj que se sincroniza cuando hay conectividad, batería,
clima de Granada, fecha actual, lista de recordatorios —no la de la compra—, una
rejilla de iconos de apps donde el foco invierte los colores, y abajo la
sincronización.

## El reparto

| Zona | Dónde | Qué lleva |
| --- | --- | --- |
| Marco | todo el borde | corchetes de 34 × 3 px a 12 px del borde, tics laterales alineados con la rejilla |
| Hora y batería | y 44–80 | hora en Michroma 30; medidor de batería arriba a la derecha |
| Tiempo | y 112–190 | icono 64 px, temperatura en Cantata One 62, condición en Michroma 17 espaciada |
| Fecha | y 212 | Cantata One 27 |
| Regla | y 262 | 1 px de margen a margen |
| Recordatorios | y 284–400 | hasta tres pendientes, Cantata One 25, viñeta de 14 px |
| Rejilla | centrada en lo que queda | 4 columnas de 101 px, hueco de 12 |
| Nombre del foco | bajo la rejilla | Michroma 18 espaciada |
| Sincronización | y 742 | Michroma 15 espaciada, centrada |

## Decisiones, y por qué

### La batería es un medidor, no un «%»

![Degradado](inicio-degradado.png)

Dos razones, las dos medidas. El signo de porcentaje de Michroma es un glifo de
quebrado: mide 28 px a cuerpo 15, casi el doble que un dígito, y a ese tamaño
se lee «⁰/o». Y un medidor dice de un vistazo lo que un número obliga a leer.
El número se queda al lado, porque el boceto lo pide y porque «queda poca» no
es lo mismo que «queda un 11».

**Por debajo del 15 % el cuerpo se invierte.** Una batería baja que se ve igual
que una llena es un aviso que no avisa.

### El reloj dice cuándo no es de fiar

El boceto pide un reloj que se ajusta al sincronizar. Eso implica que **entre
sincronizaciones puede no estar ajustado**, y el aparato ya lo sabe: tiene un
estado de reloj dudoso desde el último apagón.

Esconder la hora sería peor —el aparato sabe algo y no lo dice— y enseñarla
como si tal cosa sería mentir. Así que se enseña **marcada**: un asterisco y
`SIN AJUSTAR` debajo, que es la forma más barata de decir la verdad donde no
cabe una frase.

### El tiempo siempre lleva su edad cuando es viejo

El tiempo llega de la Pi al sincronizar, así que **siempre es una copia de hace
un rato**. Si tiene más de dos horas, la condición lo dice: `LLUVIA · HACE 6 H`.
Un aparato que enseña 4° sin matizar está afirmando algo que no sabe.

### Los recordatorios son los pendientes

![Lleno](inicio-lleno.png)

Se muestran hasta tres **pendientes**, y cuántos quedan fuera. Uno ya hecho le
quita el sitio a uno que falta, y esta pantalla se mira de pasada para saber
qué queda, no para repasar lo cumplido.

Y hay **dos vacíos distintos**, porque son dos cosas distintas: `NADA PENDIENTE
HOY` cuando no había nada, y `TODO HECHO HOY` cuando lo había y está hecho.
Resolver las dos con el mismo texto sería cómodo y sería mentira.

### La rejilla no lleva nombre en cada celda; lo lleva el foco

![Foco](inicio-foco.png)

El boceto dibuja cuadrados pelados. Al intentar ponerle nombre a cada uno salió
un conflicto real y medible: la celda de cuatro columnas deja **93 px** de
hueco y `RECORDATORIOS` mide **167 px** al cuerpo más pequeño que todavía se
lee. Las salidas eran recortarlo —una etiqueta a medias no dice qué app es— o
rebautizar la app solo en esta pantalla, que es justo lo que prohíbe la regla
del vocabulario único.

También se probó a **dos columnas**: ahí el nombre cabe, pero el bloque mide
504 px de alto y **no entra** bajo el resto de la pantalla.

Así que el nombre sale de la celda y se pone **una vez, el del foco**, a cuerpo
legible. La rejilla queda como la dibujaste, no hay recortes, no hay dos
vocabularios, y se gana lo que una cuadrícula de iconos nunca da sola: saber con
certeza qué es lo que estás mirando.

El bloque se alinea por el centro del espacio libre, así que pasar de una fila a
dos no mueve el pie ni descoloca nada.

### La sincronización se dice en claro

`SINCRONIZADO A LAS 12:30`, no «Sync 12:30»: se lee de corrido y dice si es lo
último que pasó. Cuando hace mucho, cambia de tono: `SIN SINCRONIZAR DESDE AYER`.

## Lo que esta pantalla necesita y todavía no existe

Ninguna de estas cosas la bloquea como diseño, pero hay que saberlas antes de
aplicarla:

1. **El tiempo de Granada no tiene origen.** El aparato solo habla con la Pi, así
   que el clima tiene que bajarlo el servidor y sincronizarse como contenido
   (clase C1). Hay que elegir fuente, decidir cada cuánto se refresca y guardar
   **la hora de la medición**, no solo el dato — sin ella la regla de «di su
   edad» no se puede cumplir.
2. **No hay app de recordatorios.** Son objetivo de v1 y ya están en la tabla de
   propiedad del brief —compartidos, gana el aparato—, pero no existe ni la app
   ni su conjunto de datos.
3. **No hay iconos en ninguna app.** El manifiesto ya reserva `icon`, pero sin
   tamaño; la propuesta de 16 × 16 de este archivo lo cierra.
4. **El inicio actual es una lista, no una rejilla.** Hoy el lanzador pinta un
   `N0_NODO_LISTA`. Una rejilla de iconos es una decisión de maqueta sobre esa
   misma lista, no un nodo nuevo; pero las zonas de arriba —hora, tiempo, fecha,
   recordatorios— no son una lista y necesitarán su sitio en el árbol de vista.

## Abierto

1. **¿Sigue teniendo sentido la app «Estado»?** Batería, reloj y sincronización
   están ya en esta pantalla. Quizá Estado se quede para diagnóstico y fallos, o
   quizá sobre.
2. **¿Qué pasa al pulsar sobre los recordatorios?** Ahora mismo son solo
   lectura; podrían llevar a la app, o marcarse desde aquí.
3. **¿La fecha lleva el año?** El boceto pone «12 diciembre 2026»; la propuesta
   pone «viernes 12 de diciembre», porque el día de la semana se usa a diario y
   el año no se mira nunca.
