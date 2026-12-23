// logo — «nitr0S» en Geist Pixel. Siempre el mismo dibujo, a escala entera: cada celda de
// la letra son `k` píxeles, y la S va en su cuadro. Un tema elige la forma del cuadro.
#ifndef NITR0S_LOGO_H
#define NITR0S_LOGO_H
#include "gfx.h"
enum { N0_LOGO_CUADRO = 0, N0_LOGO_MUESCA, N0_LOGO_REDONDO, N0_LOGO_DISCO };
extern const uint16_t n0_logo_celdas[6][19];
extern const uint8_t n0_logo_avance[6];
int16_t n0_logo_ancho(int k, int forma);
// (x, base): donde empieza y dónde se apoya. Devuelve lo que ocupa.
int16_t n0_logo(n0_lienzo_t *l, int16_t x, int16_t base, int k, int forma, uint8_t tinta);
// Solo la S, sin cuadro. Ocupa 13 x 19 celdas.
void n0_logo_s(n0_lienzo_t *l, int16_t x, int16_t base, int k, uint8_t tinta);
#endif
