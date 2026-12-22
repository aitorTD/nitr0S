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
- **El final es la pantalla del revés**, blanca con el círculo negro, después de la animación.
  El aparato no tiene altavoz: tiene que verse de lejos y seguir viéndose.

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
