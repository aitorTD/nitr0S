#include "patio.h"
#include "patio_dibujos.h"

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}
static int32_t abs32(int32_t x) { return x < 0 ? -x : x; }
static int32_t raiz(int32_t n) {
    int32_t r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}
// Seno por mil, con el ángulo en décimas de grado.
static int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t q = g * (1800 - g) / 100;  // Bhaskara: se va menos de dos milésimas
    const int32_t s = 4000 * q / (40500 - q);
    return menos ? -s : s;
}

// Los puntos de una estampa son de dos por dos. De la fila `a` a la `b`.
static void estampa(n0_lienzo_t *l, const n0_patio_estampa_t *e, int32_t x0, int32_t y0, int32_t a, int32_t b, uint8_t v) {
    const int32_t paso = (e->w + 7) / 8;
    for (int32_t y = a; y < b; y++)
        for (int32_t x = 0; x < e->w; x += 8)
            for (uint8_t q = e->bits[y * paso + x / 8], k = 0; q; q = (uint8_t)(q << 1), k++)
                if (q & 0x80)
                    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x0 + 2 * (x + k)), (int16_t)(y0 + 2 * (y - a)), 2, 2}, v);
}

// Lo que se mete el renglón `y`: un cuarto de círculo con el centro en la esquina.
static int16_t bocado(n0_rect_t r, int16_t y) {
    const int32_t m = r.w < r.h ? r.w : r.h, q = m >= 90 ? 14 : m >= 50 ? 10 : m >= 26 ? 7 : m >= 14 ? 4 : 2;
    const int32_t d = y < r.h - 1 - y ? y : r.h - 1 - y;
    return d >= q ? 0 : (int16_t)raiz(q * q - d * d);
}

void n0_patio_cartela(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    for (int16_t y = 0; y < r.h; y++) {
        const int16_t q = bocado(r, y);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), 1}, v);
    }
    if (r.w > 200 && r.h > 60) n0_patio_marco(l, (n0_rect_t){(int16_t)(r.x + 4), (int16_t)(r.y + 4), (int16_t)(r.w - 8), (int16_t)(r.h - 8)}, !v);
}

void n0_patio_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    for (int16_t y = 0; y < r.h; y++) {
        const int16_t q = bocado(r, y);
        // Hasta donde empieza el renglón de al lado, para que la curva no se quede a puntos.
        const int16_t otro = y == 0 || y == r.h - 1 ? 0 : bocado(r, (int16_t)(y < r.h / 2 ? y + 1 : y - 1));
        const int16_t n = (int16_t)(q > otro ? q - otro : 1);
        if (y == 0 || y == r.h - 1) {
            n0_hlinea(l, (int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), v);
            continue;
        }
        n0_hlinea(l, (int16_t)(r.x + q - n + 1), (int16_t)(r.y + y), n, v);
        n0_hlinea(l, (int16_t)(r.x + r.w - q - 1), (int16_t)(r.y + y), n, v);
    }
}

void n0_patio_invertir(n0_lienzo_t *l, n0_rect_t r) {
    for (int16_t y = 0; y < r.h; y++) {
        const int16_t q = bocado(r, y);
        n0_invertir(l, (n0_rect_t){(int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), 1});
    }
}

static bool en_estrella(int32_t x, int32_t y, int32_t r1000) {
    x = abs32(x);
    y = abs32(y);
    return x + y <= r1000 || (x > y ? x : y) <= r1000 * 707 / 1000;
}

void n0_patio_estrella(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t giro, uint8_t v) {
    const int32_t s = seno(giro), c = seno(giro + 900);
    for (int32_t y = -r; y <= r; y++)
        for (int32_t x = -r; x <= r; x++)
            if (en_estrella(x * c + y * s, y * c - x * s, r * 1000 + 400)) p(l, cx + x, cy + y, v);
}

void n0_patio_invertir_estrella(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r) {
    for (int32_t y = -r; y <= r; y++) {
        int32_t a = 0;
        while (a <= r && en_estrella(a * 1000, y * 1000, r * 1000 + 400)) a++;
        n0_invertir(l, (n0_rect_t){(int16_t)(cx - a + 1), (int16_t)(cy + y), (int16_t)(2 * a - 1), 1});
    }
}

void n0_patio_corona(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rm, int32_t rs, int32_t n, int32_t mil, bool a_cuadros, uint8_t v) {
    for (int32_t k = 0; k < n; k++) {
        const int32_t g = k * 3600 / n, sx = rm * seno(g), sy = -rm * seno(g + 900);
        const int32_t x = cx + (sx + (sx < 0 ? -500 : 500)) / 1000, y = cy + (sy + (sy < 0 ? -500 : 500)) / 1000;
        const int32_t lleva = mil * n - k * 1000;  // lo que lleva puesto esta pieza
        n0_patio_estrella(l, x, y, rs, g, v);
        if (lleva >= 1000) {
            if (a_cuadros)
                for (int32_t b = -rs; b <= rs; b++)
                    for (int32_t a = -rs; a <= rs; a++)
                        if (((x + a) ^ (y + b)) & 1 && en_estrella(a * 1000, b * 1000, (rs - 2) * 1000)) p(l, x + a, y + b, !v);
            if (rs >= 16) {  // en medio, otra pequeña
                n0_patio_estrella(l, x, y, rs * 2 / 5, g, !v);
                n0_patio_estrella(l, x, y, rs / 5, g, v);
            }
            continue;
        }
        n0_patio_estrella(l, x, y, rs - (rs >= 16 ? 3 : 2), g, !v);
        if (lleva > 0) n0_patio_estrella(l, x, y, (rs - 5) * lleva / 1000, g, v);
        else if (rs >= 16) n0_patio_estrella(l, x, y, 2, g, v);
    }
}

void n0_patio_azulejos(n0_lienzo_t *l, n0_rect_t r, int32_t paso, int32_t cx, int32_t cy, int32_t radio, uint8_t v) {
    const int32_t m = paso / 2;
    for (int32_t y = r.y; y < r.y + r.h; y++)
        for (int32_t x = r.x; x < r.x + r.w; x++) {
            if (radio && (x - cx) * (x - cx) + (y - cy) * (y - cy) > radio * radio) continue;
            const int32_t u = x - cx + 64 * paso + m, w = y - cy + 64 * paso + m;
            const int32_t a = (u % paso - m) * 1000, b = (w % paso - m) * 1000;
            const bool otra = ((u / paso) ^ (w / paso)) & 1;  // una sí y otra no, con el centro calado
            if (!en_estrella(a, b, (m - 1) * 1000)) {
                if (abs32(abs32(a / 1000) - m) + abs32(abs32(b / 1000) - m) <= m / 5) p(l, x, y, v);
                continue;
            }
            if (otra ? !en_estrella(a, b, (m - 3) * 1000) || en_estrella(a, b, m * 420) : !en_estrella(a, b, m * 420) || en_estrella(a, b, m * 200)) p(l, x, y, v);
        }
}

void n0_patio_rombo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint8_t v) {
    for (int32_t y = -ry; y <= ry; y++) {
        const int32_t a = ry ? rx * (ry - abs32(y)) / ry : rx;
        for (int32_t x = -a; x <= a; x++) p(l, cx + x, cy + y, v);
    }
}

void n0_patio_cenefa(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    n0_hlinea(l, x, y, w, v);
    n0_hlinea(l, x, (int16_t)(y + 6), w, v);
    const int32_t n = (w - 4) / 10, sobra = w - n * 10;
    for (int32_t k = 0; k < n; k++) {
        const int32_t cx = x + sobra / 2 + 5 + k * 10;
        n0_patio_rombo(l, cx, y + 3, 2, 2, v);
        if (k) p(l, cx - 5, y + 3, v);
    }
}

void n0_patio_hilo(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    n0_hlinea(l, (int16_t)(x + 7), y, (int16_t)(w - 14), v);
    n0_patio_rombo(l, x + 2, y, 2, 2, v);
    n0_patio_rombo(l, x + w - 3, y, 2, 2, v);
}

void n0_patio_barra(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v) {
    const int32_t a = r.h < 9 ? 4 : r.h > 14 ? 7 : r.h / 2, n = (r.w + 1) / (2 * a + 1), cy = r.y + r.h / 2;
    if (n < 1) return;
    for (int32_t k = 0; k < n; k++) {
        const int32_t cx = r.x + a + (n > 1 ? k * (r.w - 2 * a - 1) / (n - 1) : 0);
        if (k * 1000 < mil * n) n0_patio_rombo(l, cx, cy, a, a, v);
        else {
            n0_patio_rombo(l, cx, cy, a, a, v);
            n0_patio_rombo(l, cx, cy, a - 1, a - 1, !v);
        }
    }
}

static void luna(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    for (int32_t y = -r; y <= r; y++)
        for (int32_t x = -r; x <= r; x++) {
            const int32_t a = x - r / 2, b = y + r / 4;
            if (x * x + y * y <= r * r && a * a + b * b > r * r * 4 / 5) p(l, cx + x, cy + y, v);
        }
}

void n0_patio_cabecera(n0_lienzo_t *l, int16_t alto) {
    static const uint16_t E[9][2] = {{214, 22}, {300, 16}, {276, 62}, {228, 84}, {332, 40}, {166, 30}, {206, 58}, {262, 14}, {288, 96}};
    n0_invertir(l, (n0_rect_t){0, 0, l->ancho, alto});
    luna(l, 246, 42, 14, N0_PAPEL);
    for (int k = 0; k < 9; k++) n0_rect_lleno(l, (n0_rect_t){(int16_t)E[k][0], (int16_t)E[k][1], 2, 2}, N0_PAPEL);
}

// Cuánto cuelga el yeso en la columna `x`: arcos de cuarenta puntos, por escalones de mocárabe.
static int32_t cuelga(int32_t x) {
    const int32_t d = abs32((x % 40 + 40) % 40 - 20);  // 0 en la clave, 20 donde se juntan dos
    return d > 18 ? 28 : d > 17 ? 21 : d > 15 ? 14 : d > 12 ? 9 : d > 8 ? 5 : d > 4 ? 2 : 0;
}

void n0_patio_toques(n0_lienzo_t *l, int16_t y0, int16_t y1) {
    for (int16_t x = 0; x < l->ancho; x++) {
        const int32_t a = cuelga(x), b = cuelga(x + 1), alto = a > b ? a - b : b - a;
        n0_rect_lleno(l, (n0_rect_t){x, y0, 1, (int16_t)(8 + a)}, N0_TINTA);
        // Un hilo que va siguiendo los arcos, por debajo.
        n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(y0 + 12 + (a < b ? a : b)), 1, (int16_t)(alto + 1)}, N0_TINTA);
    }
    for (int16_t x = 20; x < l->ancho; x = (int16_t)(x + 40)) n0_patio_rombo(l, x, y0 + 3, 2, 2, N0_PAPEL);
    // Si queda sitio, faroles: cada uno de su cadena, y el de en medio el más largo.
    const int32_t libre = y1 - y0 - 6 - 2 * E_farol.h - 22;
    if (libre < 30) return;
    static const uint8_t LARGO[5] = {38, 66, 100, 54, 26};
    for (int32_t k = 0; k < 5; k++) {
        const int32_t x = 80 * (k + 1), y = y0 + 22 + (libre < 230 ? libre : 230) * LARGO[k] / 100;
        for (int32_t q = y0 + 12; q < y; q += 4) n0_rect_lleno(l, (n0_rect_t){(int16_t)x, (int16_t)q, 1, 3}, N0_TINTA);
        n0_patio_farol(l, (int16_t)x, (int16_t)y, N0_TINTA);
    }
}

void n0_patio_noche(n0_lienzo_t *l) {
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);
    estampa(l, &E_noche, (l->ancho - 2 * E_noche.w) / 2, 0, 0, E_noche.h, N0_PAPEL);
}

void n0_patio_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v) {
    if (semilla % 2) {  // medio rosetón, asomando por el pie
        n0_lienzo_t m = *l;
        m.alto = suelo;
        n0_patio_corona(&m, l->ancho / 2, suelo, 118, 16, 24, 0, false, v);
        n0_patio_corona(&m, l->ancho / 2, suelo, 78, 14, 16, 1000, false, v);
        n0_patio_estrella(&m, l->ancho / 2, suelo, 48, 0, v);
        n0_patio_estrella(&m, l->ancho / 2, suelo, 44, 0, !v);
        n0_patio_estrella(&m, l->ancho / 2, suelo, 26, 0, v);
        return;
    }
    estampa(l, &E_fuente, (l->ancho - 2 * E_fuente.w) / 2, suelo - 6 - 2 * E_fuente.h, 0, E_fuente.h, v);
    n0_patio_cenefa(l, 0, (int16_t)(suelo - 12), l->ancho, v);
}

void n0_patio_farol(n0_lienzo_t *l, int16_t cx, int16_t y, uint8_t v) { estampa(l, &E_farol, cx - E_farol.w, y, 0, E_farol.h, v); }
// El mismo, al doble: para verlo solo.
void n0_patio_farol_cerca(n0_lienzo_t *l, int16_t cx, int16_t y, uint8_t v) {
    for (int32_t j = 0; j < E_farol.h; j++)
        for (int32_t i = 0; i < E_farol.w; i++)
            if (E_farol.bits[j * ((E_farol.w + 7) / 8) + i / 8] >> (7 - i % 8) & 1)
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - 2 * E_farol.w + 4 * i), (int16_t)(y + 4 * j), 4, 4}, v);
}
