#include "menhir.h"
#include "menhir_dibujos.h"

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}
static int32_t abs32(int32_t x) { return x < 0 ? -x : x; }
static uint32_t dado(uint32_t x) {
    x = x * 2654435761u + 12345u;
    x ^= x >> 13;
    x *= 1274126177u;
    return x ^ (x >> 16);
}
// Seno por mil, con el ángulo en décimas de grado.
static int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t q = g * (1800 - g) / 100;
    const int32_t s = 4000 * q / (40500 - q);
    return menos ? -s : s;
}

// Los puntos de una estampa son de dos por dos. De la fila `a` a la última.
static void estampa(n0_lienzo_t *l, const n0_menhir_estampa_t *e, int32_t y0, int32_t a, uint8_t v) {
    const int32_t paso = (e->w + 7) / 8, x0 = (l->ancho - 2 * e->w) / 2;
    for (int32_t y = a; y < e->h; y++)
        for (int32_t x = 0; x < e->w; x += 8)
            for (uint8_t q = e->bits[y * paso + x / 8], k = 0; q; q = (uint8_t)(q << 1), k++)
                if (q & 0x80)
                    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x0 + 2 * (x + k)), (int16_t)(y0 + 2 * (y - a)), 2, 2}, v);
}

// Lo que le falta al renglón `y` de una losa por cada lado. Cada esquina, con su corte.
static void falta(n0_rect_t r, int32_t y, int32_t *a, int32_t *b) {
    const int32_t m = r.w < r.h ? r.w : r.h, q = m >= 90 ? 16 : m >= 50 ? 12 : m >= 26 ? 8 : m >= 14 ? 5 : 2;
    const int32_t abajo = r.h - 1 - y;
    const int32_t c[4][2] = {{q, q * 6 / 10}, {q * 6 / 10, q}, {q * 5 / 10, q * 8 / 10}, {q, q * 5 / 10}};  // ancho y alto
    *a = *b = 0;
    if (y < c[0][1]) *a = c[0][0] * (c[0][1] - y) / c[0][1];
    else if (abajo < c[2][1]) *a = c[2][0] * (c[2][1] - abajo) / c[2][1];
    if (y < c[1][1]) *b = c[1][0] * (c[1][1] - y) / c[1][1];
    else if (abajo < c[3][1]) *b = c[3][0] * (c[3][1] - abajo) / c[3][1];
}

void n0_menhir_losa(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    for (int16_t y = 0; y < r.h; y++) {
        int32_t a, b;
        falta(r, y, &a, &b);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(r.w - a - b), 1}, v);
    }
}

void n0_menhir_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    const int16_t g = r.h >= 26 ? 2 : 1;
    for (int16_t y = 0; y < r.h; y++) {
        int32_t a, b, a1, b1, a2, b2;
        falta(r, y, &a, &b);
        if (y < g || y >= r.h - g) {
            n0_hlinea(l, (int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(r.w - a - b), v);
            continue;
        }
        // Hasta donde empieza el renglón de al lado, que en el corte va por delante.
        falta(r, y - 1, &a1, &b1);
        falta(r, y + 1, &a2, &b2);
        if (a2 > a1) a1 = a2;
        if (b2 > b1) b1 = b2;
        const int32_t na = a1 > a ? a1 - a + g - 1 : g, nb = b1 > b ? b1 - b + g - 1 : g;
        n0_hlinea(l, (int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)na, v);
        n0_hlinea(l, (int16_t)(r.x + r.w - b - nb), (int16_t)(r.y + y), (int16_t)nb, v);
    }
}

void n0_menhir_invertir(n0_lienzo_t *l, n0_rect_t r) {
    for (int16_t y = 0; y < r.h; y++) {
        int32_t a, b;
        falta(r, y, &a, &b);
        n0_invertir(l, (n0_rect_t){(int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(r.w - a - b), 1});
    }
}

// Dentro de un polígono convexo, con los vértices en milésimas y en el sentido del reloj.
static bool dentro(const int16_t (*v)[2], int n, int32_t x, int32_t y) {
    for (int k = 0; k < n; k++) {
        const int16_t *a = v[k], *b = v[(k + 1) % n];
        if (((int32_t)b[0] - a[0]) * (y - a[1]) - ((int32_t)b[1] - a[1]) * (x - a[0]) < 0) return false;
    }
    return true;
}

static const int16_t CANTO[8][2] = {{-330, -960}, {380, -900}, {900, -430}, {980, 260}, {520, 850}, {-240, 980}, {-880, 560}, {-960, -300}};
void n0_menhir_canto(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    for (int32_t y = -r; y <= r; y++)
        for (int32_t x = -r; x <= r; x++)
            if (dentro(CANTO, 8, x * 1000 / r, y * 1000 / r)) p(l, cx + x, cy + y, v);
}
void n0_menhir_invertir_canto(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r) {
    for (int32_t y = -r; y <= r; y++) {
        int32_t a = -r, b = r;
        while (a <= r && !dentro(CANTO, 8, a * 1000 / r, y * 1000 / r)) a++;
        while (b >= a && !dentro(CANTO, 8, b * 1000 / r, y * 1000 / r)) b--;
        if (b >= a) n0_invertir(l, (n0_rect_t){(int16_t)(cx + a), (int16_t)(cy + y), (int16_t)(b - a + 1), 1});
    }
}

static const int16_t PIEDRA[7][2] = {{60, 130}, {420, 0}, {820, 50}, {980, 300}, {1000, 1000}, {0, 1000}, {0, 480}};
void n0_menhir_piedra(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t v) {
    for (int32_t j = 0; j < h; j++)
        for (int32_t i = 0; i < w; i++)
            if (dentro(PIEDRA, 7, (2 * i + 1) * 500 / w, (2 * j + 1) * 500 / h)) p(l, x + i, y + j, v);
}

void n0_menhir_cazoleta(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t paso, int32_t grueso, uint8_t v) {
    n0_menhir_canto(l, cx, cy, grueso + 1, v);
    for (int32_t a = paso; a <= r; a += paso) {
        const int32_t f = a * a, d = (a - grueso) * (a - grueso);
        for (int32_t y = -a; y <= a; y++)
            for (int32_t x = -a; x <= a; x++) {
                const int32_t q = x * x + y * y;
                if (q > f || q <= d) continue;
                if (y > 0 && abs32(x - y / 5) < paso * 6 / 10) continue;  // por aquí baja el canalillo
                p(l, cx + x, cy + y, v);
            }
    }
    for (int32_t y = 0; y <= r + paso; y++) n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx + y / 5 - grueso / 2), (int16_t)(cy + y), (int16_t)grueso, 1}, v);
}

void n0_menhir_picado(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    for (int32_t i = 0; i < w - 2;) {
        const uint32_t d = dado((uint32_t)(x + i) * 31u + (uint32_t)y);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + i), (int16_t)(y - (int32_t)(d >> 4 & 1)), (int16_t)(2 + (d >> 6 & 1)), (int16_t)(1 + (d >> 8 & 1))}, v);
        i += 5 + (int32_t)(d % 3);
    }
}

void n0_menhir_surco(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    n0_rect_lleno(l, (n0_rect_t){x, y, w, 2}, v);
    for (int32_t i = 0; i < w;) {  // y el canto, a trozos
        const uint32_t d = dado((uint32_t)(x + i) + 77u);
        const int32_t n = 4 + (int32_t)(d % 13);
        const int16_t g = (int16_t)(i + n > w ? w - i : n);
        if (d >> 5 & 1) n0_hlinea(l, (int16_t)(x + i), (int16_t)(y - 1), g, v);
        if (d >> 6 & 1) n0_hlinea(l, (int16_t)(x + i), (int16_t)(y + 2), g, v);
        i += n;
    }
}

void n0_menhir_muescas(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v) {
    const int32_t paso = r.h > 20 ? 9 : r.h > 10 ? 8 : 6, g = paso > 6 ? 4 : 3, grupo = 5 * paso + paso / 2 + 1;
    const int32_t n = (r.w + paso / 2 + 1) / grupo * 5;
    if (n < 5) return;
    const int32_t sobra = r.w - (n / 5 * grupo - paso / 2 - 1 - (paso - g));
    for (int32_t k = 0; k < n; k++) {
        const int32_t x = r.x + k * paso + k / 5 * (paso / 2 + 1) + sobra * (k / 5) / (n / 5 > 1 ? n / 5 - 1 : 1);
        if (k * 1000 < mil * n) n0_menhir_piedra(l, x, r.y, g, r.h, v);
        else n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 1), (int16_t)(r.y + r.h - (r.h > 10 ? 5 : 3)), 2, (int16_t)(r.h > 10 ? 4 : 2)}, v);
    }
}

// Lo mismo que una piedra, pero tumbada hacia fuera: el largo va por el radio.
static const int16_t LOSA[3][6][2] = {
    {{-420, -900}, {300, -1000}, {460, -300}, {380, 940}, {-300, 1000}, {-480, 200}},
    {{-300, -1000}, {420, -860}, {380, 200}, {480, 900}, {-380, 980}, {-440, -100}},
    {{-440, -820}, {200, -1000}, {440, -640}, {320, 1000}, {-420, 880}, {-380, 0}}};
void n0_menhir_corro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t rm, int32_t largo, int32_t n, int32_t mil, bool a_cuadros, uint8_t v) {
    for (int32_t k = 0; k < n; k++) {
        const int32_t g = k * 3600 / n + 1800 / n, s = seno(g), c = seno(g + 900), h = largo / 2;
        const int32_t x0 = cx + rm * s / 1000, y0 = cy - rm * c / 1000;
        const int16_t(*f)[2] = LOSA[dado((uint32_t)k + 3) % 3];
        // Lo que mide de lado sale de lo que hay entre una y otra.
        const int32_t ancho = 6283 * (rm - h) / n * 78 / 100000;
        const int32_t lleva = mil * n - k * 1000, e = h > ancho ? h : ancho;
        for (int32_t y = -e - 2; y <= e + 2; y++)
            for (int32_t x = -e - 2; x <= e + 2; x++) {
                const int32_t u = (x * c + y * s) / ancho, w = (y * c - x * s) / h;  // girada con el corro
                if (!dentro(f, 6, u, w)) continue;
                if (lleva >= 1000) {
                    const bool canto = !dentro(f, 6, u * ancho / (ancho - 4), w * h / (h - 2));
                    if (!a_cuadros || canto || ((x0 + x) ^ (y0 + y)) & 1) p(l, x0 + x, y0 + y, v);
                    continue;
                }
                // La que se está gastando se vacía desde dentro; de las que ya han pasado queda el hueco.
                const bool hueco = dentro(f, 6, u * ancho / (ancho - 4), w * h / (h - 2));
                if (!hueco || (lleva > 0 && w > 1000 - 2 * lleva)) p(l, x0 + x, y0 + y, v);
            }
    }
}

void n0_menhir_luna(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, uint8_t v) {
    const int32_t x = cx + r * seno(mil * 36 / 10) / 1000, y = cy - r * seno(mil * 36 / 10 + 900) / 1000;
    for (int32_t b = -13; b <= 13; b++)
        for (int32_t a = -13; a <= 13; a++) {
            const int32_t d = a * a + b * b;
            if (d <= 170) p(l, x + a, y + b, d <= 92 ? v : !v);
        }
}

void n0_menhir_cabecera(n0_lienzo_t *l, int16_t alto) {
    static const uint16_t E[14][2] = {{186, 18}, {214, 40}, {250, 14}, {278, 34}, {150, 38}, {232, 72}, {330, 20}, {256, 94}, {306, 46}, {240, 128}, {344, 52}, {222, 108}, {170, 56}, {262, 60}};
    n0_invertir(l, (n0_rect_t){0, 0, l->ancho, alto});
    for (int k = 0; k < 14; k++) {
        const int16_t x = (int16_t)E[k][0], y = (int16_t)E[k][1];
        if (y < alto - 4) n0_rect_lleno(l, (n0_rect_t){x, y, 2, 2}, N0_PAPEL);
    }
}

void n0_menhir_inicio(n0_lienzo_t *l, int16_t y0, int16_t y1) {
    // Con poco sitio la luna no se corta: hay otra más baja, y la loma sola.
    const int32_t filas = (y1 - y0) / 2;
    const n0_menhir_estampa_t *e = filas >= 140 ? &E_inicio : filas >= 64 ? &E_bajo : &E_loma;
    const int32_t caben = filas < e->h ? filas : e->h;
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, (int16_t)(y1 - y0)}, N0_TINTA);
    estampa(l, e, y1 - 2 * caben, e->h - caben, N0_PAPEL);
}

void n0_menhir_noche(n0_lienzo_t *l) {
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);
    estampa(l, &E_apagado, 0, 0, N0_PAPEL);
}

void n0_menhir_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v) {
    if (semilla % 2) {  // una roca grabada que asoma por la esquina
        n0_recorte(l, (n0_rect_t){0, 0, l->ancho, suelo});
        n0_menhir_cazoleta(l, 374, suelo - 58, 56, 11, 4, v);
        n0_menhir_cazoleta(l, 282, suelo - 34, 30, 10, 3, v);
        n0_menhir_cazoleta(l, 446, suelo - 118, 20, 10, 3, v);
        n0_menhir_canto(l, 306, suelo - 92, 5, v);
        n0_menhir_canto(l, 236, suelo - 60, 4, v);
        n0_menhir_canto(l, 430, suelo - 20, 5, v);
        n0_sin_recorte(l);
        return;
    }
    estampa(l, &E_pie, suelo - 2 * E_pie.h, 0, v);
}
