# La pantalla de inicio

El tablero que ve el aparato al despertar. El árbol de vista y el renderizador
están escritos (`nucleo/render.c`, función `tablero`); lo que falta es casi
todo lo demás.

## Qué hay hoy

Franja de estado, reloj grande, tiempo y fecha, panel de recordatorios con
borde discontinuo, rejilla de ocho aplicaciones con icono y rótulo, y pie. Lo
que no se sabe se pinta como **hueco marcado** —una raya— y nunca como un valor
de ejemplo.

El tablero tiene maqueta propia: no pasa por cabecera/cuerpo/barra como el
resto de pantallas, y de la maqueta solo coge las fuentes. Por eso sale igual
con `densa`, `holgada` y `cuna`.

Para verlo sin aparato:

    make sim && ./nitr0sim /tmp/pant
    cd ../herramientas/pbm2png && go run . /tmp/pant/densa-inicio.pbm

Hay dos muestras: `inicio` (como está hoy) e `inicio-lleno` (con datos de
mentira, solo para juzgar la maqueta).

## Lo que falta, por orden de lo que más se nota

### 1. No se parece a la maqueta

Dicho por el autor el 16-12-2026, y es verdad. Lo que hay es la ESTRUCTURA de
la maqueta —las mismas piezas en el mismo sitio— con el acabado de un
renderizador de listas. Falta la pasada de diseño de verdad: pesos, aire,
jerarquía, el tratamiento de la franja de estado y del panel.

Referencias en el repositorio: `diseno/maqueta-pantalla-principal.html` y
`diseno/sistema-de-diseno.md`.

### 2. Las tipografías no son las elegidas

El aparato pinta con **DejaVu Sans**, que el propio generador marca como
MARCADOR DE POSICIÓN. Las elegidas están escritas en el cuaderno y ya están en
el repositorio, en `firmware/wasm/`, porque la consola web sí las usa:

| Sitio                        | Elegida        | Fichero en el repo     |
|------------------------------|----------------|------------------------|
| Logo nitr0S                  | Geist Pixel    | `GeistPixel.woff2`     |
| Títulos y textos secundarios | Michroma       | `Michroma.woff2`       |
| Resto de textos              | Cantata One    | *no está*              |
| Datos y reloj                | JetBrains Mono | `JetBrainsMono.woff2`  |

El reloj YA usa JetBrains Mono Bold, porque hubo que generar una fuente nueva
para él de todas formas. Las demás siguen en DejaVu.

El obstáculo es de formato, no de licencia: `herramientas/genfuente` lee
TrueType y OpenType, y eso son woff2. Hace falta descomprimirlas primero.

### 3. Los iconos son de poca calidad

Son trazos de línea sobre una caja de 24x24 (`nucleo/iconos.c`), dibujados a
mano contra los SVG de la maqueta. Se ven, pero no están a la altura. Opciones,
de menos a más trabajo: redibujarlos con más cuidado sobre la misma rejilla;
subir la rejilla a 48 y aprovechar que el panel tiene 217 PPI; o pasar a mapas
de bits y renunciar a que escalen.

### 4. Hay texto que se corta

«GRANADA · ESTACIÓN CENTRAL» no cabe al lado de la fecha y se recorta. El
renderizador ya le da todo el ancho que la fecha deja libre, así que el
problema es de contenido y de tamaño de fuente, no de colocación: a 18 px no
caben las dos cosas en 480 px. El autor dice que «estación central» sobra.

## Decisiones ya tomadas que conviene no deshacer sin pensarlo

- **Lo que no hay se marca.** Un 100 % de batería inventado es exactamente lo
  que impide notar que la batería se está yendo.
- **El icono se elige por el ID de la app**, no por su posición en la rejilla:
  una app prevista conserva su dibujo el día que se escriba de verdad.
- **El pie sustituye a la barra de acciones.** El tablero no dibuja las
  etiquetas de los botones; las acciones siguen declaradas en el árbol, para la
  consola web y para el validador, pero en el aparato ya no se ven. Es una
  deuda, no un descuido: hay que decidir si el inicio las necesita.

## Los datos que el tablero todavía no tiene

| Dato          | Dónde está        | Qué falta                                      |
|---------------|-------------------|------------------------------------------------|
| Batería       | CW2017 en I2C 0x63| El driver. Las patas ya se conocen (F-34).     |
| Hora          | En el aparato     | `reloj_estado` dice si es fiable, no qué hora. |
| Tiempo        | En ninguna parte  | La cadena entera: servidor, sincronía y campo. |
| Recordatorios | En la app Tareas  | Un servicio de vista cruzada entre apps.       |
| Sincronía     | `sync_estado`     | Solo el cable: el lanzador no tiene contexto.  |

La última es la más barata con diferencia.
