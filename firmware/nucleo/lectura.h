// lectura — componer una página de libro.
//
// Aparte del `parrafo` de los menús porque leer seguido pide otra cosa: líneas
// parejas a los dos lados, palabras partidas por la sílaba, sangría en vez de
// línea en blanco y títulos que se distingan. En 432 px de ancho caben unas
// cuarenta letras, y sin partir palabras el margen derecho parece una sierra.
//
// EL TEXTO TRAE MARCAS, que pone quien convierte el libro. Un .txt sin ellas se
// compone igual, sin títulos ni saltos de capítulo.
#ifndef NITR0S_LECTURA_H
#define NITR0S_LECTURA_H

#include "fuente.h"
#include "gfx.h"

#define N0_LEC_TITULO 0x01     // el párrafo que sigue es un título
#define N0_LEC_CAPITULO 0x0C   // empieza un capítulo: página nueva

// Los tamaños de letra. El 1 es el de fábrica.
#define N0_LETRAS 4
#define N0_LETRA_DEFECTO 1
const n0_fuente_t *n0_letra(int letra);

// Lo que ocupa el pie de la página de lectura.
#define N0_LEC_PIE 40

// Compone la página que empieza en `txt` y devuelve en qué byte empieza la
// siguiente. Con `l` nulo solo mide, y por ser la misma función lo medido y lo
// pintado no pueden discrepar. Nunca devuelve 0 si queda texto.
//
// Si la página acaba justo al acabar un párrafo, la siguiente empieza en su
// salto de línea: así se sabe que lo que viene lleva sangría.
uint32_t n0_lectura_pagina(n0_lienzo_t *l, int letra, int16_t ancho, int16_t alto,
                           const char *txt);

// Lo mismo, dejando `y0` píxeles arriba para lo que lleve la página.
uint32_t n0_lectura_pagina_en(n0_lienzo_t *l, int letra, int16_t y0, int16_t ancho, int16_t alto,
                              const char *txt);

// La cabeza de una noticia: de dónde sale, cuándo, el titular y una regla. Devuelve lo
// que ocupa; con `l` nulo solo mide. `detalle` es «Fuente · 22 dic», o solo la fecha.
int16_t n0_lectura_cabeza(n0_lienzo_t *l, int16_t ancho, const char *titular, const char *detalle);

// Por dónde se puede partir una palabra española con `n` bytes. Deja en `cortes`
// los desplazamientos en bytes y devuelve cuántos hay. Está aquí para probarlo.
int n0_silabas(const char *pal, int n, uint8_t *cortes, int tope);

#endif
