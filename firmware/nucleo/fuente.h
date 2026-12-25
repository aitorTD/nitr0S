// fuente — tipografía de mapa de bits, 1 bit por píxel.
//
// §12.1 del brief: el texto se pinta con fuentes pre-renderizadas en un
// conjunto fijo de tamaños incrustadas en flash. Es una decisión de
// rendimiento, e implica que la escala tipográfica es un conjunto pequeño y
// cerrado, no una escala libre.
//
// La FAMILIA y los TAMAÑOS concretos son decisiones del autor (§12.2). Aquí
// solo está la interfaz: cambiar de tipografía es regenerar los datos con
// herramientas/genfuente, sin tocar una línea del renderizador.
#ifndef NITR0S_FUENTE_H
#define NITR0S_FUENTE_H

#include <stdint.h>

#include "gfx.h"

typedef struct {
    uint16_t cp;      // punto de código Unicode
    int8_t w, h;      // tamaño del mapa
    int8_t xoff, yo;  // desplazamiento respecto al origen de la línea base
    int8_t avance;    // cuánto avanza el cursor
    uint16_t off;     // desplazamiento dentro del vector de bits
} n0_glifo_t;

// Si el nombre empieza por «*», los mapas van prensados, que es como se guardan las letras grandes:
// de cada fila, un byte que dice cuáles de los suyos cambian respecto a la de arriba (el bit alto,
// el primero) y detrás, solo esos, con lo que cambia. Como mucho 64 puntos de ancho.
typedef struct {
    const char *nombre;
    int16_t alto_linea;
    int16_t ascenso;
    int16_t n_glifos;
    const n0_glifo_t *glifos;
    const uint8_t *bits;
} n0_fuente_t;

// Decodifica un carácter UTF-8. Devuelve cuántos bytes consumió, 0 al final.
// El texto del proyecto es UTF-8 porque el español lo necesita.
int n0_utf8(const char *s, uint32_t *cp);

// Ancho en píxeles de una cadena, y de un prefijo de n bytes.
int16_t n0_texto_ancho(const n0_fuente_t *f, const char *s);
int16_t n0_texto_ancho_n(const n0_fuente_t *f, const char *s, int n);

// Cuánto sube el texto por encima de la línea base, de verdad. NO es el
// ascenso de la fuente: el ascenso reserva sitio para tildes y para letras que
// esta cadena puede no tener, y en un titular grande esos píxeles de más se
// ven como un hueco. Sirve para apoyar una pieza grande contra el borde de
// arriba sin dejar aire de sobra.
int16_t n0_texto_subida(const n0_fuente_t *f, const char *s);

// Pinta en (x, línea base y). Devuelve el ancho pintado.
int16_t n0_texto_pintar(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                        const char *s, uint8_t color);

// Igual, pero solo los n primeros BYTES. Es lo que hace falta para partir una
// cadena por un espacio sin copiarla a ningún sitio.
int16_t n0_texto_pintar_n(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                          const char *s, int n, uint8_t color);

// Pinta recortando a un ancho máximo, con elipsis si no cabe. Devuelve true si
// hubo que recortar: quien llama puede decidir paginar en vez de truncar.
int n0_texto_pintar_ancho(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                          const char *s, int16_t ancho_max, uint8_t color);

#endif
