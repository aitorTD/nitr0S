# Fantasmas, y por qué limpiarlos cuesta

El aparato deja restos de lo que había antes. Es la pregunta del autor el
16-12-2026: **¿se puede quitar sin afectar al rendimiento?**

> **Cómo está hoy.** Se limpia al ir a dormir y en las cabezadas, no con un reloj. Los tiempos que
> valen son los de [Medido en el cristal](#medido-en-el-cristal-la-cuenta-de-arriba-estaba-mal-20-12-2026-por-la-noche):
> las cuentas de las secciones de antes salieron optimistas y se quedan como el camino que se siguió.
> El driver de ahora está en [Sin esperar](#sin-esperar-a-lo-que-no-hace-falta-25-12-2026).

Respuesta corta: **sí, pero no limpiando más a menudo.** Limpiando solo el
trozo que cambió.

## Por qué aparecen

Hay dos formas de refrescar este panel y la diferencia no es la duración, es la
forma de onda.

| | Onda | Planos | Total | Qué hace |
|---|---|---|---|---|
| **Completo** | ~1140 ms | ~200 ms | **1339 ms** | Pasa cada píxel por negro y por blanco varias veces |
| **Rápido** | 489 ms | 118 ms | **607 ms** | Lleva cada píxel directo a su destino |

El completo limpia porque cada píxel hace el viaje entero y las partículas
quedan asentadas en un extremo. El rápido va directo, así que una partícula que
estaba a medio camino se queda a medio camino. Eso es el fantasma, y se
acumula: cada rápido deja un poco más.

No es un fallo del driver ni un parámetro mal puesto. Es lo que el rápido ES.

## Lo que NO vale

**Limpiar más a menudo.** Ya se probó y el autor lo dijo claro: *«el barrido de
refresco molesta aunque no esté pulsando»*. Un barrido completo invierte la
pantalla entera durante 1,3 segundos. Hacerlo cada pocas teclas es cambiar un
defecto que se nota poco por uno que se nota mucho.

Las dos quejas —«el barrido molesta» y «se ven restos»— son la misma cosa vista
por sus dos extremos, y por eso no se arreglan moviendo un número: moverlo en
una dirección trae la otra queja.

**Una forma de onda mejor para el rápido.** La habría, pero las tablas que
sirven salieron del firmware de fábrica y no se pueden publicar con licencia
MIT (TERCEROS.md). Este driver usa la que el propio panel trae grabada.

## El primer parche (16-12-2026)

El barrido de limpieza esperaba a que dejaras de pulsar. Dos condiciones:

* al menos **4 refrescos rápidos** desde la última limpieza, y
* **6 segundos** sin tocar nada.

Antes eran 12 y 4 segundos. Los dos números se movieron a la vez y en
direcciones contrarias a propósito: limpia antes, pero espera más a que pares.
Si solo se baja el tope vuelve el barrido en medio de la lectura; si solo se
sube la espera, el fantasma se queda.

Hay además dos salidas manuales: **Ajustes → Calibrar pantalla** (dos pasadas
completas alternando negro y blanco, 6,2 s) y el barrido forzoso cada 24
rápidos, que es la red para quien navega sin parar y nunca para.

## La solución de verdad: limpiar solo lo que cambió

El fantasma está **donde hubo cambio**. En la pantalla de inicio, moverse entre
aplicaciones cambia dos casillas de 106x106 y deja intactos el reloj, el panel
de recordatorios y el pie. Limpiar la pantalla entera para arreglar dos
casillas es lo que hace que limpiar duela.

El UC8279 sabe hacerlo: `PTL` (0x90) toma una ventana de fuentes **y** de
puertas, o sea un rectángulo de verdad, y `PTIN`/`PTOUT` la abren y la cierran.
El refresco rápido ya la usa —a pantalla completa— así que el camino está
probado y funcionando.

**La cuenta, que es lo que lo hace interesante.** La onda tarda en proporción a
las puertas que barre: 489 ms para 480 puertas en el rápido, 1140 ms en el
completo, o sea unos 2,4 ms por puerta. Una casilla de la rejilla ocupa 106
puertas:

    106 puertas x 2,4 ms = ~250 ms de onda COMPLETA

Un cuarto de segundo, y encima en un rectángulo pequeño en vez de en toda la
pantalla. Eso ya no es «molesta»: es un parpadeo donde estabas mirando.

### Lo que hace falta construir

1. **Saber qué cambió.** Guardar el lienzo entero para compararlo son 48 KB más
   y eso NO cabe: el 16-12-2026 el aparato se quedó sin memoria con solo uno, y
   durante la sincronización el montón baja a unos 125 KB con el TLS levantado.

   La forma barata: una **firma por bloque de 8x8 píxeles**, un byte cada uno.
   Son 60x100 = **6000 bytes**, no 48 000. Se calcula en la misma pasada que ya
   hace la transposición, se compara con la de la vez anterior y sale el
   rectángulo que cambió. Una colisión de firma hace que un bloque sucio se
   quede sin limpiar una vuelta más: es un defecto cosmético, no una corrupción,
   y a 1 entre 256 por bloque no vale la pena gastar más.

2. **Un refresco completo en ventana.** Mismo camino que el rápido —PTIN, PTL,
   DRF, PTOUT— pero con los valores de CDI y TSSET del completo. Está por ver si
   en ventana hay que mandar el plano entero o solo el trozo; si es solo el
   trozo, la cuenta de arriba se queda corta por abajo.

3. **Decidir cuándo.** Con la limpieza costando 250 ms en vez de 1339 se puede
   hacer mucho antes, incluso al vuelo detrás de cada rápido. Eso habría que
   medirlo: 607 + 250 son 857 ms por tecla, y puede que salga peor que el
   fantasma.

### Por qué no está hecho ya

Los tres puntos necesitan el aparato delante. El segundo sobre todo: **el panel
no da error cuando una ventana está mal puesta, simplemente no pinta nada** —ya
pasó con PTIN sin PTL— así que esto no se escribe a ciegas y se graba, se
escribe con la consola abierta.

## Lo que sabemos y de dónde

* **F-38** el refresco rápido y sus valores. **F-38c** por qué el barrido de
  limpieza siembra el complemento y no blanco.
* **F-40** la ventana parcial ayuda con franjas limitadas en puertas, no con
  filas de menú, que ocupan todas.
* **F-41** el reparto del tiempo, medido.
* **F-42** la latencia que se nota no es la duración del refresco.

---

## El refresco parcial, ya escrito (16-12-2026)

`panel_pintar_parcial(bits, x, y, w, h, &ms_onda)` (hoy, `panel_pintar_rapido`) refresca solo un rectángulo
del lienzo. Es el mismo refresco rápido de siempre con la ventana PTL puesta a
mano en vez de a la pantalla entera.

**Lo que abarata un refresco parcial es estrechar la ventana en X, no en Y**, y
eso no es una decisión de software: el barrido del panel recorre PUERTAS, y una
puerta es una COLUMNA del lienzo porque el cristal está montado girado. Una
banda horizontal fina cuesta casi lo mismo que la pantalla entera; un cuadrado
pequeño cuesta su anchura en puertas.

El primer uso es el aviso de sincronización: un cuadro de 64×64 en la esquina,
que es 64 puertas de 480. Esperado, a 1,02 ms por puerta medidos en el barrido
completo: unos 65 ms de onda en vez de 489.

### Lo que sigue costando lo mismo

Los dos volcados de plano, 59 + 59 ms. Se siguen mandando ENTEROS, porque el
`PTIN` va después del `DTM2` igual que en el firmware de fábrica y cambiar ese
orden es justo el tipo de cosa que deja la imagen mal sin decir por qué.

O sea que un parcial de 64 px debería salir por unos 180 ms frente a los 607
del rápido entero. La mitad de eso son los dos planos, y recortarlos es el
siguiente paso: mandar solo las filas de puertas de la ventana, con el `PTIN`
delante. Si sale bien, un parcial pequeño baja de 180 ms a unos 65.

**Nada de esto está medido todavía en el aparato.** `ms_onda` está en la firma
justo para eso.

---

## La lentitud al navegar, y por qué era de diseño (20-12-2026)

El autor: *«arregla la lentitud al navegar»*. Lo que se arregló no estaba en el
driver.

### El hallazgo

F-40 ya lo decía y nadie sacó la consecuencia: **la ventana parcial no sirve
«con filas de menú, que ocupan todas» las puertas.** La selección de una lista
se acusaba invirtiendo la fila entera, de margen a margen. Medido contándolo en
el lienzo, bajar una fila cambiaba **59 de las 60 columnas de byte**, o sea 472
píxeles de ancho de los 480 que hay.

Así que `que_cambio()` devolvía `CAMBIO_ANCHO` en **cada pulsación**, la
ventana no se usaba nunca, y navegar costaba un refresco rápido entero: 607 ms
por tecla. De ahí venía también lo de que el aparato pareciera que no te oye y
luego se moviera dos veces: la segunda pulsación entraba en la cola mientras la
primera barría, y las dos se resolvían en un solo pintado.

No era el SPI, ni la cola de botones, ni la transposición. El reparto medido
—489 ms de onda contra 118 ms de planos— ya decía que lo caro era la onda, y la
onda la paga el ANCHO de lo que cambia.

### Lo que se cambió

**La selección ya no invierte la fila: pinta una cuña de 10 px.** Y la cuña va
en el margen izquierdo, en los 14 px donde no hay nada, no dentro de la fila:
metida dentro obligaba a correr a la derecha la marca de «comprado», la portada
de un libro y la letra de una opción. Fuera no desplaza nada.

**La regla entre filas se pinta también en la fila seleccionada.** Antes se
saltaba, que con barra invertida tiene sentido —saldría en blanco dentro del
negro— pero con cuña significaba quitar una línea de 452 px y poner otra: la
pantalla cambiaba de lado a lado aunque el acuse fuesen 10 px. Era la mitad del
problema y no se veía.

**El tope de ventana sube de 160 a 256 px.** El 160 se justificaba diciendo que
por encima «no compensa el preámbulo», y el preámbulo son cuatro órdenes. Lo
que lo decide de verdad es el tablero de inicio: cuatro columnas de 115 px de
paso, así que moverse una casilla de lado cambia dos casillas, 220 px. Con 160
eso caía al barrido entero; con 256 entra por la ventana.

### La cuenta, a 1,02 ms por puerta

| Gesto | Ancho que cambia | Antes | Ahora |
|---|---|---|---|
| Bajar una fila de lista | 472 px → 16 px | 607 ms | ~135 ms |
| Moverse de lado en el tablero | 220 px | 607 ms | ~350 ms |
| Moverse en vertical en el tablero | 105 px | 607 ms | ~230 ms |

De los ~135 ms de una fila de lista, **118 son los dos volcados de plano**, que
se mandan enteros pase lo que pase. Ese es ahora el suelo, y recortarlo —mandar
solo las puertas de la ventana, con el `PTIN` delante del `DTM2`— es el
siguiente paso, el que no se escribe sin el aparato delante.

### Dos cosas más, de las baratas

**El plano traspuesto se guarda.** Cada refresco mandaba la misma imagen dos
veces —al plano nuevo y, al terminar, al viejo— y la traspasaba dos veces.
Ahora se traspasa una y se reenvía lo guardado: 60 KB de PSRAM a cambio de la
mitad del trabajo de CPU por refresco.

**La firma por columnas recorre el lienzo una vez.** Las dos vueltas estaban al
revés —columna fuera, fila dentro— así que para cada una de las 60 columnas se
recorrían los 48 KB del lienzo leyendo un byte de cada 60, y el lienzo vive en
la PSRAM, donde eso es traerse una línea de caché para aprovechar un byte.
Sesenta pasadas. Con las vueltas al derecho se lee de corrido, una vez, y el
resultado es byte a byte el mismo.

### Lo que lo sostiene

`test_mover_el_cursor_cambia_poca_anchura` en `pruebas/test_nucleo.c` pinta la
misma lista con el cursor en dos filas seguidas y cuenta las columnas de byte
distintas. Exige tres o menos. Devolviendo la regla a su condición anterior, la
prueba falla diciendo **59 columnas (472 px)**, que es exactamente el defecto
que se arregló.

### Lo que NO se ha comprobado

Nada de esto se ha visto en el cristal: el Mac no estaba conectado. Las cifras
de la tabla son la cuenta de 1,02 ms por puerta aplicada a anchos medidos en el
lienzo, no cronómetros. Y el desglose del registro del panel ahora separa, en
cada plano, cuánto se fue en el bus y cuánto en traspasar, que es la medida que
faltaba para decidir si tocar el reloj del SPI sirve de algo.

## Medido en el cristal: la cuenta de arriba estaba mal (20-12-2026, por la noche)

Se grabó el firmware y se midió. **La ventana parcial casi no abarata nada**, y
la cuenta de «1,02 ms por puerta» era falsa.

| Ventana | Onda | Planos | Total |
|---|---|---|---|
| 104 × 800 | 449 ms | 63 + 50 | **562 ms** |
| 184 × 800 | 459 ms | 63 + 50 | 572 ms |
| 208 × 800 | 459 ms | 63 + 50 | 572 ms |
| 224 × 800 | 469 ms | 63 + 50 | 582 ms |
| 240 × 88  | 449 ms | 65 + 50 | 564 ms |
| 480 × 800 (entera) | 489 ms | 63 + 50 | **602 ms** |

Estrechar la ventana de 480 px a 104 px ahorra **40 ms de 602**, un 7 %. Con
seis puntos en vez de uno, la forma de onda sale así:

> **onda ≈ 438 ms fijos + 0,106 ms por píxel de ancho**

A 480 px la parte variable son 51 ms: el **91 % del coste de la onda no depende
de la ventana**.

De dónde salía el 1,02. De dividir 489 ms entre 480 puertas y suponer que la
recta pasa por el origen. Con un solo punto medido, una división no es una
pendiente: es una suposición con cara de dato. Ese es el error, y no es de
cálculo —el 1,02 está bien dividido— sino de haberle creído a un punto.

La ventana de puertas sí se manda bien: `PTL` pone el eje de fuentes entero y
el de puertas desplazado y en espejo, y la franja refrescada sale donde tiene
que salir. El panel simplemente **corre su forma de onda casi entera aunque la
ventana sea estrecha**.

### Qué queda, con los tamaños puestos

* **438 ms de onda fija.** Es la tabla de OTP del panel. Bajarla pide una LUT
  propia por registro (`PSR0` con el bit 5 puesto y la tabla por `CMD_LUT*`),
  que es justo lo que este driver evita a propósito: ponerlo mal deja a `BUSY`
  esperando una tabla que no llega. Es el premio gordo y el riesgo gordo.
* **113 ms de planos, de los que 96 son bus.** Se mandan **60 000 bytes dos
  veces en cada refresco, sea cual sea la ventana**. Con la ventana puesta, las
  puertas que importan son un **tramo contiguo** del plano traspuesto —una
  puerta es una fila de 100 bytes—, así que mandar solo la ventana es un
  `memcpy` con otro origen y otra longitud, no un algoritmo nuevo: 104 puertas
  son 10 400 bytes en vez de 60 000. Eso baja los planos a unos 25 ms. Es el
  arreglo barato y seguro, y es el siguiente.
* **51 ms del ancho de ventana.** Ya exprimido por la cuña.

Techo realista sin tocar la LUT: **unos 475 ms** por pulsación, contra 602. Un
21 %, no el 78 % que decía la tabla de arriba. Conviene decirlo claro: **lo de
`e82b1f8` no arregla la lentitud**. Reduce lo que se repinta, que es correcto y
hacía falta, pero el cristal cobra casi lo mismo.

### Y una sospecha que la caja envolvente explica

Navegando, casi todos los repintados salieron como `refresco rápido` —ventana
entera— y no como parciales. `que_cambio()` devuelve una **caja envolvente**
sobre las columnas de byte, así que **dos cambios pequeños en extremos opuestos
cuentan como la pantalla entera**: la cuña del cursor en la columna 0 y el
porcentaje de batería en la 59 son dos columnas de sesenta, y la caja las lee
como 480 px. El aparato estaba enchufado y cargando mientras se medía, o sea
que el indicador de batería se movía solo.

Por eso `que_cambio()` ahora dice también **cuántas** columnas cambiaron, no
solo entre cuáles. Con eso se distingue «una franja ancha de verdad» de «dos
cosas pequeñas lejos», que piden arreglos opuestos y hasta ahora eran el mismo
número.

## Sin esperar a lo que no hace falta (25-12-2026)

**La forma de onda no se ha tocado**, que es de lo que depende el fantasma. Lo que se quitó fue lo
que había alrededor: de los 720 ms de una pulsación, 490 eran del cristal y el resto no hacía falta.

| | Antes | Ahora |
|---|---|---|
| De la tecla a que el cristal empieza a cambiar | ~230 ms | **37 ms** |
| La pulsación entera | 720 ms | **483 ms** |
| Seguidas, cada una | 720 ms | **468 ms** |

* **Los planos van a trozos.** Con `PTIN` puesto se manda solo la ventana, en los dos planos. Es el
  «siguiente paso» que quedaba pendiente arriba.
* **El plano viejo se manda antes del siguiente rápido, no al acabar este** (F-38b sigue valiendo:
  tiene que ir, pero nadie dice cuándo). Así no hace falta esperar al barrido para nada.
* **El barrido corre solo.** `panel_pintar_rapido` vuelve cuando el cristal empieza a cambiar, y la
  tecla siguiente se atiende y se dibuja mientras tanto. El que pinta después espera a que acabe:
  nunca se corta uno a medias (F-39).
* **El panel se queda encendido 1,5 s** entre pulsaciones, y no paga los 45 ms de encender y los 78
  de apagar en cada una. Antes de dormir se apaga siempre.
* **Dibujar y trasponer van de ocho en ocho puntos.** El inicio de nitr0S pasa de 19 a 13 ms, y el
  de Abisal, el más lento, de 45 a 27.

Qué franja ha cambiado lo dice `nucleo/ventana.c`, con sus pruebas: si se quedara corta, fuera de
ella quedaría lo viejo sin que nadie lo repasara. Cuántos rápidos van entre limpieza y limpieza no
ha cambiado.

Se mide con `herramientas/aparato.sh medir`, que graba un nitr0S que se pulsa solo y dice cuánto
tarda. El fantasma no lo ve el cable: eso, con los ojos.
