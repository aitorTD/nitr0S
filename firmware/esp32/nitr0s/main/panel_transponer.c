#include "panel_transponer.h"

#include <string.h>

// --- La versión obvia --------------------------------------------------------
//
// Una vuelta por píxel: 480 puertas x 800 fuentes son 384 000 vueltas por
// plano, y cada vuelta hace una multiplicación, una lectura y dos máscaras.
// Medido en el aparato salían unos 50 ms por plano, 100 ms por refresco, que
// es la cuarta parte de lo que se tardaba en pintar una pantalla.

bool panel_transponer_lento_con(const uint8_t *bits, bool invertir, int espejo_fuente,
                                int espejo_puerta, panel_emitir_fn emitir, void *ctx) {
    uint8_t fila[PANEL_FILA_BYTES];

    // En este panel 1 es blanco; el núcleo usa 1 = tinta. De ahí la inversión.
    memset(fila, 0xFF, sizeof(fila));
    for (int g = 0; g < PANEL_PUERTA_PRIMERA; g++)
        if (!emitir(ctx, fila)) return false;

    for (int g = 0; g < PANEL_PUERTAS_VIS; g++) {
        int x = espejo_puerta ? (PANEL_PUERTAS_VIS - 1 - g) : g;
        memset(fila, 0xFF, sizeof(fila));
        for (int f = 0; f < PANEL_FUENTES; f++) {
            int y = espejo_fuente ? (PANEL_FUENTES - 1 - f) : f;
            const uint8_t *src = bits + (size_t)y * PANEL_BYTES_POR_FILA + (x >> 3);
            if (*src & (uint8_t)(0x80u >> (x & 7)))
                fila[f >> 3] &= (uint8_t)~(0x80u >> (f & 7));
        }
        if (invertir)
            for (size_t i = 0; i < sizeof(fila); i++) fila[i] = (uint8_t)~fila[i];
        if (!emitir(ctx, fila)) return false;
    }

    memset(fila, 0xFF, sizeof(fila));
    for (int g = PANEL_PUERTA_PRIMERA + PANEL_PUERTAS_VIS; g < PANEL_PUERTAS_DIR; g++)
        if (!emitir(ctx, fila)) return false;

    return true;
}

// --- La versión rápida -------------------------------------------------------
//
// La idea entera: una transposición de 8x8 BITS cuesta lo mismo que mover ocho
// bytes, y entrega los ocho de golpe. Se leen ocho filas del lienzo en el mismo
// byte de ancho —o sea un cuadrado de 8x8 píxeles— y salen ocho bytes, uno para
// cada una de ocho puertas distintas. Así se pasa de una vuelta por PÍXEL a una
// vuelta por cada 64, con doce operaciones enteras en medio en vez de 64.
//
// El precio es que hacen falta OCHO filas de salida a la vez, porque cada
// cuadrado toca ocho puertas: 800 bytes de bloque. Y que las puertas hay que
// recorrerlas en el orden que pide el espejo, que es al revés que los bytes del
// lienzo.

// Transposición de 8x8 bits (Hacker's Delight, 7-3). `in` son ocho bytes
// separados por `paso`; a la vuelta out[j] lleva en su bit j-ésimo... al revés:
// out[j] tiene puesto el bit (0x80>>k) exactamente si in[k*paso] tenía puesto
// el (0x80>>j). O sea, filas por columnas.
static inline void transponer8x8(const uint8_t *in, int paso, uint8_t *out) {
    uint32_t x = ((uint32_t)in[0] << 24) | ((uint32_t)in[paso] << 16) |
                 ((uint32_t)in[2 * paso] << 8) | (uint32_t)in[3 * paso];
    uint32_t y = ((uint32_t)in[4 * paso] << 24) | ((uint32_t)in[5 * paso] << 16) |
                 ((uint32_t)in[6 * paso] << 8) | (uint32_t)in[7 * paso];
    uint32_t t;
    t = (x ^ (x >> 7)) & 0x00AA00AAu; x = x ^ t ^ (t << 7);
    t = (y ^ (y >> 7)) & 0x00AA00AAu; y = y ^ t ^ (t << 7);
    t = (x ^ (x >> 14)) & 0x0000CCCCu; x = x ^ t ^ (t << 14);
    t = (y ^ (y >> 14)) & 0x0000CCCCu; y = y ^ t ^ (t << 14);
    t = (x & 0xF0F0F0F0u) | ((y >> 4) & 0x0F0F0F0Fu);
    y = ((x << 4) & 0xF0F0F0F0u) | (y & 0x0F0F0F0Fu);
    x = t;
    out[0] = (uint8_t)(x >> 24); out[1] = (uint8_t)(x >> 16);
    out[2] = (uint8_t)(x >> 8);  out[3] = (uint8_t)x;
    out[4] = (uint8_t)(y >> 24); out[5] = (uint8_t)(y >> 16);
    out[6] = (uint8_t)(y >> 8);  out[7] = (uint8_t)y;
}

// Darle la vuelta a los bits de un byte. Solo hace falta con el espejo del eje
// largo, que invierte el orden DENTRO de la fila de salida y no solo el de las
// filas.
static inline uint8_t revertir(uint8_t b) {
    b = (uint8_t)(((b & 0xF0u) >> 4) | ((b & 0x0Fu) << 4));
    b = (uint8_t)(((b & 0xCCu) >> 2) | ((b & 0x33u) << 2));
    b = (uint8_t)(((b & 0xAAu) >> 1) | ((b & 0x55u) << 1));
    return b;
}

bool panel_transponer_con(const uint8_t *bits, bool invertir, int espejo_fuente,
                          int espejo_puerta, panel_emitir_fn emitir, void *ctx) {
    static uint8_t bloque[8][PANEL_FILA_BYTES];
    uint8_t fila[PANEL_FILA_BYTES];

    memset(fila, 0xFF, sizeof(fila));
    for (int g = 0; g < PANEL_PUERTA_PRIMERA; g++)
        if (!emitir(ctx, fila)) return false;

    const int bloques = PANEL_PUERTAS_VIS / 8;  // 60 bytes de ancho del lienzo
    for (int i = 0; i < bloques; i++) {
        int xb = espejo_puerta ? (bloques - 1 - i) : i;
        for (int y0 = 0; y0 < PANEL_FUENTES; y0 += 8) {
            uint8_t t[8];
            transponer8x8(bits + (size_t)y0 * PANEL_BYTES_POR_FILA + xb,
                          PANEL_BYTES_POR_FILA, t);
            int bi = espejo_fuente ? (PANEL_FILA_BYTES - 1 - y0 / 8) : y0 / 8;
            if (espejo_fuente)
                for (int j = 0; j < 8; j++) bloque[j][bi] = (uint8_t)~revertir(t[j]);
            else
                for (int j = 0; j < 8; j++) bloque[j][bi] = (uint8_t)~t[j];
        }
        for (int k = 0; k < 8; k++) {
            int j = espejo_puerta ? (7 - k) : k;
            if (invertir)
                for (int b = 0; b < PANEL_FILA_BYTES; b++)
                    bloque[j][b] = (uint8_t)~bloque[j][b];
            if (!emitir(ctx, bloque[j])) return false;
        }
    }

    memset(fila, 0xFF, sizeof(fila));
    for (int g = PANEL_PUERTA_PRIMERA + PANEL_PUERTAS_VIS; g < PANEL_PUERTAS_DIR; g++)
        if (!emitir(ctx, fila)) return false;

    return true;
}

bool panel_transponer(const uint8_t *bits, bool invertir,
                      panel_emitir_fn emitir, void *ctx) {
    return panel_transponer_con(bits, invertir, PANEL_ESPEJO_FUENTE,
                                PANEL_ESPEJO_PUERTA, emitir, ctx);
}

bool panel_transponer_lento(const uint8_t *bits, bool invertir,
                            panel_emitir_fn emitir, void *ctx) {
    return panel_transponer_lento_con(bits, invertir, PANEL_ESPEJO_FUENTE,
                                      PANEL_ESPEJO_PUERTA, emitir, ctx);
}
