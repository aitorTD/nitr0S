#include "surcos.h"
#include <stddef.h>

// Lo que ocupa cada una de las catorce pistas: unas anchas y otras casi nada, como en un disco.
static const uint16_t PISTA[14] = {43, 242, 277, 285, 239, 48, 240, 210, 137, 239, 193, 33, 234, 225};
#define TOTAL 2645

static uint32_t dado(uint32_t x) {
    x ^= x << 13;
    x ^= x >> 17;
    return x ^ (x << 5);
}
static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}
static int32_t abs32(int32_t x) { return x < 0 ? -x : x; }
static int32_t raiz(int32_t n) {
    int32_t r = 0;
    for (int32_t b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= n) r += b;
    return r;
}

void n0_surcos_llena(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    const int32_t a = cy - r < 0 ? 0 : cy - r, b = cy + r >= l->alto ? l->alto - 1 : cy + r;
    for (int32_t y = a; y <= b; y++) {
        const int32_t m = raiz(r * r + r - (y - cy) * (y - cy));
        const int32_t x0 = cx - m < 0 ? 0 : cx - m, x1 = cx + m >= l->ancho ? l->ancho - 1 : cx + m;
        if (x1 >= x0) n0_rect_lleno(l, (n0_rect_t){(int16_t)x0, (int16_t)y, (int16_t)(x1 - x0 + 1), 1}, v);
    }
}

// Un hilo en redondo. Con `luz`, solo lo que cae a menos de `abre` milésimas de esa dirección.
typedef struct { int32_t x, y, abre; } luz_t;
static void punto_de_hilo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t x, int32_t y, const luz_t *luz, uint8_t v) {
    if (luz && abs32(x * luz->y - y * luz->x) * 1000 / 256 > abs32(x * luz->x + y * luz->y) / 256 * luz->abre) return;
    p(l, cx + x, cy + y, v);
}
static void hilo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, const luz_t *luz, uint8_t v) {
    if (r < 1) return;
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        const int32_t q[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
        for (int k = 0; k < 8; k++) punto_de_hilo(l, cx, cy, q[k][0], q[k][1], luz, v);
        y++;
        if (e < 0) e += 2 * y + 1;
        else e += 2 * (y - --x) + 1;
    }
}
void n0_surcos_hilo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) { hilo(l, cx, cy, r, NULL, v); }

// Los surcos de `r1` a `r0`: un hilo entero entre pista y pista, y dentro de cada una, los que
// brillan. Cada surco devuelve la luz un poco más o un poco menos que el de al lado.
static void surcos(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t lx, int32_t ly, uint8_t v) {
    const int32_t paso = r1 - r0 > 90 ? 4 : 3;
    int32_t van = 0;
    for (int k = 0; k < 14; k++) {
        const int32_t a = r1 - (r1 - r0) * van / TOTAL;
        van += PISTA[k];
        const int32_t b = r1 - (r1 - r0) * van / TOTAL;
        if (k < 13) hilo(l, cx, cy, b, NULL, v);
        for (int32_t r = a - paso; r > b + 2; r -= paso) {
            const uint32_t d = dado((uint32_t)r * 2654435761u + (uint32_t)k);
            const luz_t luz = {lx, ly, 60 + (int32_t)(d % 190) + (int32_t)(PISTA[k] % 5) * 45};
            hilo(l, cx, cy, r, &luz, v);
        }
    }
}

void n0_surcos_disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t lx, int32_t ly, uint8_t v) {
    n0_surcos_llena(l, cx, cy, r1, v);
    surcos(l, cx, cy, r1 - (r1 > 90 ? 6 : 3), r0 + (r1 > 90 ? 12 : 3), lx, ly, !v);
    n0_surcos_llena(l, cx, cy, r0, !v);
}

void n0_surcos_regla(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v) {
    for (int16_t k = -3; k <= 3; k = (int16_t)(k + 3)) n0_hlinea(l, x, (int16_t)(y + k), w, v);
}

// Seno por mil, con el ángulo en milésimas de vuelta.
static int32_t seno(int32_t g) {
    g = (g % 1000 + 1000) % 1000 * 18 / 5;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t q = g * (1800 - g) / 100, s = 4000 * q / (40500 - q);
    return menos ? -s : s;
}

void n0_surcos_arco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, uint8_t v) {
    // Lo mismo que un trazo de su letra: línea, hueco, línea, hueco, línea.
    hilo(l, cx, cy, r - 10, NULL, v);
    if (mil <= 0) return;
    const int32_t sx = seno(mil), sy = -seno(mil + 250);
    for (int32_t y = -r; y <= r; y++)
        for (int32_t x = -r; x <= r; x++) {
            const int32_t d = x * x + y * y;
            if (d > r * r + r || d < (r - 20) * (r - 20)) continue;
            // A la derecha de las doce y a la izquierda de donde llega.
            const bool dentro = mil >= 1000 || (mil <= 500 ? x >= 0 && x * sy - y * sx <= 0 : x >= 0 || x * sy - y * sx <= 0);
            // Las puntas, redondas.
            const int32_t rm = r - 10, ax = x, ay = y + rm, bx = x - rm * sx / 1000, by = y - rm * sy / 1000;
            int32_t q = -1;
            if (dentro) q = abs32(raiz(d) - rm);
            else {
                const int32_t da = ax * ax + ay * ay, db = bx * bx + by * by, m = da < db ? da : db;
                if (m <= 110) q = raiz(m);
            }
            if (q < 0) continue;
            p(l, cx + x, cy + y, q <= 2 || q >= 7 ? v : !v);
        }
}

void n0_surcos_onda(n0_lienzo_t *l, n0_rect_t r, int32_t mil, uint8_t v) {
    const int32_t paso = r.h > 20 ? 7 : 5, n = (r.w + 2) / paso, cy = r.y + r.h / 2;
    for (int32_t k = 0; k < n; k++) {
        // Sube y baja como una canción: dos olas y un poco de azar.
        const int32_t ola = abs32(seno(k * 1000 / 19)) * 45 + abs32(seno(k * 1000 / 7 + 130)) * 25;
        int32_t h = r.h * (22000 + ola + (int32_t)(dado((uint32_t)k + 7) % 12000)) / 100000;
        if (h > r.h) h = r.h;
        if (h < 2) h = 2;
        const bool ya = k * 1000 < mil * n;
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + k * paso + (ya ? 0 : 1)), (int16_t)(cy - h / 2), (int16_t)(ya ? paso - 2 : 1), (int16_t)h}, v);
    }
}

void n0_surcos_toca(n0_lienzo_t *l, int16_t x, int16_t cy, int16_t w, int16_t h, uint8_t v) {
    for (int16_t k = 0; k < w; k++) {
        const int16_t a = (int16_t)(h * (w - k) / w / 2);
        n0_vlinea(l, (int16_t)(x + k), (int16_t)(cy - a), (int16_t)(2 * a + 1), v);
    }
}

void n0_surcos_inicio(n0_lienzo_t *l, int16_t y0, int16_t y1) {
    if (y1 - y0 < 30) {  // sin sitio, tres surcos rectos
        n0_surcos_regla(l, 0, (int16_t)(y0 + 5), l->ancho, N0_TINTA);
        return;
    }
    const int32_t alto = y1 - y0, cae = alto > 160 ? 96 : alto * 7 / 10;  // lo que se curva de lado a lado
    const int32_t m = l->ancho / 2, r = (m * m + cae * cae) / (2 * cae), cy = y1 - r;
    n0_recorte(l, (n0_rect_t){0, y0, l->ancho, (int16_t)alto});
    n0_surcos_llena(l, m, cy, r, N0_TINTA);
    surcos(l, m, cy, r - 5, r - alto + (alto > 160 ? 60 : 4), alto > 160 ? 60 : 24, 100, N0_PAPEL);
    n0_sin_recorte(l);
}

void n0_surcos_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v) {
    // Siempre por la derecha, y unas veces más metido que otras.
    const int32_t cx = l->ancho - 46 + (int32_t)(semilla % 5) * 14;
    n0_recorte(l, (n0_rect_t){0, 0, l->ancho, suelo});
    n0_surcos_disco(l, cx, suelo + 26, 178, 58, -100, -70, v);
    n0_surcos_llena(l, cx, suelo + 26, 5, v);
    n0_sin_recorte(l);
}

void n0_surcos_suena(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t n, int32_t mil, bool levantado, uint8_t v) {
    const int32_t banda = r1 - r0 - 8, van = r1 - 4 - banda * (1000 - mil) / 1000;  // por dónde va la aguja
    hilo(l, cx, cy, r1, NULL, v);
    hilo(l, cx, cy, r1 - 1, NULL, v);
    const int32_t cada = (n * 3 + banda - 1) / banda < 1 ? 1 : (n * 3 + banda - 1) / banda;  // cuántos minutos por surco
    if (mil > 0) n0_surcos_llena(l, cx, cy, van, v);
    for (int32_t k = 0; k <= n; k += cada) {
        const int32_t r = r1 - 4 - banda * k / (n > 0 ? n : 1);
        if (r < van) hilo(l, cx, cy, r, NULL, !v);
        else if (k && k % 5 == 0) hilo(l, cx, cy, r, NULL, v);
    }
    n0_surcos_llena(l, cx, cy, r0, !v);
    hilo(l, cx, cy, r0 - 1, NULL, v);
    // El brazo, desde su eje, arriba a la derecha, hasta el surco que toca.
    const int32_t ex = cx + r1 - 6, ey = cy - r1 + 8, L = 196;
    int32_t bx = ex, by = ey + L, mejor = 1 << 30;
    for (int32_t g = 250; g < 700; g++) {  // desde la derecha, bajando hacia la izquierda
        const int32_t x = ex + L * seno(g) / 1000, y = ey - L * seno(g + 250) / 1000;
        const int32_t d = abs32(raiz((x - cx) * (x - cx) + (y - cy) * (y - cy)) - (levantado ? r1 + 14 : van));
        if (d < mejor) { mejor = d; bx = x; by = y; }
    }
    for (int pasada = 0; pasada < 2; pasada++) {
        const int32_t g = pasada ? 2 : 5;
        const uint8_t c = pasada ? v : !v;
        for (int32_t k = 0; k <= L; k++) n0_surcos_llena(l, ex + (bx - ex) * k / L, ey + (by - ey) * k / L, g, c);
        for (int32_t k = 0; k <= 26; k++) n0_surcos_llena(l, bx + (ex - bx) * k / L, by + (ey - by) * k / L, g + 4, c);
        n0_surcos_llena(l, ex, ey, pasada ? 15 : 18, c);
    }
    n0_surcos_llena(l, ex, ey, 9, !v);
    n0_surcos_llena(l, ex, ey, 4, v);
}
