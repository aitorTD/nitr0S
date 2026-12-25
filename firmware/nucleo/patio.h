// patio — el tema Alhambra: el patio de los Leones de noche, los faroles, el yeso y la
// geometría de los azulejos. Las estampas son dibujo propio: ver herramientas/genalhambra.py.
#ifndef NITR0S_PATIO_H
#define NITR0S_PATIO_H
#include "gfx.h"
#define N0_PATIO_ALTO 160    // lo que ocupa el dibujo del pie de una lista
#define N0_PATIO_CERCA 42    // lo que piden los arcos de yeso del inicio
#define N0_PATIO_ENTERO 330  // y lo más, con los faroles colgando
// Una cartela: un rectángulo con las esquinas mordidas hacia dentro. Llena, hueca o del revés.
void n0_patio_cartela(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_patio_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_patio_invertir(n0_lienzo_t *l, n0_rect_t r);
// La estrella de ocho, que son dos cuadrados cruzados. `r`, hasta la punta; `giro`, en décimas
// de grado.
void n0_patio_estrella(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t giro, uint8_t v);
void n0_patio_invertir_estrella(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r);
// `n` estrellas en corro, a `rm` del centro. Llenas hasta `mil`; con `a_cuadros`, a medias.
void n0_patio_corona(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rm, int32_t rs, int32_t n, int32_t mil, bool a_cuadros, uint8_t v);
// El alicatado, estrellas y cruces, dentro de un rectángulo o de un círculo.
void n0_patio_azulejos(n0_lienzo_t *l, n0_rect_t r, int32_t paso, int32_t cx, int32_t cy, int32_t radio, uint8_t v);
// Una cenefa de rombos entre dos hilos (siete puntos de alto), un hilo con rombos en las puntas
// y una barra de rombos llena hasta `mil`.
void n0_patio_cenefa(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
void n0_patio_hilo(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
void n0_patio_barra(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v);
void n0_patio_rombo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint8_t v);
// La cabecera del inicio, de noche; y colgando de ella, de `y0` a `y1`, unos arcos de yeso y, si
// caben, faroles.
void n0_patio_cabecera(n0_lienzo_t *l, int16_t alto);
void n0_patio_toques(n0_lienzo_t *l, int16_t y0, int16_t y1);
// La pantalla apagada: el Patio de los Leones, visto desde la galería.
void n0_patio_noche(n0_lienzo_t *l);
// Al pie de una lista: medio rosetón, o la fuente.
void n0_patio_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v);
void n0_patio_farol(n0_lienzo_t *l, int16_t cx, int16_t y, uint8_t v);
void n0_patio_farol_cerca(n0_lienzo_t *l, int16_t cx, int16_t y, uint8_t v);
#endif
