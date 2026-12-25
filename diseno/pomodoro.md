# Pomodoro

El motor está en `firmware/nucleo/pomodoro.c`, la app en `firmware/apps/pomodoro.c` y lo que
lo guarda y lo despierta en `nitr0s.c`.

## Lo que se decidió

- **Minutos y no segundos.** Un refresco del panel son unas seis décimas. El número y el
  anillo cambian juntos, una vez por minuto.
- **Va por hora de pared.** Se guarda a qué hora empezó y no cuánto queda: así sobrevive a
  dormir, a cerrar la app y a un reinicio. Sin hora de fiar no se puede empezar.
- **Mientras cuenta no hay sueño profundo**, solo cabezadas de un minuto. Al cumplirse, la
  app se abre sola encima de lo que hubiera.
- **De más se cuenta una hora como mucho.** Si nadie pulsa en ese rato no hay nadie, y sin
  tope una noche olvidada serían ocho horas de concentración y la batería.
- **Apagar pausa.** Si el tiempo se cumplió con el aparato muerto, vale lo previsto.
- **Saltar y Reiniciar apuntan el tiempo**, pero el bloque solo cuenta si se terminó.
- **Otro día, ciclo nuevo**: no se retoma el bloque tres de ayer.
- **El final es la pantalla del revés**, blanca con el círculo negro. Se ve al quitar el cartel.
  El aparato no tiene altavoz: tiene que verse de lejos y seguir viéndose.
- **Cada tema acaba a su manera** (`nucleo/final.c`): siete estampas, casi todas lo contrario de la anterior,
  y la última con «Fin del enfoque» o «Fin del descanso» de lado a lado. Parte de lo que se tenía delante y
  no se parece a la del recordatorio del mismo tema: desde lejos hay que saber cuál de las dos ha sido.
- **Esa última se queda puesta** hasta que se pulsa un botón, y lo dice debajo. El primero la quita y deja
  ver los minutos de más; el siguiente cierra el tramo.

  | Tema | Cómo acaba |
  | --- | --- |
  | nitr0S | Un cuentarrevoluciones que se pasa de vueltas y mete el nitro |
  | Limpio | La bolita se cae del aro, y las ondas del golpe llenan la pantalla |
  | Papel | La página del reloj de bolsillo se rasga hasta quedar en trizas |
  | Clásico | Una bomba de dibujos con la mecha cada vez más corta |
  | Cupertino | El sol se pone en el agua y amanece de golpe |
  | Windows 95 | El reloj de arena vuelca y el ordenador se cuelga |
  | Outer Wilds | Un agujero negro se traga el sistema solar |
  | Abisal | Un calamar gigante rodea al buceador y lo tapa todo de tinta |
  | Vinilo | Un altavoz a todo volumen, y la onda que sale de él |
  | Alhambra | Una granada se abre en estrella de ocho y revienta en granos |

## El aspecto

Lo puso el autor con una captura de su Pomodoro de escritorio: fondo negro, esfera con una
marca por minuto, aro con su bolita, píldora de fases y tarjetas redondeadas. Lo que allí va
en gris aquí se dice con el grosor: lo gastado es un hilo y marcas cortas; en pausa, a cuadros.
Es el estilo de esta app; las demás siguen la [línea de diseño](linea-de-diseno.md).

## Teclas

| | Temporizador | Historial | Ajustes |
| - | - | - | - |
| Canto | nada | cambia de periodo | recorre las filas |
| 1ª de abajo | salir; mantener, reiniciar | volver | volver |
| 2ª de abajo | empezar, pausar, seguir; mantener, saltar | nada | elegir (última fila) |
| 3ª y 4ª | historial, ajustes | cambia de periodo | menos, más |

Con el tiempo cumplido, las seis hacen lo mismo: pasar a lo siguiente, sin empezarlo.

## Lo que se guarda

Un bloque en la NVS con el estado, los ajustes y las cuentas: 40 días, 12 meses y el total.
No se sincroniza con la Pi: si se borra la NVS, se pierde.
