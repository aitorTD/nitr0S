#include "muro.h"
#include "muro_dibujos.h"

static uint32_t dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}

static void estampa(n0_lienzo_t *l, const n0_muro_estampa_t *e, int32_t x0, int32_t y0, uint8_t v) {
    const int32_t paso = (e->w + 7) / 8;
    for (int32_t y = 0; y < e->h; y++)
        for (int32_t x = 0; x < e->w; x += 8)
            for (uint8_t b = e->bits[y * paso + x / 8], k = 0; b; b = (uint8_t)(b << 1), k++)
                if (b & 0x80) p(l, x0 + x + k, y0 + y, v);
}

// Lo que le falta a la cerda `c` para llegar al canto, de 0 a `tope`. Las vecinas se parecen:
// sin eso serían púas y no una brocha.
static int32_t cerda(uint32_t c, uint32_t semilla, int32_t tope) {
    const uint32_t gorda = dado(semilla + c / 3 * 131) % 100, fina = dado(semilla + c * 577 + 9) % 100;
    return (int32_t)((gorda * 6 + fina * 4) * (uint32_t)(tope + 1) / 1000);
}

// Un renglón de la pasada: de `a` a `b`, y el hueco de `h0` a `h1` si lo hay.
static void renglon(n0_rect_t r, uint32_t semilla, bool seca, int16_t y, int16_t *a, int16_t *b, int16_t *h0, int16_t *h1) {
    const uint32_t c = (uint32_t)y / 2;
    const int32_t t1 = r.w > 150 ? 4 : r.w > 40 ? 3 : 1, t2 = seca ? r.w / 6 : r.w > 150 ? 7 : r.w > 40 ? 4 : 1;
    const int32_t canto = y == 0 || y == r.h - 1 ? (r.w > 40 ? r.w / 14 : 2) : 0;
    *a = (int16_t)(cerda(c, semilla, t1) + (canto ? (int32_t)(dado(semilla + (uint32_t)y) % (uint32_t)(canto + 1)) : 0));
    *b = (int16_t)(r.w - cerda(c, semilla + 7001, t2) - (canto ? (int32_t)(dado(semilla + 31 + (uint32_t)y) % (uint32_t)(canto + 1)) : 0));
    *h0 = *h1 = 0;
    if (!seca || r.w < 60 || dado(semilla + c * 31 + 5) % 100 > 34) return;
    *h0 = (int16_t)(r.w * (60 + (int32_t)(dado(semilla + c * 17) % 28)) / 100);
    *h1 = (int16_t)(*h0 + 6 + (int32_t)(dado(semilla + c * 13) % (uint32_t)(r.w / 7)));
    if (*h1 > *b) *h1 = *b;
}

void n0_muro_brochazo(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla, bool seca, uint8_t v) {
    for (int16_t y = 0, a, b, h0, h1; y < r.h; y++) {
        renglon(r, semilla, seca, y, &a, &b, &h0, &h1);
        if (h1 > h0) {
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(h0 - a), 1}, v);
            a = h1;
        }
        if (b > a) n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(b - a), 1}, v);
    }
}

void n0_muro_invertir(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla) {
    for (int16_t y = 0, a, b, h0, h1; y < r.h; y++) {
        renglon(r, semilla, false, y, &a, &b, &h0, &h1);
        if (b > a) n0_invertir(l, (n0_rect_t){(int16_t)(r.x + a), (int16_t)(r.y + y), (int16_t)(b - a), 1});
    }
}

void n0_muro_tiza(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t grueso, uint8_t v) {
    for (int32_t i = 0; i < w; i++) {
        const uint32_t s = (uint32_t)(y * 53 + x);
        const int32_t sube = (int32_t)(dado(s + (uint32_t)i / 61) % 2u);
        for (int32_t g = 0; g < grueso; g++)  // la tiza salta más por los cantos
            if (dado(s + (uint32_t)(i / 2) * 7 + (uint32_t)g * 911) % 100 >= (g && g == grueso - 1 ? 48u : 13u)) p(l, x + i, y + g - sube, v);
    }
}

// Una línea a mano: se va un punto y vuelve.
static void a_mano(n0_lienzo_t *l, int32_t x, int32_t y, int32_t n, bool de_pie, uint32_t semilla, uint8_t v) {
    for (int32_t i = 0; i < n; i++) {
        const int32_t s = (int32_t)(dado(semilla + (uint32_t)(i / 47)) % 2u);
        for (int32_t g = 0; g < 2; g++) p(l, de_pie ? x + s + g : x + i, de_pie ? y + i : y + s + g, v);
    }
}

void n0_muro_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v) {
    const int32_t e = r.w > 60 && r.h > 30 ? 2 : 1;  // lo que se pasa cada raya de la esquina
    const uint32_t s = (uint32_t)(r.x * 7 + r.y * 131);
    a_mano(l, r.x - e, r.y, r.w + 2 * e - 2, false, s, v);
    a_mano(l, r.x - e + 1, r.y + r.h - 3, r.w + 2 * e, false, s + 1, v);
    a_mano(l, r.x, r.y - e + 1, r.h + 2 * e - 1, true, s + 2, v);
    a_mano(l, r.x + r.w - 3, r.y - e, r.h + 2 * e - 1, true, s + 3, v);
}

// El ángulo desde arriba y a derechas, en décimas de grado. Se va medio grado: aquí sobra.
static int32_t vuelta(int32_t x, int32_t y) {
    const int32_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (!ax && !ay) return 0;
    const int32_t m = ax < ay ? ax : ay, M = ax < ay ? ay : ax, q = m * 1000 / M;
    int32_t g = q * (450 * 1000 + 157 * (1000 - q)) / 1000000;  // de 0 a 450
    if (ax > ay) g = 900 - g;
    if (y > 0) g = 1800 - g;
    return x < 0 ? 3600 - g : g;
}

void n0_muro_aro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t mil, bool a_medias, uint8_t v) {
    if (mil <= 0) return;
    if (mil > 1000) mil = 1000;
    const int32_t fin = 3600 * mil / 1000;
    for (int32_t y = -r1; y <= r1; y++) {
        int32_t r = r1;
        while (r > 0 && r * r > r1 * r1 - y * y) r--;
        for (int32_t x = -r; x <= r; x++) {
            const int32_t d2 = x * x + y * y;
            if (d2 < r0 * r0) {  // de un salto al otro lado
                int32_t dentro = -x;
                while (dentro > 0 && dentro * dentro + y * y >= r0 * r0) dentro--;
                if (x < 0 && dentro > 0) x = dentro;
                continue;
            }
            int32_t d = r1;
            while (d > r0 && d * d > d2) d--;
            const uint32_t c = (uint32_t)(r1 - d) / 2;
            if (a_medias && c % 3) continue;
            const int32_t g = vuelta(x, y), ini = cerda(c, 401, 60), acaba = fin - (mil >= 1000 ? 0 : cerda(c, 977, 110));
            if (g < ini || g > acaba) continue;
            // La pintura se acaba: en el último tramo hay cerdas que ya no dejan nada.
            const int32_t queda = acaba - g;
            if (dado(c * 97 + 3) % 100 < 46 && queda < 200 + (int32_t)(dado(c * 7) % 1300u)) continue;
            // Y a media vuelta, alguna que se salta un trozo.
            if (dado(c * 61 + 11) % 100 < 26) {
                const int32_t h = 500 + (int32_t)(dado(c * 23) % 2100u);
                if (g > h && g < h + 160 + (int32_t)(dado(c * 29) % 420u)) continue;
            }
            p(l, cx + x, cy + y, v);
        }
    }
}

void n0_muro_cabecera(n0_lienzo_t *l, int16_t alto) {
    n0_invertir(l, (n0_rect_t){0, 0, l->ancho, (int16_t)(alto - 6)});
    for (int16_t y = (int16_t)(alto - 6); y < alto + 4; y++) {  // el canto de abajo, a cerdas
        const uint32_t c = (uint32_t)(y - alto + 6) / 2;
        const int16_t a = (int16_t)(dado(c * 71 + 5) % (uint32_t)(4 + c * 22)), b = (int16_t)(l->ancho - (int16_t)(dado(c * 53 + 2) % (uint32_t)(4 + c * 46)));
        n0_invertir(l, (n0_rect_t){a, y, (int16_t)(b - a), 1});
    }
}

void n0_muro_chorros(n0_lienzo_t *l, int16_t y) {
    static const int16_t X[6] = {20, 134, 149, 268, 352, 460}, H[6] = {34, 58, 22, 40, 70, 28};
    for (int k = 0; k < 6; k++) {
        const int32_t g = 3 + k % 3;
        for (int32_t c = 1; c >= 0; c--) {  // primero el hilo de pared que lo separa, y luego él
            const uint8_t v = c ? N0_PAPEL : N0_TINTA;
            const int32_t m = c * 2, r = g / 2 + 2 + m, cx = X[k] + g / 2, cy = y + H[k];
            for (int32_t yy = 0; yy < H[k]; yy++)
                for (int32_t x = -m; x < g + m; x++) p(l, X[k] + x, y + yy, v);
            for (int32_t b = -r; b <= r; b++)
                for (int32_t a = -r; a <= r; a++)
                    if (a * a + b * b <= r * r) p(l, cx + a, cy + b, v);
        }
    }
}

void n0_muro_mural(n0_lienzo_t *l, int16_t y0, int16_t y1, uint8_t v) {
    const int32_t sitio = y1 - y0;
    const n0_muro_estampa_t *e = sitio >= E_mural_alto.h - 8 ? &E_mural_alto : sitio >= E_mural_medio.h - 8 ? &E_mural_medio : &E_mural_bajo;
    n0_recorte(l, (n0_rect_t){0, y0, l->ancho, (int16_t)sitio});
    estampa(l, e, 0, y0, v);
    n0_sin_recorte(l);
}

void n0_muro_entero(n0_lienzo_t *l, uint8_t v) { estampa(l, &E_mural, 0, 0, v); }

void n0_muro_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v) {
    const n0_muro_estampa_t *e = semilla % 2 ? &E_pie_a : &E_pie_b;
    estampa(l, e, 0, suelo - e->h, v);
}

void n0_muro_corazon(n0_lienzo_t *l, int16_t cx, int16_t suelo, uint8_t v) {
    estampa(l, &E_corazon, cx - E_corazon.w / 2, suelo - E_corazon.h, v);
}

void n0_muro_pasadas(n0_lienzo_t *l, int n, uint32_t semilla, uint8_t v) {
    static const uint8_t ORDEN[7] = {3, 1, 5, 0, 6, 2, 4};
    const int16_t h = (int16_t)(l->alto / 7);
    for (int k = 0; k < n && k < 7; k++) {
        const int16_t corre = (int16_t)(dado(semilla + (uint32_t)k * 19) % 70u);
        n0_muro_brochazo(l, (n0_rect_t){(int16_t)(k % 2 ? 24 + corre : -12), (int16_t)(ORDEN[k] * h - 6), (int16_t)(k % 2 ? l->ancho : l->ancho - corre), (int16_t)(h + 14)},
                         semilla + (uint32_t)k * 41, true, v);
    }
}
