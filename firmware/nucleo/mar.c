#include "mar.h"
#include "cielo.h"
#include "mar_dibujos.h"

static int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const int32_t s = g <= 1800 ? g : g - 1800;
    const int64_t p = (int64_t)s * (1800 - s);
    const int32_t v = (int32_t)(4000 * p / (4050000 - p));
    return g <= 1800 ? v : -v;
}

static uint32_t dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}

static void aro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    for (int32_t y = -r; y <= r; y++)
        for (int32_t x = -r; x <= r; x++) {
            const int32_t d = x * x + y * y;
            if (d <= r * r + r / 2 && d > (r - 1) * (r - 1)) p(l, cx + x, cy + y, v);
        }
}

// Dos ondas que no casan: así no se ve dónde se repite. `alta` son centésimas de punto.
static int32_t mece(int32_t x, int32_t alta) {
    const int32_t s = (seno(x * 24) * 2 + seno(x * 41 + 700)) / 3 * alta / 100;
    return (s + (s < 0 ? -500 : 500)) / 1000;
}
static int32_t onda(int32_t x) { return mece(x, 300); }

void n0_mar_ola(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t grueso, uint8_t v) {
    for (int32_t i = 0; i < w; i++)
        for (int32_t g = 0; g < grueso; g++) p(l, x + i, y + onda(x + i) + g, v);
}

void n0_mar_lluvia(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    for (int32_t y = r.y, f = 0; y < r.y + r.h; y += 30, f++)
        for (int32_t x = r.x - (f % 2) * 11; x < r.x + r.w; x += 23) {
            const uint32_t d = dado((uint32_t)(y * 977 + x + 64));
            if (d % 10 < 4) continue;
            const int32_t sx = x + (int32_t)((d >> 4) % 14), sy = y + (int32_t)((d >> 9) % 18), n = 7 + (int32_t)((d >> 14) % 8);
            for (int32_t k = 0; k < n && sy + k < r.y + r.h; k++) p(l, sx - k / 4, sy + k, v);
        }
}

// Un mapa de bits; solo se pinta lo que es tinta.
static void estampa(n0_lienzo_t *l, const n0_estampa_t *e, int32_t x0, int32_t y0, uint8_t v) {
    const int32_t paso = (e->w + 7) / 8;
    for (int32_t y = 0; y < e->h; y++)
        for (int32_t x = 0; x < e->w; x += 8)  // los dibujos son casi todo hueco: de ocho en ocho
            for (uint8_t b = e->bits[y * paso + x / 8], k = 0; b; b = (uint8_t)(b << 1), k++)
                if (b & 0x80) p(l, x0 + x + k, y0 + y, v);
}

void n0_mar_buceador(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) { estampa(l, &n0_estampa_buceador, x, y, v); }

void n0_mar_burbujas(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    aro(l, x, y, 2, v);
    aro(l, x + 4, y - 11, 3, v);
    aro(l, x + 1, y - 25, 4, v);
}

void n0_mar_animal(n0_lienzo_t *l, int cual, int16_t suelo, uint32_t semilla, uint8_t v) {
    // Dónde va cada uno, y dónde el buceador, que siempre lo mira de lejos.
    static const struct { const n0_estampa_t *e; int16_t x, y, bx, by; } A[N0_MAR__N] = {
        {&n0_estampa_ballena, 62, -222, 26, -84},
        {&n0_estampa_manta, 96, -230, 44, -62},
        {&n0_estampa_tortuga, 84, -224, 288, -122},
        {&n0_estampa_medusa, 122, -230, 286, -150},
    };
    const int32_t dx = (int32_t)(dado(semilla) % 40u) - 14;
    estampa(l, A[cual].e, A[cual].x + dx, suelo + A[cual].y, v);
    estampa(l, &n0_estampa_buceador, A[cual].bx + dx, suelo + A[cual].by, v);
    n0_mar_burbujas(l, A[cual].bx + dx + 6, suelo + A[cual].by - 7, v);
}

void n0_mar_vaso(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, bool pausa, bool buzo, int32_t t0, int32_t t1) {
    if (mil <= 0) return;
    int32_t nivel = cy + r - 2 * r * (mil > 1000 ? 1000 : mil) / 1000;
    // La superficie no parte un renglón pequeño: se queda encima o debajo.
    if (nivel > t0 - 6 && nivel < t1 + 6) nivel = nivel < (t0 + t1) / 2 ? t0 - 6 : t1 + 6;
    for (int32_t x = -r; x <= r; x++) {
        int32_t a = r;
        while (a > 0 && a * a + x * x > r * r) a--;
        const int32_t y0 = nivel + (mil >= 1000 ? -8 : pausa ? 0 : mece(cx + x, 400));
        for (int32_t y = y0 > cy - a ? y0 : cy - a; y <= cy + a; y++) {
            const bool libre = x > -r * 7 / 10 && x < r * 7 / 10 && y > cy - r * 4 / 10 && y < cy + r * 4 / 10;
            if (pausa && y > nivel + 2 && (libre || (y - nivel) % 6 > 1)) continue;
            p(l, cx + x, y, !n0_leer(l, (int16_t)(cx + x), (int16_t)y));
        }
    }
    if (buzo && !pausa && nivel < cy + r / 2) {
        const uint8_t v = !n0_leer(l, (int16_t)(cx + 60), (int16_t)(cy + r * 6 / 10));
        estampa(l, &n0_estampa_buceador, cx + 26, cy + r * 66 / 100, v);
        n0_mar_burbujas(l, cx + 32, cy + r * 66 / 100 - 7, v);
    }
}

void n0_mar_via_lactea(n0_lienzo_t *l, int16_t alto, int32_t eje0, uint8_t v) {
    n0_cielo_estrellas(l, (n0_rect_t){0, 10, l->ancho, (int16_t)(alto - 18)}, 77, v);
    // Una banda en diagonal, más densa en el medio y con su grieta oscura. Por columnas, que
    // así cada seno se hace una vez: el inicio se repinta en cada pulsación.
    for (int32_t x = 0; x < l->ancho; x++) {
        const int32_t eje = eje0 - x * 45 / 100 + seno(x * 9) * 10 / 1000, raja = seno(x * 21) * 9 / 1000;
        for (int32_t y = eje > 61 ? eje - 61 : 0; y < alto && y < eje + 62; y++) {
            const int32_t d = y < eje ? eje - y : y - eje, grieta = y - eje - 6 - raja;
            int32_t dens = (62 - d) * (62 - d) / 26;  // de 0 a 147 por mil
            if (grieta > -7 && grieta < 7 && x > 90 && x < 400) dens /= 6;
            if ((int32_t)(dado((uint32_t)(y * 480 + x + 5)) % 1000u) < dens) p(l, x, y, v);
        }
    }
}

void n0_mar_pasa(n0_lienzo_t *l, int16_t y0, int16_t y1, uint8_t v) {
    const bool entera = y1 - y0 >= N0_MAR_ENTERA;
    const n0_estampa_t *e = entera ? &n0_estampa_ballena_noche : &n0_estampa_ballena_cerca;
    const int32_t aire = y1 - y0 - e->h, y = y0 + (aire > 0 ? aire / 2 : 0), x = l->ancho - e->w;
    estampa(l, e, x, y, v);
    // El buceador, a la altura de su boca y sin tocarla.
    const int32_t by = y + (entera ? 232 : 104);
    estampa(l, &n0_estampa_buceador, x - (entera ? -12 : 18), by, v);
    n0_mar_burbujas(l, x - (entera ? -18 : 12), by - 7, v);
}

void n0_mar_salta(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t giro, int32_t agua, uint8_t v) {
    const n0_estampa_t *e = &n0_estampa_ballena_noche;
    enum { AUMENTO = 1250 };  // por mil
    const int32_t paso = (e->w + 7) / 8, s = seno(giro), c = seno(giro + 900), r = 360;
    // Entre lo primero y lo último que hay pintado en cada columna, es ballena.
    static int16_t a[448], b[448];
    for (int32_t x = 0; x < e->w && x < 448; x++) {
        a[x] = e->h;
        b[x] = -1;
        for (int32_t y = 0; y < e->h; y++)
            if (e->bits[y * paso + x / 8] >> (7 - x % 8) & 1) {
                if (a[x] > y) a[x] = (int16_t)y;
                b[x] = (int16_t)y;
            }
    }
    for (int32_t j = -r; j <= r && cy + j < agua; j++)
        for (int32_t i = -r; i <= r; i++) {
            const int32_t x = (i * c + j * s) / AUMENTO + e->w / 2, y = (j * c - i * s) / AUMENTO + 190;
            if (x < 0 || x >= e->w || x >= 448 || y < a[x] || y > b[x]) continue;
            p(l, cx + i, cy + j, e->bits[y * paso + x / 8] >> (7 - x % 8) & 1 ? v : !v);
        }
}

void n0_mar_noche(n0_lienzo_t *l) {
    enum { AGUA = 268 };
    const uint8_t luz = N0_PAPEL;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);
    n0_mar_via_lactea(l, AGUA - 16, 214, luz);
    n0_mar_ola(l, 0, AGUA, l->ancho, 2, luz);
    // La ballena no cabe. De eso se trata.
    estampa(l, &n0_estampa_ballena_noche, 34, 292, luz);
    estampa(l, &n0_estampa_buceador, 46, 524, luz);
    n0_mar_burbujas(l, 52, 517, luz);
}

