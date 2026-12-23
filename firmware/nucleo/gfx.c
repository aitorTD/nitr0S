#include "gfx.h"

#include <string.h>

void n0_lienzo_init(n0_lienzo_t *l, uint8_t *bits, int16_t ancho, int16_t alto) {
    l->bits = bits;
    l->ancho = ancho;
    l->alto = alto;
    l->paso = (int16_t)((ancho + 7) / 8);
    l->hay_recorte = false;
    l->recorte = (n0_rect_t){0, 0, ancho, alto};
    n0_limpiar(l);
}

void n0_limpiar(n0_lienzo_t *l) {
    memset(l->bits, 0, (size_t)l->paso * (size_t)l->alto);
}

void n0_recorte(n0_lienzo_t *l, n0_rect_t r) {
    l->recorte = r;
    l->hay_recorte = true;
}

void n0_sin_recorte(n0_lienzo_t *l) {
    l->hay_recorte = false;
}

static bool dentro(const n0_lienzo_t *l, int16_t x, int16_t y) {
    if (x < 0 || y < 0 || x >= l->ancho || y >= l->alto) return false;
    if (l->hay_recorte) {
        if (x < l->recorte.x || y < l->recorte.y) return false;
        if (x >= l->recorte.x + l->recorte.w || y >= l->recorte.y + l->recorte.h) return false;
    }
    return true;
}

void n0_punto(n0_lienzo_t *l, int16_t x, int16_t y, uint8_t v) {
    if (!dentro(l, x, y)) return;
    uint8_t *b = &l->bits[(size_t)y * l->paso + (size_t)(x >> 3)];
    uint8_t m = (uint8_t)(0x80u >> (x & 7));
    if (v) {
        *b |= m;
    } else {
        *b &= (uint8_t)~m;
    }
}

uint8_t n0_leer(const n0_lienzo_t *l, int16_t x, int16_t y) {
    if (x < 0 || y < 0 || x >= l->ancho || y >= l->alto) return 0;
    return (uint8_t)((l->bits[(size_t)y * l->paso + (size_t)(x >> 3)] >> (7 - (x & 7))) & 1u);
}

// Recorta contra el lienzo y contra el recorte activo, DE UNA VEZ para todo el
// rectángulo. Devuelve false si no queda nada. x1 e y1 no entran.
static bool acotar(const n0_lienzo_t *l, n0_rect_t r, int32_t *x0, int32_t *y0, int32_t *x1,
                   int32_t *y1) {
    *x0 = r.x < 0 ? 0 : r.x;
    *y0 = r.y < 0 ? 0 : r.y;
    *x1 = (int32_t)r.x + r.w;
    *y1 = (int32_t)r.y + r.h;
    if (*x1 > l->ancho) *x1 = l->ancho;
    if (*y1 > l->alto) *y1 = l->alto;
    if (l->hay_recorte) {
        int32_t rx1 = (int32_t)l->recorte.x + l->recorte.w;
        int32_t ry1 = (int32_t)l->recorte.y + l->recorte.h;
        if (*x0 < l->recorte.x) *x0 = l->recorte.x;
        if (*y0 < l->recorte.y) *y0 = l->recorte.y;
        if (*x1 > rx1) *x1 = rx1;
        if (*y1 > ry1) *y1 = ry1;
    }
    return *x0 < *x1 && *y0 < *y1;
}

typedef enum { TRAMO_PAPEL, TRAMO_TINTA, TRAMO_INVERTIR } tramo_t;

static inline void byte_con(uint8_t *b, uint8_t m, tramo_t que) {
    if (que == TRAMO_TINTA) *b |= m;
    else if (que == TRAMO_PAPEL) *b &= (uint8_t)~m;
    else *b ^= m;
}

// LOS RELLENOS VAN POR BYTES Y NO PUNTO A PUNTO, y no es un adorno.
//
// Medido el 22-12-2026: nueve de cada diez instrucciones de pintar una pantalla
// se iban en llamar a n0_punto() desde aquí, y cada llamada volvía a comprobar
// el recorte. En el ordenador no se nota. En el aparato, con el lienzo en la
// PSRAM, eran más de cien milisegundos por pulsación ANTES de que el cristal
// empezara a moverse. Un rectángulo tiene un recorte, no uno por píxel.
static void tramos(n0_lienzo_t *l, n0_rect_t r, tramo_t que) {
    int32_t x0, y0, x1, y1;
    if (!acotar(l, r, &x0, &y0, &x1, &y1)) return;
    int32_t b0 = x0 >> 3, b1 = (x1 - 1) >> 3;
    uint8_t m0 = (uint8_t)(0xFFu >> (x0 & 7));
    uint8_t m1 = (uint8_t)(0xFFu << (7 - ((x1 - 1) & 7)));
    for (int32_t y = y0; y < y1; y++) {
        uint8_t *f = &l->bits[(size_t)y * (size_t)l->paso];
        if (b0 == b1) {
            byte_con(&f[b0], (uint8_t)(m0 & m1), que);
            continue;
        }
        byte_con(&f[b0], m0, que);
        if (que == TRAMO_INVERTIR)
            for (int32_t b = b0 + 1; b < b1; b++) f[b] = (uint8_t)~f[b];
        else if (b1 > b0 + 1)
            memset(&f[b0 + 1], que == TRAMO_TINTA ? 0xFF : 0x00, (size_t)(b1 - b0 - 1));
        byte_con(&f[b1], m1, que);
    }
}

void n0_rect_lleno(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    tramos(l, r, v ? TRAMO_TINTA : TRAMO_PAPEL);
}

void n0_hlinea(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    tramos(l, (n0_rect_t){x, y, w, 1}, v ? TRAMO_TINTA : TRAMO_PAPEL);
}

void n0_vlinea(n0_lienzo_t *l, int16_t x, int16_t y, int16_t h, uint8_t v) {
    for (int16_t i = 0; i < h; i++) n0_punto(l, x, (int16_t)(y + i), v);
}

void n0_rect_borde(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    n0_hlinea(l, r.x, r.y, r.w, v);
    n0_hlinea(l, r.x, (int16_t)(r.y + r.h - 1), r.w, v);
    n0_vlinea(l, r.x, r.y, r.h, v);
    n0_vlinea(l, (int16_t)(r.x + r.w - 1), r.y, r.h, v);
}

void n0_linea(n0_lienzo_t *l, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t v) {
    int16_t dx = (int16_t)(x1 > x0 ? x1 - x0 : x0 - x1);
    int16_t dy = (int16_t)(y1 > y0 ? y1 - y0 : y0 - y1);
    int16_t sx = (int16_t)(x0 < x1 ? 1 : -1);
    int16_t sy = (int16_t)(y0 < y1 ? 1 : -1);
    int32_t err = (int32_t)dx - dy;
    for (;;) {
        n0_punto(l, x0, y0, v);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 = (int16_t)(x0 + sx); }
        if (e2 < dx) { err += dx; y0 = (int16_t)(y0 + sy); }
    }
}

void n0_invertir(n0_lienzo_t *l, n0_rect_t r) { tramos(l, r, TRAMO_INVERTIR); }

int16_t n0_quita_esquina(n0_rect_t r, int16_t radio, int16_t y) {
    const int32_t dy = y < radio ? radio - 1 - y : y >= r.h - radio ? y - (r.h - radio) : -1;
    int16_t q = 0;
    if (dy >= 0)
        while (q < radio && (radio - q) * (radio - q) + dy * dy > radio * radio) q++;
    return q;
}

void n0_rect_redondo(n0_lienzo_t *l, n0_rect_t r, int16_t radio, uint8_t v) {
    if (radio > r.h / 2) radio = (int16_t)(r.h / 2);
    if (radio > r.w / 2) radio = (int16_t)(r.w / 2);
    for (int16_t y = 0; y < r.h; y++) {
        const int16_t q = n0_quita_esquina(r, radio, y);
        n0_hlinea(l, (int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), v);
    }
}
