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

* **Arriba y abajo emiten AL PULSAR.** No tienen acción larga propia
  —mantenerlas repite cada 600 ms— así que no hay nada que esperar a ver.
  Esperar al soltar regalaba los 150-200 ms que dura la pulsación en cada
  movimiento del menú, encima de los 600 del refresco.
* **OK y Atrás emiten AL SOLTAR**, o a los 600 ms si sigues apretando. No queda
  otra: emitir al pulsar haría imposible distinguir la pulsación larga.

### Dos a la vez

Hoy **gana la primera de la tabla** y la otra se ignora. Está escrito así a
propósito —«dos dedos a la vez no es una intención, es un accidente»— y es lo
primero que hay que cambiar para que existan las combinaciones.

## Lo que hace cada acción

| Tecla | Corta | Larga |
|-------|-------|-------|
| Arriba | `ANTERIOR` | repite `ANTERIOR` |
| Abajo | `SIGUIENTE` | repite `SIGUIENTE` |
| OK | `ELEGIR` | `ELEGIR_LARGO` |
| Atrás | `ATRAS` | `ATRAS_LARGO` |

El núcleo solo ve esas acciones: no sabe que hay cuatro botones ni cómo están
cableados. La lista está **cerrada** y son once: `SIGUIENTE`, `ANTERIOR`,
`ELEGIR`, `ATRAS`, `MENU`, `1`, `2`, `3`, `4`, `ELEGIR_LARGO`, `ATRAS_LARGO`.
`MENU` y las cuatro numeradas existen en el núcleo y **hoy no las produce
ninguna tecla**: son exactamente los huecos a los que puede ir a parar una
tecla sin uso o una combinación.

Qué hace cada acción depende de la pantalla. En el inicio, `ATRAS` es
«Dormir». En Ajustes, `ELEGIR_LARGO` sobre la fila de la pantalla es «Calibrar
pantalla».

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

Poder **cambiar qué hace cada tecla** y **asignar combinaciones**, desde
Ajustes y sin recompilar. Pedido por el autor el 16-12-2026.

Lo que hace falta para eso, y en este orden:

1. Cerrar el mapa físico con el experimento de arriba, y averiguar si GPIO5 y
   GPIO2 son teclas de verdad. Dejar configurar una tecla que no existe es
   regalar una forma de quedarse sin entrada.
2. Que dos teclas a la vez dejen de resolverse «gana la primera».
3. El mapa en NVS y una pantalla en Ajustes para editarlo.
4. **Un seguro contra quedarse fuera.** Con las teclas remapeadas se puede
   llegar a un mapa sin `ARRIBA`, sin `ELEGIR` o sin `ATRAS`, y entonces no hay
   forma de volver a Ajustes a arreglarlo. El editor tiene que negarse a
   guardar un mapa así, y además tiene que haber una vuelta a los valores de
   fábrica que no dependa de la configuración.
