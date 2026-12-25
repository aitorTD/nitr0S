// trazo — con qué se dibujan las animaciones: la de los recordatorios (aviso.c) y la del final del
// Pomodoro (final.c). Todo admite salirse del lienzo, que en una animación es lo normal.
#ifndef NITR0S_TRAZO_H
#define NITR0S_TRAZO_H

#include "render.h"
#include "surcos.h"

enum { W = 480, H = 800, CX = W / 2, CY = H / 2 };
#define BLANCO N0_PAPEL
#define NEGRO N0_TINTA
// Una copia por fichero y sin repetirla en cada llamada: en el aparato son decenas de KB.
#define TRAZO static __attribute__((noinline, unused))

TRAZO int32_t abs32(int32_t x) { return x < 0 ? -x : x; }

// Seno por mil, con el ángulo en décimas de grado.
TRAZO int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t s = 4000 * (g * (1800 - g) / 100) / (40500 - g * (1800 - g) / 100);
    return menos ? -s : s;
}
TRAZO int32_t coseno(int32_t g) { return seno(g + 900); }

TRAZO uint32_t dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

TRAZO void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}
// Un rectángulo que puede salirse: se queda en lo que haya de lienzo.
TRAZO void caja(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t v) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > l->ancho) w = l->ancho - x;
    if (y + h > l->alto) h = l->alto - y;
    if (w > 0 && h > 0) n0_rect_lleno(l, (n0_rect_t){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h}, v);
}
TRAZO void todo(n0_lienzo_t *l, uint8_t v) { caja(l, 0, 0, l->ancho, l->alto, v); }
TRAZO void del_reves(n0_lienzo_t *l) { n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto}); }
TRAZO void disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) { n0_surcos_llena(l, cx, cy, r, v); }
TRAZO void aro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, uint8_t v) {
    for (int32_t y = cy - r1 < 0 ? 0 : cy - r1; y <= cy + r1 && y < l->alto; y++)
        for (int32_t x = cx - r1 < 0 ? 0 : cx - r1; x <= cx + r1 && x < l->ancho; x++) {
            const int32_t d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d <= r1 * r1 + r1 && d > r0 * r0 + r0) p(l, x, y, v);
        }
}
// Un rectángulo con las cuatro esquinas mordidas, como los del tema nitr0S.
TRAZO void mordida(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, int32_t q, uint8_t v) {
    caja(l, x + q, y, w - 2 * q, h, v);
    caja(l, x, y + q, w, h - 2 * q, v);
}
// Un marco de `g` puntos, por dentro.
TRAZO void marco(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, int32_t g, uint8_t v) {
    caja(l, x, y, w, g, v);
    caja(l, x, y + h - g, w, g, v);
    caja(l, x, y, g, h, v);
    caja(l, x + w - g, y, g, h, v);
}

TRAZO void centrado(n0_lienzo_t *l, const n0_fuente_t *f, int32_t cx, int32_t base, const char *s, uint8_t v) {
    n0_texto_pintar(l, f, (int16_t)(cx - n0_texto_ancho(f, s) / 2), (int16_t)base, s, v);
}
// La línea base para que las mayúsculas queden centradas en `cy`.
TRAZO int32_t base_en(const n0_fuente_t *f, int32_t cy) { return cy + n0_texto_subida(f, "X") / 2; }

// --- Polígonos y rótulos ----------------------------------------------------------------------

typedef struct { int32_t x, y; } xy_t;
TRAZO xy_t polar(int32_t cx, int32_t cy, int32_t r, int32_t g) { return (xy_t){cx + r * seno(g) / 1000, cy - r * coseno(g) / 1000}; }
// (x, y) girado sobre (cx, cy).
TRAZO xy_t girado(int32_t cx, int32_t cy, int32_t x, int32_t y, int32_t g) {
    return (xy_t){cx + (x * coseno(g) - y * seno(g)) / 1000, cy + (x * seno(g) + y * coseno(g)) / 1000};
}
// Lleno, a celdas de `c` puntos: con más de uno sale a píxel gordo.
TRAZO void poligono(n0_lienzo_t *l, const xy_t *q, int n, int32_t c, uint8_t v) {
    int32_t y0 = l->alto, y1 = 0, corta[24];
    for (int i = 0; i < n; i++) {
        if (q[i].y < y0) y0 = q[i].y;
        if (q[i].y > y1) y1 = q[i].y;
    }
    if (y0 < 0) y0 = 0;
    if (y1 >= l->alto) y1 = l->alto - 1;
    for (int32_t y = y0 / c * c; y <= y1; y += c) {
        const int32_t m = 2 * y + c;  // la mitad de la celda, al doble: así no cae en un vértice
        int van = 0;
        for (int i = 0; i < n && van < 24; i++) {
            const xy_t a = q[i], b = q[(i + 1) % n];
            if ((2 * a.y < m) == (2 * b.y < m)) continue;
            const int32_t x = a.x + (m - 2 * a.y) * (b.x - a.x) / (2 * (b.y - a.y));
            int k = van++;
            for (; k > 0 && corta[k - 1] > x; k--) corta[k] = corta[k - 1];
            corta[k] = x;
        }
        for (int k = 0; k + 1 < van; k += 2) {
            int32_t x0 = corta[k], x1 = corta[k + 1];
            if (c > 1) {
                x0 = (x0 + 64 * c + c / 2) / c * c - 64 * c;
                x1 = (x1 + 64 * c + c / 2) / c * c - 64 * c;
            }
            caja(l, x0, y, x1 - x0, c, v);
        }
    }
}

// Un renglón estirado hasta `ancho` puntos, con la línea base en `base`. Con `c` a uno los bordes se
// redondean; con más, sale a celdas de ese tamaño. Devuelve lo que levantan sus mayúsculas.
TRAZO int32_t letrero(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, int32_t cx, int32_t base, int32_t ancho, int32_t c, uint8_t v) {
    enum { AN = 480, AL = 72 };
    static uint8_t bits[AN / 8 * AL];
    n0_lienzo_t m;
    const int32_t w = n0_texto_ancho(f, s), pie = f->ascenso + 2;
    if (w <= 0 || w > AN - 8) return 0;
    if (!l) return n0_texto_subida(f, "F") * ancho / w;
    n0_lienzo_init(&m, bits, AN, AL);
    n0_limpiar(&m);
    n0_texto_pintar(&m, f, 2, (int16_t)pie, s, NEGRO);
    const int32_t alto = AL * ancho / w;
    for (int32_t y = 0; y < alto; y += c)
        for (int32_t x = -4; x < ancho + 4; x += c) {
            // En 1/256 de punto de la letra. Cada punto se mezcla con sus ocho vecinos: así las curvas,
            // al crecer, no se quedan en escalera.
            const int32_t u = (2 * x + c) * 128 * w / ancho + 2 * 256, t = (2 * y + c) * 128 * w / ancho;
            if (u < 256 || t < 256) continue;
            const int32_t i = u >> 8, j = t >> 8, a = u & 255, b = t & 255;
            if (i + 1 >= AN || j + 1 >= AL) continue;
            const int32_t pa[3] = {(256 - a) * (256 - a) / 2, 65536 - (256 - a) * (256 - a) / 2 - a * a / 2, a * a / 2};
            const int32_t pb[3] = {(256 - b) * (256 - b) / 2, 65536 - (256 - b) * (256 - b) / 2 - b * b / 2, b * b / 2};
            int32_t q = 0;
            for (int32_t n = 0; n < 9; n++)
                if (n0_leer(&m, (int16_t)(i + n % 3 - 1), (int16_t)(j + n / 3 - 1)) == NEGRO) q += (pa[n % 3] >> 8) * (pb[n / 3] >> 8);
            if (q >= 32000) caja(l, cx - ancho / 2 + x, base - pie * ancho / w + y, c, c, v);
        }
    return n0_texto_subida(f, "F") * ancho / w;
}

// --- Windows 95 -------------------------------------------------------------------------------

TRAZO void ventana_95(n0_lienzo_t *l, const n0_fuente_t *f, const char *que, int32_t x, int32_t y, int32_t w, int32_t h) {
    caja(l, x, y, w, h, NEGRO);
    caja(l, x + 1, y + 1, w - 3, h - 3, BLANCO);
    caja(l, x + 5, y + 5, w - 11, 32, NEGRO);
    if (w > 200) n0_texto_pintar(l, f, (int16_t)(x + 14), (int16_t)base_en(f, y + 21), que, BLANCO);
    caja(l, x + w - 34, y + 10, 22, 22, BLANCO);
    for (int32_t k = 0; k < 10; k++) {
        caja(l, x + w - 29 + k, y + 16 + k, 3, 1, NEGRO);
        caja(l, x + w - 20 - k, y + 16 + k, 3, 1, NEGRO);
    }
}
TRAZO void escritorio(n0_lienzo_t *l) {
    todo(l, BLANCO);
    for (int32_t y = 0; y < H; y += 2)
        for (int32_t x = y & 2 ? 2 : 0; x < W; x += 4) p(l, x, y, NEGRO);
}

#endif
