// menhir — el tema Menhir: losas talladas a golpes, cazoletas con sus anillos, un corro de piedras
// y la luna detrás. Las estampas son dibujo propio: ver herramientas/genmenhir.py.
#ifndef NITR0S_MENHIR_H
#define NITR0S_MENHIR_H
#include "gfx.h"
#define N0_MENHIR_ALTO 160    // lo que ocupa el dibujo del pie de una lista
#define N0_MENHIR_CERCA 44    // lo que piden las piedras del inicio
#define N0_MENHIR_ENTERO 340  // y lo más, con toda la noche encima
// Una losa: un rectángulo al que cada esquina se le ha saltado de una manera. Llena, hueca o del revés.
void n0_menhir_losa(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_menhir_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_menhir_invertir(n0_lienzo_t *l, n0_rect_t r);
// Un canto, casi redondo, de radio `r`.
void n0_menhir_canto(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v);
void n0_menhir_invertir_canto(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r);
// Una piedra hincada vista de frente, de `w` por `h`.
void n0_menhir_piedra(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t v);
// Una cazoleta con anillos hasta `r`, uno cada `paso`, y el canalillo que los corta hacia abajo.
void n0_menhir_cazoleta(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t paso, int32_t grueso, uint8_t v);
// Un surco picado: a golpes, para separar, o seguido y de canto roto, para la cabecera.
void n0_menhir_picado(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
void n0_menhir_surco(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
// Una cuenta de muescas, de cinco en cinco, cortadas hasta `mil`.
void n0_menhir_muescas(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v);
// `n` piedras en corro vistas desde arriba, a `rm` del centro. En pie hasta `mil`; con `a_cuadros`, a medias.
void n0_menhir_corro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rm, int32_t largo, int32_t n, int32_t mil, bool a_cuadros, uint8_t v);
// Un punto que da la vuelta con el tiempo: la luna, a `r` del centro.
void n0_menhir_luna(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, uint8_t v);
// El inicio: la cabecera es de noche, y de `y0` a `y1` la noche acaba en un prado con su corro.
void n0_menhir_cabecera(n0_lienzo_t *l, int16_t alto);
void n0_menhir_inicio(n0_lienzo_t *l, int16_t y0, int16_t y1);
void n0_menhir_noche(n0_lienzo_t *l);
void n0_menhir_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v);
#endif
