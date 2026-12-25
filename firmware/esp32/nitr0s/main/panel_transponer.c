#include "panel_transponer.h"

#include <string.h>

void panel_transponer_lento(const uint8_t *bits, uint8_t *plano) {
    // En el panel 1 es blanco; en el núcleo, tinta.
    memset(plano, 0xFF, PANEL_PLANO_BYTES);
    for (int y = 0; y < N0_PANEL_ALTO; y++)
        for (int x = 0; x < N0_PANEL_ANCHO; x++)
            if (bits[y * PANEL_BYTES_POR_FILA + x / 8] & (0x80u >> (x & 7)))
                plano[(PANEL_PUERTAS_VIS - 1 - x) * PANEL_FILA_BYTES + y / 8] &= (uint8_t)~(0x80u >> (y & 7));
}

// Un cuadrado de 8x8 píxeles, filas por columnas (Hacker's Delight, 7-3): ocho bytes de una vez en
// lugar de 64 vueltas. out[j] es la columna j.
static inline void transponer8x8(const uint8_t *in, uint8_t *out) {
    enum { P = PANEL_BYTES_POR_FILA };
    uint32_t x = ((uint32_t)in[0] << 24) | ((uint32_t)in[P] << 16) | ((uint32_t)in[2 * P] << 8) | in[3 * P];
    uint32_t y = ((uint32_t)in[4 * P] << 24) | ((uint32_t)in[5 * P] << 16) | ((uint32_t)in[6 * P] << 8) | in[7 * P];
    uint32_t t;
    t = (x ^ (x >> 7)) & 0x00AA00AAu; x = x ^ t ^ (t << 7);
    t = (y ^ (y >> 7)) & 0x00AA00AAu; y = y ^ t ^ (t << 7);
    t = (x ^ (x >> 14)) & 0x0000CCCCu; x = x ^ t ^ (t << 14);
    t = (y ^ (y >> 14)) & 0x0000CCCCu; y = y ^ t ^ (t << 14);
    t = (x & 0xF0F0F0F0u) | ((y >> 4) & 0x0F0F0F0Fu);
    y = ((x << 4) & 0xF0F0F0F0u) | (y & 0x0F0F0F0Fu);
    x = t;
    out[0] = (uint8_t)(x >> 24); out[1] = (uint8_t)(x >> 16); out[2] = (uint8_t)(x >> 8); out[3] = (uint8_t)x;
    out[4] = (uint8_t)(y >> 24); out[5] = (uint8_t)(y >> 16); out[6] = (uint8_t)(y >> 8); out[7] = (uint8_t)y;
}

bool panel_transponer(const uint8_t *bits, uint8_t *plano, int c0, int c1, panel_caja_t *cambio) {
    int p0 = PANEL_PUERTAS_VIS, p1 = 0, b0 = PANEL_FILA_BYTES, b1 = 0;
    for (int c = c0; c < c1; c++) {
        // Las ocho puertas de esta columna de bytes, de la última a la primera.
        const int base = PANEL_PUERTAS_VIS - 1 - c * 8;
        for (int b = 0; b < PANEL_FILA_BYTES; b++) {
            uint8_t t[8];
            transponer8x8(bits + (size_t)b * 8 * PANEL_BYTES_POR_FILA + c, t);
            uint8_t *d = plano + (size_t)base * PANEL_FILA_BYTES + b;
            for (int j = 0; j < 8; j++, d -= PANEL_FILA_BYTES) {
                const uint8_t v = (uint8_t)~t[j];
                if (*d == v) continue;
                *d = v;
                const int p = base - j;
                if (p < p0) p0 = p;
                if (p >= p1) p1 = p + 1;
                if (b < b0) b0 = b;
                if (b >= b1) b1 = b + 1;
            }
        }
    }
    if (p1 <= p0) return false;
    // Las puertas, también de ocho en ocho: es como las cuenta el lienzo.
    *cambio = (panel_caja_t){(int16_t)(p0 & ~7), (int16_t)((p1 + 7) & ~7), (int16_t)(b0 * 8), (int16_t)(b1 * 8)};
    return true;
}
