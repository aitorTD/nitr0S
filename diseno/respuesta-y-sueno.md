# Que el aparato responda: 22-12-2026

El informe: *«la navegación va súper sloppy, enciendo y tarda en funcionar los
botones, a veces al mantener pulsado no funciona, el teclado va lento, y el reloj
se desincroniza cuando se apaga»*. No era una cosa. Eran estas:

| Lo que se notaba | Por qué | Qué se hizo |
| --- | --- | --- |
| Cada tecla tras parar un momento tarda segundos | Sueño profundo a los 10 s: la tecla siguiente era un arranque y un barrido de 1,3 s | Media hora de **sueño ligero** antes del profundo (`sueno_cabezada`) |
| Y la segunda tecla también | La tecla que despertaba no pedía cerrojo: se pintaba y se dormía en el acto | El cerrojo se pide al empezar el bucle |
| Lento también con el cable | Dibujar iba píxel a píxel, con `-Og` y a 160 MHz | Rellenos por bytes, `-O2`, 240 MHz |
| Al encender no hace caso | Las teclas se abrían después de leer la flash | Se abren lo primero y lo pulsado espera en la cola |
| Mantener no enciende o no apaga | Dormido con el dedo en el botón, esa pata se quedaba fuera de las que despiertan | El botón de encendido cuenta como tecla pulsada |
| Se apaga y se enciende solo | Se dormía con el botón aún pulsado, y eso despierta | Se espera a que se suelte |
| Un toque corto en una lateral no hace nada | Menos de 80 ms no llegaba a contar nunca | Cuenta al soltar |
| El reloj se va al apagar | Lo contaba el oscilador RC del ESP32 | Lo lleva el **BM8563** de la placa, que tiene cristal |

## Lo medido y lo que no

* Dibujar las pantallas de muestra: de 512 a 63 millones de instrucciones, con
  las 75 imágenes idénticas bit a bit.
* La onda del panel sigue siendo la que era, unos 460 ms. Es el suelo mientras se
  use la tabla que trae el cristal (ver `fantasmas-y-refresco.md`).
* **El sueño ligero no se puede probar con el cable puesto**, porque con el cable
  no se duerme. Por eso el aparato cuenta las cabezadas y las dice al enchufarlo:
  `Cabezadas: n, m por botón, k fallidas`.
* Lo que gasta el sueño ligero en esta placa **no está medido**. La media hora es
  una elección, no un resultado: es `CABEZADAS_MS` en `nitr0s.c`.

## En el aparato, con el cable puesto

* Dibujar: de unos 180 ms (deducidos del registro de antes) a **14 ms** medidos.
* El BM8563 contesta, guarda la hora y no se separó del Mac en 37 s. En ese mismo
  rato la hora que reconstruía ESP-IDF se iba 143 s.
* La primera vez copió la hora que tenía el aparato, 234 s atrasada. La corrige
  la primera sincronización con internet.
* Un refresco cuesta además **45 ms de encender el panel y 78 de apagarlo**, que
  no estaban en ninguna cuenta. Desde el 25-12-2026 se queda encendido entre
  pulsaciones seguidas, y una tarda 483 ms en vez de 720
  ([cómo](fantasmas-y-refresco.md#sin-esperar-a-lo-que-no-hace-falta-25-12-2026)).
