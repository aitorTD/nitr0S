#include "logo.h"

// Geist Pixel (OFL 1.1) en su propia cuadrícula: un bit por celda, 19 de alto. «nitr0S».
static const uint16_t CELDAS[6][19] = {
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x33E0,0x37F0,0x3838,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018,0x3018},
    {0x0C00,0x0C00,0x0C00,0x0000,0x0000,0x7C00,0x7C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x7F80,0x7F80},
    {0x0000,0x0000,0x1800,0x1800,0x1800,0x7F80,0x7F80,0x1800,0x1800,0x1800,0x1800,0x1800,0x1800,0x1800,0x1800,0x1800,0x1800,0x0F80,0x0780},
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x3CE0,0x3DE0,0x0E00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x0C00,0x3F80,0x3F80},
    {0x07C0,0x1FF0,0x1830,0x3038,0x3078,0x606C,0x60CC,0x60CC,0x618C,0x618C,0x630C,0x630C,0x660C,0x660C,0x3C18,0x3C18,0x1830,0x1FF0,0x07C0},
    {0x07E0,0x1FF8,0x181C,0x300C,0x3006,0x3006,0x3000,0x3800,0x1F80,0x07F0,0x00FC,0x001C,0x0006,0x3006,0x3006,0x3006,0x180C,0x1FFC,0x07F0},
};
static const uint8_t AVANCE[6] = {15, 10, 10, 12, 15, 17};

static void letra(n0_lienzo_t *l, int cual, int x, int y, int k, uint8_t tinta) {
    for (int f = 0; f < 19; f++)
        for (int c = 0; c < 16; c++)
            if (CELDAS[cual][f] & (0x8000u >> c))
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + c * k), (int16_t)(y + f * k), (int16_t)k, (int16_t)k}, tinta);
}

// El cuadro de la S, en celdas: el disco necesita más sitio que el cuadrado.
static int lado(int forma) { return forma == N0_LOGO_DISCO ? 29 : 19; }

int16_t n0_logo_ancho(int k, int forma) {
    int w = 1 + lado(forma);
    for (int i = 0; i < 5; i++) w += AVANCE[i];
    return (int16_t)((w - 2) * k);  // la n trae dos celdas de aire delante
}

void n0_logo_s(n0_lienzo_t *l, int16_t x, int16_t base, int k, uint8_t tinta) { letra(l, 5, x - 2 * k, base - 19 * k, k, tinta); }

int16_t n0_logo(n0_lienzo_t *l, int16_t x, int16_t base, int k, int forma, uint8_t tinta) {
    int cx = x - 2 * k;
    for (int i = 0; i < 5; i++) {
        letra(l, i, cx, base - 19 * k, k, tinta);
        cx += AVANCE[i] * k;
    }
    cx += k;
    const int w = lado(forma), h = forma == N0_LOGO_DISCO ? 29 : 25;
    const n0_rect_t t = {(int16_t)cx, (int16_t)(base - (19 + (h - 19) / 2) * k), (int16_t)(w * k), (int16_t)(h * k)};
    n0_rect_redondo(l, t, (int16_t)(forma == N0_LOGO_DISCO ? t.w / 2 : forma == N0_LOGO_REDONDO ? 5 * k : 0), tinta);
    if (forma == N0_LOGO_MUESCA)
        for (int e = 0; e < 4; e++)
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(e & 1 ? t.x + t.w - 2 * k : t.x), (int16_t)(e & 2 ? t.y + t.h - 2 * k : t.y), (int16_t)(2 * k), (int16_t)(2 * k)}, !tinta);
    n0_logo_s(l, (int16_t)(cx + (w - 13) / 2 * k), base, k, !tinta);
    return n0_logo_ancho(k, forma);
}
