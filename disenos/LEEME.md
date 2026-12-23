# Un estilo nuevo para cada tema del aparato

Propuesta de diseño para los siete temas de la pantalla de tinta (480 × 800, un bit). **No está
aplicada**: `firmware/` sigue igual. Las láminas son capturas del simulador, hechas con una copia
del firmware a la que solo se le ha cambiado la forma de pintar.

## Qué hay aquí

- `todos-los-temas.png`: inicio, lista y Pomodoro de los siete temas, juntos.
- `1-nitro/` … `7-outer-wilds/`: 23 pantallas de cada tema a tamaño real, y
  `_antes-y-despues.png` con el diseño de hoy arriba y la propuesta debajo.
- `propuesta.patch`: el cambio completo, por si quieres aplicarlo.
- `primer-intento/`: el borrador anterior, que movía cosas de sitio. Se puede borrar.

## Qué le pasa al diseño de hoy

1. Casi todos los temas comparten la misma rejilla de cajas y se distinguen poco de lejos.
2. El logotipo cambia de letra en cada tema y nunca es el pixelado.
3. Limpio, Papel y Clásico enseñan la hora con la letra de Nitro.
4. En Cupertino, todos los iconos son negros y la aplicación elegida apenas se distingue.
5. El fondo de Windows 95 es una trama densa, de las que más fantasma dejan en la tinta.
6. En Outer Wilds las tarjetas cortan la luna y los árboles, y asoman trozos sueltos.

## Lo común

El logotipo es siempre «nitr0S» en Geist Pixel, con la S en su cuadro. Está dibujado a escala
entera, así que cada píxel sale cuadrado. Lo único que cambia es la forma del cuadro.

## Los siete

| Tema | La idea | Lo que cambia |
|---|---|---|
| **Nitro** | El píxel del logotipo, en todo | Cabecera e inicio con una banda negra. Tarjetas, botones, casillas y Pomodoro con la esquina mordida. Sombra más dura |
| **Limpio** | Nada que no haga falta | Sin cajas ni rayas. Títulos grandes. Cada tecla lleva una marca corta encima, más ancha en la principal. Hora en Inter |
| **Papel** | Un periódico | Filete doble bajo el título y en el pie. Columnas separadas por una raya fina en lugar de cajas. Hora en Literata |
| **Clásico** | Un ordenador de 1984 | Esquinas de pantalla redondeadas. Iconos a píxel gordo. Las filas, dentro de una sola ventana. Doble cerco en el botón principal. Triángulo como marca de selección |
| **Cupertino** | Cápsulas y un sol | Pie en una cápsula negra con la tecla principal en blanco. Iconos huecos y lleno el elegido. El Pomodoro es un sol que se pone dentro del aro |
| **Windows 95** | El biselado, nítido | Relieve con líneas y no con trama. Escritorio de puntos ralos. Lista en un solo campo. La S en el botón Inicio |
| **Outer Wilds** | Una carta estelar impresa | **Fondo blanco y tinta negra en todas las pantallas**, también el Pomodoro y el apagado. Cada tarea pendiente es un planeta. Órbitas de puntos en lugar de cajas |

## Lo que se ha comprobado

- **La estructura es la misma.** Se han comparado las 1.288 pantallas que saca el simulador, con la
  misma hora en las dos versiones, mirando qué textos salen y en qué punto. Solo cambian:
  - el logotipo;
  - los títulos de Limpio y Papel, que son más grandes (los de Papel, además, se centran de nuevo);
  - las etiquetas de Limpio, que pasan de mayúsculas a minúsculas;
  - la altura de algún número grande en Clásico;
  - algún título largo de Cupertino y Windows 95, que ahora baja de tamaño para leerse más entero.
- **El parche se aplica limpio** sobre la versión actual.

## Lo que falta si decides aplicarlo

- **No se ha visto en el aparato real.** El fantasma que dejan la banda negra de Nitro y la cápsula
  de Cupertino, y lo que tardan en refrescar, hay que mirarlos en la tinta.
- **Tres pruebas habrá que adaptarlas.** Miden la tinta del diseño de hoy:
  - `test_el_texto_no_se_sale` cuenta como fallo la banda negra de Nitro, que llega hasta el borde;
  - `test_la_pila_dibuja_lo_que_queda` espera la batería en negro sobre blanco, y en Nitro va al revés;
  - la que mide dónde acaba la hoja de apagado busca la raya del pie, que Limpio ya no tiene.
- En el simulador de este Mac, `make sim` y `make pruebas` no compilan tal cual, tampoco sin el
  parche. Hace falta `CC="cc -include stdio.h -Wno-unsequenced"`.
