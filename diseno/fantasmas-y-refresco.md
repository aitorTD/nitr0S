# Fantasmas, y por qué limpiarlos cuesta

El aparato deja restos de lo que había antes. Es la pregunta del autor el
16-12-2026: **¿se puede quitar sin afectar al rendimiento?**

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

## Lo que hay hoy, que es un parche bueno

El barrido de limpieza espera a que dejes de pulsar. Dos condiciones:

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

`panel_pintar_parcial(bits, x, y, w, h, &ms_onda)` refresca solo un rectángulo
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
