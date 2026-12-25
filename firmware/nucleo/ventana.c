#include "ventana.h"

#include <string.h>

#define VALE 0x434F4C31u  // «COL1»

// FNV-1a de cada columna, de arriba abajo. El lienzo se lee UNA VEZ y de corrido, y no una vez
// por columna: vive en la PSRAM, que de uno en uno trae una línea de 32 bytes para usar uno.
static void firmar(const uint8_t *bits, uint32_t *out) {
    uint32_t h[N0_VENTANA_COLS];
    for (int c = 0; c < N0_VENTANA_COLS; c++) h[c] = 2166136261u;
    for (int y = 0; y < N0_PANEL_ALTO; y++, bits += N0_VENTANA_COLS)
        for (int c = 0; c < N0_VENTANA_COLS; c++) h[c] = (h[c] ^ bits[c]) * 16777619u;
    memcpy(out, h, sizeof(h));
}

void n0_firmas_poner(n0_firmas_t *f, const uint8_t *bits) {
    firmar(bits, f->col);
    f->vale = VALE;
}

bool n0_firmas_iguales(const n0_firmas_t *f, const uint8_t *bits) {
    if (f->vale != VALE) return false;
    uint32_t h[N0_VENTANA_COLS];
    firmar(bits, h);
    return memcmp(h, f->col, sizeof(h)) == 0;
}

void n0_firmas_olvidar(n0_firmas_t *f) { f->vale = 0; }

n0_cambio_t n0_ventana(n0_firmas_t *f, const uint8_t *bits, int16_t *x, int16_t *w) {
    const n0_firmas_t era = *f;
    n0_firmas_poner(f, bits);
    *x = 0;
    *w = N0_PANEL_ANCHO;
    if (era.vale != VALE) return N0_CAMBIO_ANCHO;
    int c0 = 0, c1 = N0_VENTANA_COLS - 1;
    while (c0 <= c1 && era.col[c0] == f->col[c0]) c0++;
    while (c1 > c0 && era.col[c1] == f->col[c1]) c1--;
    if (c0 > c1) {
        *w = 0;
        return N0_CAMBIO_NADA;
    }
    *x = (int16_t)(c0 * 8);
    *w = (int16_t)((c1 - c0 + 1) * 8);
    return *w > N0_VENTANA_MAX ? N0_CAMBIO_ANCHO : N0_CAMBIO_ESTRECHO;
}
