// surcos — el tema Vinilo: un disco. Negro, enorme y con sus surcos, que a un bit son hilos
// en blanco, más juntos donde da la luz.
#ifndef NITR0S_SURCOS_H
#define NITR0S_SURCOS_H
#include "gfx.h"
#define N0_SURCOS_ALTO 160   // lo que ocupa el disco que asoma al pie de una lista
#define N0_SURCOS_CERCA 44   // lo menos que baja el disco en el inicio
#define N0_SURCOS_ENTERO 330 // y lo más, si hay sitio
// Un disco de radio `r1` con la galleta de radio `r0`. `v` es el color del vinilo. Con `luz`, los
// surcos que brillan se abren en abanico hacia (lx, ly) y hacia el lado contrario.
void n0_surcos_disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t lx, int32_t ly, uint8_t v);
void n0_surcos_llena(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v);
void n0_surcos_hilo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v);
// El trazo del tema, que son tres hilos: recto, y en arco de `mil` milésimas desde arriba.
void n0_surcos_regla(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
void n0_surcos_arco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, uint8_t v);
// Las barras de una grabación: gordas hasta `mil`, y de un hilo lo que falta por sonar.
void n0_surcos_onda(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v);
// El triángulo de reproducir, de `w` por `h`.
void n0_surcos_toca(n0_lienzo_t *l, int16_t x, int16_t cy, int16_t w, int16_t h, uint8_t v);
// El inicio: el canto de un disco que baja desde la cabecera, de `y0` a `y1`.
void n0_surcos_inicio(n0_lienzo_t *l, int16_t y0, int16_t y1);
// El disco que asoma por la esquina, al pie de una lista.
void n0_surcos_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v);
// El Pomodoro: `mil` es lo que queda por sonar, y `n`, los minutos, que son los surcos. El brazo va
// donde va la aguja, o levantado.
void n0_surcos_suena(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t n, int32_t mil, bool levantado, uint8_t v);
#endif
