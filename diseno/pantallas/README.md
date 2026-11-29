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

**Geist Pixel es solo para la palabra `nitr0S`**, y para todas sus
apariciones. No se usa para nada más, y el nombre no se escribe en nada más.
La palabra es el logo: escribirla en la letra de al lado la convierte en texto
corriente y el aparato pierde su firma en la única cadena que la lleva.

Dos consecuencias suyas, aceptadas a sabiendas: es matricial, así que **en
negativo los puntos se cierran y dan trazo sólido, y en positivo se ve como un
contorno punteado** —por eso el logo del arranque va en blanco sobre negro—; y
**su cero sale barrado**, o sea que el logo se lee `nitrØS`.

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

## Iconos: dibujados, no pixelados

Todos los iconos se dibujan sobre una **retícula de 64 unidades**, con **un
solo grosor de trazo —4 de 64— para los seis**. Se componen a ×6 y se reducen
antes de umbralizar, así que las curvas son curvas.

Antes se escribían como una matriz de **16 × 16 ampliada ×4**. Esa decisión
venía del logo, que es Geist Pixel y sí es matricial, y arrastraba al inicio
entero a una estética de hace treinta años. No hacía falta: el panel tiene
217 PPI, así que un trazo de 1 px mide 0,12 mm y una diagonal se escalona eso
mismo, que no se ve. **Un panel de un bit no obliga a dibujar en píxeles
gordos; solo obliga a que cada punto acabe en negro o en blanco.**

El logo sigue siendo matricial y sigue estando bien: es otra pantalla, dura dos
segundos y el grano es ahí el efecto que se busca.

Un solo grosor de trazo no es un detalle: es lo que hace que una fila de iconos
se lea como un juego y no como seis dibujos sueltos.

Están en `iconos.py`, uno por función. El manifiesto de app ya reserva el campo
`icon` apuntando a un `.1bpp` (§ del documento de manifiesto); **lo que faltaba
era el tamaño, y esta es la propuesta: 64 × 64.**

## Pesos de tinta

No hay paleta, así que lo que ordena una pantalla son los **pesos**, y hay tres:

| Peso | Cuánto | Dónde |
| --- | --- | --- |
| pelo | 1 px | las reglas |
| trazo | 4 de 64 | los iconos, todos el mismo |
| macizo | relleno | **solo** el foco de la rejilla |

Tres pesos usados siempre igual es lo que separa un bitonal diseñado de uno
barato. Si algo pide un cuarto peso, casi siempre lo que pide es menos cosas.

## Dos columnas, nunca una tercera

| Borde | x | Qué se alinea ahí |
| --- | --- | --- |
| **Estructura** | 20 / 460 | las reglas y el ancho que ocupa la rejilla |
| **Columna** | 32 / 448 | toda la tinta que se lee: hora, carga, fecha, tiempo, viñetas, y las tabletas de los extremos de la rejilla |

Son dos y hacen cosas distintas: la columna dice **dónde empieza lo que se
lee**, la estructura dice **dónde acaba la banda**. Si midieran lo mismo, la
regla dejaría de separar y pasaría a subrayar.

La pantalla 02 tenía cuatro bordes izquierdos —24, 26, 32 y 108— y ninguno a
propósito. Eso no se ve de uno en uno: se ve todo junto, y es lo que hace que
una pantalla parezca hecha a ojo.

**Los iconos se alinean por su tinta, no por su retícula.** Cada forma deja un
aire distinto dentro de sus 64 unidades: la nube ocupa de la 11 a la 59, el sol
de la 6 a la 58, la campana de la 12 a la 52. Pegadas por la esquina de la
retícula, sus bordes visibles caen en sitios distintos y la columna se descuadra
sin que se vea por qué. Es el margen óptico de toda la vida, aplicado a dibujos.

## Bandas

Una pantalla se divide en bandas separadas por reglas, y **el aire que sobra
vive dentro de una banda, nunca entre dos**. Un hueco dentro de una banda se
lee por lo que es —sitio reservado para lo que hoy no hay—; el mismo hueco
suelto entre dos bloques se lee como descuido.

## Los dos filos del marco

**El marco lleva las lecturas de máquina; el área de dentro lleva el
contenido.** Es la división que de verdad ordena la pantalla: lo que el aparato
sabe de sí mismo —hora, carga, cuándo sincronizó— no es del día, y no debería
ocupar sitio en el día.

| Filo | y | Qué lleva |
| --- | --- | --- |
| Arriba | 13 | hora tras el corchete izquierdo, carga antes del derecho |
| Abajo | 787 | la línea de sincronización, centrada entre los dos corchetes |

Las dos van **a la altura de los corchetes**, no flotando por encima o por
debajo. Así dejan de ser texto suelto y pasan a ser parte del marco: placas,
como las de un instrumento. El sitio ya dice lo que son.

**Dos lecturas en los extremos de la misma línea miden lo mismo.** El cuerpo de
la cápsula de la batería se calcula a partir del alto de los guarismos del
reloj, no a ojo: si una de las dos pesara más, parecería más importante sin
serlo.

## Motivos

**El marco de esquinas.** Corchetes en las cuatro esquinas, y nada más. Es el
único adorno y hace dos cosas de verdad: dice dónde acaba el área útil —en un
panel sin bisel visible eso no es evidente— y le da al aparato una cara propia
que no cuesta ni un gramo de legibilidad. Llevaba además dos tics a media
altura en los costados; se han quitado, porque con los corchetes el área ya
está dicha y repetirlo era el adorno de más.

**La inversión es el acuse de recibo.** Lo que tiene el foco se pinta en
negativo. Es lo más barato que admite un e-ink y ya es el idioma del aparato en
las listas.

**El aire es silencio, pero solo si es uno.** Un hueco grande se lee como
calma; dos huecos, uno encima y otro debajo del mismo bloque, se leen como
descuido. Así que el aire sobrante **no se reparte**: se junta en un solo
silencio y se pone donde separa dos cosas distintas.

## La consola es el reverso: el aparato es papel, la consola es terminal

El aparato se lleva encima y está **impreso**: papel, tinta, relieve, letra con
gracias para los datos. La consola se abre desde un ordenador para administrar
y es una **terminal**: blanco sobre negro, ángulos rectos, bordes de 2 px,
sombra dura sin difuminar y rótulos monoespaciados en versalitas.

No son dos estilos, son las dos caras del mismo: los mismos ángulos rectos, la
misma sombra dura, el mismo acuse de recibo por inversión y el mismo `nitr0S`
en Geist Pixel. Lo que cambia es de qué lado está la tinta.

Su estilo va **empotrado en la propia página**, no en un fichero aparte. La
consola se abre muchas veces desde fuera de casa y con mala cobertura, y una
hoja de estilo que no llega deja la pantalla de entrada irreconocible. Las
tipografías las sirve la misma Pi en `/letra/`, nunca un CDN: además de que
sin red no llegarían, no hay motivo para que un tercero sepa cuándo alguien
administra este aparato. `/letra/` es el único extremo sin sesión, y tiene que
serlo: la pantalla de entrada necesita las letras para pintarse y ahí todavía
no hay sesión.

**Dos temas, una definición.** Claro y oscuro salen del mismo juego de
variables; lo único que cambia es de qué lado está la tinta. Eso solo es sano
porque no hay un color de más en ningún sitio: si hubiera acentos, invertir
los rompería. Arranca con el del sistema y se queda con lo que elijas, guardado
en el navegador y no en la Pi, porque es de quien mira y no del aparato. El
tema se decide **antes de pintar**, en un script del `<head>`; decidido al
final, la página saldría un instante en claro y saltaría a oscuro.

**Lo que la maqueta pinta y la consola no tiene.** Las propuestas enseñan
wifi, bluetooth, modo avión, refresco del e-ink y su curva LUT, particiones
OTA, microSD, diagnósticos del RTC, reiniciar y apagar el aparato, un reloj de
segundos, telemetría de hardware y ocho aplicaciones. Nada de eso existe: la
Pi no sabe del hardware del Xteink, y el aparato **no acepta órdenes** —se
conecta él cuando puede—. Un panel lleno de interruptores que no mueven nada
es peor que un panel corto, así que la consola enseña lo que de verdad puede
decir: el enlace con el aparato, el registro, la lista, los conflictos, los
bancos y lo que sabe de sí misma.

## La versión es un dato, no un adorno

Donde una pantalla enseña la versión del sistema, lo que pone es **lo que está
corriendo**. No un número bonito.

Sale de un sitio, el fichero `VERSION` de la raíz, y `despliegue/desplegar.sh`
la estampa junto al commit que se despliega: `0.1.0+715dc3b`. Si el árbol
tenía cambios sin commitear, lo dice —`0.1.0+715dc3b-sucio`—, porque entonces
lo que hay en la Pi no está en ningún otro sitio. La misma cadena va al
binario del servidor y a la página del móvil, así que los dos dicen lo mismo.

Abierta sin desplegar, la página pone `0.0.0+sin-desplegar`. Eso **es** la
verdad en ese caso, y se prefiere a fingir un número.

Esta regla nació de un fallo concreto: la maqueta ponía `v1.04` en el arranque
y `nitr0S v.1.0` en ajustes, dos versiones distintas del mismo sistema en la
misma aplicación, y ninguna de las dos correspondía a nada.

## Reglas que no se negocian

Salen del §13 del brief y son las que separan una pantalla bonita de una buena:

1. **Ninguna pantalla te deja sin saber qué pasa.** Si el aparato sabe algo
   —que el tiempo es de hace seis horas, que lleva un día sin sincronizar—, lo
   dice. **Una vez.** Decir lo mismo en dos sitios de la misma pantalla no es
   el doble de honrado; es ruido, y el ruido acaba tapando lo que sí es nuevo.
2. **Nada se recorta en silencio.** Si un texto no cabe, se arregla el reparto
   o se acorta el texto; no se tapa con puntos suspensivos.
3. **Un vocabulario.** Lo mismo se llama igual en el aparato y en la consola.
   Si un nombre no cabe en una celda, el problema es de la celda.
4. **Un error necesita código, frase y qué hacer.** Lo que no cabe en una
   línea no se resume: se entrega a la pantalla de error.
5. **`nitr0S` se escribe SIEMPRE en Geist Pixel.** La palabra es el logo,
   dondequiera que salga: el arranque, la portada, una cabecera, un pie. No
   hay una versión del nombre para los sitios pequeños.
6. **Un número en pantalla sale de donde se mide.** Una versión, una carga,
   una temperatura o un contador que estén escritos a mano son adorno, y un
   adorno con forma de dato miente en cuanto el mundo cambia y nadie se
   entera.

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

**Propuesta.** Del boceto del 28-11-2026, rehecha el 29-11-2026.

![Inicio](inicio-aparato.png)

Lo que pide el boceto: reloj que se sincroniza cuando hay conectividad, batería,
clima de Granada, fecha actual, lista de recordatorios —no la de la compra—, una
rejilla de iconos de apps donde el foco invierte los colores, y abajo la
sincronización.

## Por qué se rehízo

Van dos pasadas sobre el boceto. La **primera** arregló por qué la pantalla
parecía de hace treinta años; la **segunda** se llevó la máquina al marco,
rehízo el bloque de fecha y tiempo y volvió a dibujar los tres iconos del
tiempo. Cada decisión está abajo con su motivo.

Lo que fallaba en la primera propuesta no era una cosa, eran seis, y ninguna
era cuestión de gusto:

1. **Los seis iconos eran matrices de 16 × 16 ampliadas ×4.** Es el motivo más
   ruidoso de los seis, y está contado arriba, en el sistema.
2. **Cuatro cajas idénticas de 2 px** alrededor de cuatro iconos. Si todo pesa
   lo mismo, no manda nada.
3. **La batería medía 46 × 22, con pared de 2, borne de 5 y las esquinas en
   ángulo recto.** Eso es una batería de barra de tareas de los noventa.
4. **Cinco cadenas en versalitas espaciadas en una sola pantalla**: condición,
   vacío de recordatorios, nombre del foco, pie y `SIN AJUSTAR`. Una pantalla
   así no parece un aparato, parece una plantilla.
5. **Arriba iba todo apretado en 250 px y abajo sobraba aire**, repartido en
   dos huecos en vez de uno.
6. **Cuatro bordes izquierdos distintos** —24, 26, 32 y 108— y ninguno a
   propósito. Es el que menos se ve de uno en uno y el que más se nota todo
   junto.

## El reparto

Dos columnas (32 / 448 para la tinta, 20 / 460 para la estructura), los dos
filos del marco para la máquina, y cuatro bandas separadas por dos reglas.

| Zona | Dónde | Qué lleva |
| --- | --- | --- |
| Marco | las cuatro esquinas | corchetes de 30 × 2 px a 12 px del borde |
| Hora | filo de arriba, y 13, desde x 50 | Michroma 16, 24 h |
| Carga | filo de arriba, y 13, hasta x 430 | cápsula del alto de los guarismos del reloj, número en Michroma 16 |
| Fecha | centro en y 100 | Cantata One 28 |
| Tiempo | centro en y 180 | icono de 64 px y temperatura en Cantata One 60, apoyados en 32; condición en Michroma 14 y antigüedad en Michroma 12, apoyadas en 448; las cuatro sobre la línea base de la cifra |
| Regla | y 252 | 1 px, de 20 a 460 |
| Recordatorios | y 278, paso 42 | hasta tres pendientes, Cantata One 25, viñeta de 12 px |
| Regla | y 562 | cierra la banda de recordatorios por su pie |
| Rejilla | tabletas de 78 px, de 32 a 448 | anclada abajo, pie en y 716 |
| Nombre del foco | centro en y 700 | Cantata One 22, caja baja |
| Sincronización | filo de abajo, y 787 | Michroma 11 espaciada, centrada |

## Decisiones, y por qué

### La fecha va encima del tiempo

Lo que te orienta al encender es **qué día es**; el tiempo es una consulta.
Antes la fecha caía debajo del tiempo, entre él y la regla, y acababa siendo lo
último que se leía de las tres cosas de arriba.

### La hora y la carga se van al filo de arriba

Estaban dentro del área de contenido, la hora en Michroma 28 y el medidor a su
derecha, ocupando los primeros 80 px de la pantalla. Ahora van **a la altura de
los corchetes de arriba**: la hora justo después del corchete izquierdo, la
carga justo antes del derecho, **y las dos del mismo tamaño** —el cuerpo de la
cápsula sale del alto de los guarismos del reloj, no de un número a ojo—.

Es la misma idea que la línea de sincronización de abajo, y ahora el marco
tiene una regla entera: **lleva las lecturas de máquina, y el área de dentro
lleva el contenido**. Un dato que no es del día deja de ocupar sitio en el día.

Lo que se pierde: la hora baja de 28 a 16. Es un reloj que se consulta, no el
dato principal de la pantalla; a 16 px en Michroma sobre 217 PPI se lee de
sobra a distancia de bolsillo.

**Sigue siendo 24 h y con el cero delante:** `03:07`, no `3:07`. En un aparato
sin am/pm «3:07» obliga a adivinar, y además el bloque baila de ancho cada vez
que el reloj cruza las diez, que en una barra fija se nota.

**Y ya no lleva asterisco.** La propuesta original marcaba el reloj dudoso con
un `*` y un `SIN AJUSTAR` debajo: dos elementos más en la esquina más leída de
la pantalla, para un estado que **ya se dice abajo**. Si el reloj no está
ajustado es porque no se ha sincronizado, y eso es exactamente lo que pone el
pie: `SIN SINCRONIZAR DESDE AYER`. Sigue cumpliéndose la regla de «si el
aparato sabe algo, lo dice»; lo que se quita es decirlo dos veces.

### La batería es un medidor, y cuando está baja se invierte de verdad

![Degradado](inicio-degradado.png)

Sigue siendo un medidor y no un «%», por lo de siempre: el signo de porcentaje
de Michroma es un glifo de quebrado que mide 28 px a cuerpo 15 —casi el doble
que un dígito— y a ese tamaño se lee «⁰/o». El número se queda al lado, porque
«queda poca» no es lo mismo que «queda un 11».

La forma pasa a **cápsula de 38 × 17**, con las esquinas redondeadas y el borne
apenas insinuado.

Y se corrige un fallo de la versión anterior. Rellenaba el cuerpo de negro por
debajo del 15 %, **y un cuerpo negro es justo lo que se ve con la batería
llena**: el aviso se parecía a lo contrario de lo que avisaba. Ahora se
invierte de verdad —cápsula maciza y la carga sacada en blanco— y no se parece
a ningún otro estado del medidor.

### El tiempo siempre lleva su edad cuando es viejo

El tiempo llega de la Pi al sincronizar, así que **siempre es una copia de hace
un rato**. Si tiene más de dos horas, la condición lo dice: `LLUVIA · HACE 6 H`.
Un aparato que enseña 4° sin matizar está afirmando algo que no sabe.

### El tiempo: el dato a un lado, la etiqueta al otro

Era una ele —icono a la izquierda, temperatura arriba a la derecha, condición
debajo de la temperatura—. Esa forma dejaba un agujero bajo el icono, metía un
cuarto borde izquierdo y dejaba media pantalla vacía justo donde sobra sitio.

Ahora la fila va **de borde a borde de la columna**: icono y temperatura
apoyados en 32, condición y antigüedad apoyadas en 448, las cuatro piezas sobre
**la línea base de la cifra**. Es el reparto de un panel de instrumentos: la
medida a un lado, de qué es al otro. La etiqueta apoyada en la base y no
centrada es el recurso clásico de dato grande con unidad pequeña; centrada, se
queda flotando a media altura de una cifra que la triplica.

**La antigüedad baja a su propia línea y pierde el punto medio.** `LLUVIA ·
HACE 6 H` en una sola línea no cabía: con `NUBLADO · HACE 12 H` se iba **78 px
fuera** de la columna. Y encadenar dos datos con un separador es lo que se hace
cuando no se ha decidido la jerarquía. Aquí está decidida: la condición es lo
que pasa, la antigüedad es cuánto hay que fiarse.

### La fecha la mide el día más largo del año, no el de la maqueta

Iba en Cantata One 31, y a ese cuerpo **«miércoles 24 de septiembre» mide 444
px de los 416 que tiene la columna**: se salía, y en la maqueta no se veía
porque diciembre y viernes son cortos. A 28 el peor día del año mide 401 y
quedan 15 px. El renderizador avisa por consola si alguna vez no cabe, porque
la regla dice que nada se recorta en silencio.

### Los recordatorios son los pendientes

![Lleno](inicio-lleno.png)

Se muestran hasta tres **pendientes**, y cuántos quedan fuera. Uno ya hecho le
quita el sitio a uno que falta, y esta pantalla se mira de pasada para saber
qué queda, no para repasar lo cumplido.

Y hay **dos vacíos distintos**, porque son dos cosas distintas: «Nada pendiente
hoy» cuando no había nada, y «Todo hecho hoy» cuando lo había y está hecho.
Resolver las dos con el mismo texto sería cómodo y sería mentira.

Los dos vacíos y el «y 2 más» iban en versalitas espaciadas; ahora van en
Cantata de caja baja, como todo lo que en esta pantalla es lengua. Las
versalitas espaciadas bajan de cinco sitios a dos, y los dos que quedan
—condición y pie— son lecturas de máquina.

### La rejilla no lleva cajas: lleva una tableta bajo el foco

![Foco](inicio-foco.png)

Antes los cuatro iconos iban dentro de cuatro cajas iguales de 2 px y el foco
se resolvía rellenando la suya. Cuatro cajas idénticas es el kit de tarjetas de
cualquier panel: todo pesa lo mismo, así que no manda nada. Ahora **las cajas
desaparecen** y la única mancha de tinta maciza de la pantalla es el foco: una
tableta de 78 px. Menos tinta que la celda entera de la versión anterior, que
en e-ink es menos refresco y menos fantasma. Manda una cosa y el resto calla.

**La fila se mide por las tabletas, no por celdas.** La primera empieza en 32 y
la última acaba en 448, así que la fila de iconos ocupa exactamente la misma
columna que la fecha y las viñetas. Antes los iconos iban centrados en celdas
de 101 px y la fila quedaba metida hacia dentro respecto del texto, sin que
nada lo pidiera.

El nombre va **una vez, el del foco**, y en Cantata de caja baja: «Listas», no
`L I S T A S`. El boceto dibuja cuadrados pelados; al intentar ponerle nombre a
cada uno salió un conflicto real y medible: la celda de cuatro columnas deja
**93 px** de hueco y `RECORDATORIOS` mide **167 px** al cuerpo más pequeño que
todavía se lee. Las salidas eran recortarlo —una etiqueta a medias no dice qué
app es— o rebautizar la app solo en esta pantalla, que es justo lo que prohíbe
la regla del vocabulario único. También se probó a **dos columnas**: ahí el
nombre cabe, pero el bloque mide 504 px de alto y **no entra**.

**El bloque se ancla por abajo y crece hacia arriba**, con el pie en y 716. Así
el nombre del foco no se mueve aunque la rejilla pase a dos filas.

### «Estado» deja de ser una batería y pasa a ser un cuadrante

La batería ya está arriba a la derecha. Dos dibujos de la misma cosa en la
misma pantalla es una pista falsa: invita a pensar que la app es *la batería*.
Un cuadrante con su aguja dice «cómo va el aparato», que es lo que la app
enseña, y habla el mismo idioma de panel de instrumentos que el marco.

### Los iconos del tiempo, dibujados pieza a pieza

Eran tres formas planas: un anillo con ocho palos iguales, una mancha con borde
y la misma mancha con tres rayas inclinadas debajo.

* **El sol.** Ocho palos de grosor constante alrededor de un anillo no es un
  sol: es una rueda de bicicleta. Los rayos pasan a **cuña** —anchos donde
  nacen, afilados donde acaban—, que es lo que le da dirección hacia afuera y
  hace que se lea como luz.
* **La nube.** Un contorno pelado dice «nube» y nada más. Lo que hace que una
  nube parezca dibujada y no recortada son **las líneas de dentro**, donde un
  lóbulo monta sobre otro. No están dibujadas a mano: se contornea cada lóbulo
  por separado y se deja solo el trozo que cae dentro del interior de la
  silueta y por encima de la base. Lo que queda es exactamente el arco por el
  que ese lóbulo asoma sobre los demás.
* **La lluvia.** Tres rayas inclinadas son el símbolo de viento tanto como el
  de lluvia. Con **punta arriba y panza abajo** no hay duda de qué cae.

### El tiempo y Tests comparten trazo con las apps

Sol, nube y lluvia se dibujan con el mismo grosor que los iconos de las apps,
así que el bloque de arriba y la rejilla de abajo pertenecen al mismo juego.

La interrogación de Tests **se queda** —es la del aparato— pero metida en una
ficha y **compuesta en Cantata One**. Un icono dibujado con la letra del
aparato pertenece al aparato; el `?` de antes, trazado a mano en una matriz de
16 × 16, no se parecía a nada más de la pantalla.

### Dos reglas, no una: el aire sobrante vive DENTRO de una banda

Con una sola regla, los recordatorios quedaban abiertos por abajo y el aire que
sobra cuando hay pocos —y casi siempre hay pocos— se quedaba suelto en mitad de
la pantalla. Un hueco suelto entre dos bloques se lee como descuido.

La segunda regla cierra la banda por su pie. El mismo hueco, encerrado, se lee
por lo que es: **el sitio reservado para los recordatorios que hoy no hay**. No
es un truco de maqueta, es información.

Por eso el vacío va en la **línea del primer recordatorio** y no centrado en la
banda. Centrado a lo alto se quedaba flotando en mitad del hueco, que es justo
lo que se quería evitar; en la primera línea dice «la lista empieza aquí y hoy
no tiene nada».

### El grado se dibuja, no se compone

El `°` de Cantata One a cuerpo 64 es un anillo de 20 px colgado por encima del
ojo mayúsculo. Al lado de dos cifras **pesa como una tercera**, y arrastra la
vista arriba y a la derecha, que es justo donde no está el dato. Dibujado mide
15, lleva el mismo trazo que los iconos y cuelga de la altura de mayúsculas,
que es donde la vista lo espera.

Es el tipo de detalle que no se ve si está bien y hace que la pantalla parezca
de aficionado si está mal.

### La sincronización se dice en claro, y en voz baja

`SINCRONIZADO A LAS 12:30`, no «Sync 12:30»: se lee de corrido y dice si es lo
último que pasó. Cuando hace mucho, cambia de tono: `SIN SINCRONIZAR DESDE AYER`.

Baja de Michroma 15 a **11** y se va **a la altura de los corchetes de abajo**,
centrada entre los dos. Antes flotaba a 31 px por encima del marco, y eso la
dejaba en tierra de nadie: ni contenido ni marco. Puesta en el filo pasa a ser
parte del marco, como la placa de un instrumento, y el sitio ya dice lo que es:
está para consultarla, no para leerla cada vez.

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
   tamaño; la propuesta de 64 × 64 de este archivo lo cierra. Hay que decidir
   además si el `.1bpp` del paquete guarda el icono ya rasterizado o la forma,
   porque un icono rasterizado a 64 no se puede reusar a otro tamaño.
4. **El inicio actual es una lista, no una rejilla.** Hoy el lanzador pinta un
   `N0_NODO_LISTA`. Una rejilla de iconos es una decisión de maqueta sobre esa
   misma lista, no un nodo nuevo; pero las zonas de arriba —hora, tiempo, fecha,
   recordatorios— no son una lista y necesitarán su sitio en el árbol de vista.

## Abierto

1. **¿Sigue teniendo sentido la app «Estado»?** Batería, reloj y sincronización
   están ya en esta pantalla. El icono nuevo apuesta por que Estado se quede
   para diagnóstico y fallos —de ahí el cuadrante y no la batería—, pero la
   pregunta sigue abierta: puede que sobre.
2. **¿Qué pasa al pulsar sobre los recordatorios?** Ahora mismo son solo
   lectura; podrían llevar a la app, o marcarse desde aquí.
3. **¿La fecha lleva el año?** El boceto pone «12 diciembre 2026»; la propuesta
   pone «viernes 12 de diciembre», porque el día de la semana se usa a diario y
   el año no se mira nunca.
