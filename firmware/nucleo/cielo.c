// cielo — ver cielo.h.
#include "cielo.h"

// Seno en milésimas, con `g` en décimas de grado y dando las vueltas que haga falta.
static int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const int32_t s = g <= 1800 ? g : g - 1800;
    const int64_t p = (int64_t)s * (1800 - s);
    const int32_t v = (int32_t)(4000 * p / (4050000 - p));
    return g <= 1800 ? v : -v;
}

// El azar de aquí: el mismo número da siempre lo mismo, que un fondo no puede bailar.
static uint32_t dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}

static void raya(n0_lienzo_t *l, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t v) {
    n0_linea(l, (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1, v);
}

static void bola(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    for (int32_t y = -r; y <= r; y++) {
        int32_t x = r;
        while (x > 0 && x * x + y * y > r * r + r / 2) x--;
        n0_hlinea(l, (int16_t)(cx - x), (int16_t)(cy + y), (int16_t)(2 * x + 1), v);
    }
}

// Un mundo vacío: su borde de dos puntos y lo de dentro a oscuras.
static void mundo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t luz) {
    bola(l, cx, cy, r + 3, !luz);  // aire alrededor: la órbita no lo toca
    bola(l, cx, cy, r, luz);
    bola(l, cx, cy, r - 2, !luz);
}

// Un aro de puntos, uno cada `paso`.
static void orbita(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t paso, uint8_t luz) {
    const int32_t n = r * 6283 / 1000 / paso;
    for (int32_t k = 0; k < n; k++) {
        const int32_t g = k * 3600 / n;
        p(l, cx + (r * seno(g) + (seno(g) < 0 ? -500 : 500)) / 1000,
          cy - (r * seno(g + 900) + (seno(g + 900) < 0 ? -500 : 500)) / 1000, luz);
    }
}

void n0_cielo_estrellas(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla, uint8_t luz) {
    enum { CASILLA = 34 };
    for (int32_t y = r.y; y + 6 < r.y + r.h; y += CASILLA)
        for (int32_t x = r.x; x + 6 < r.x + r.w; x += CASILLA) {
            const uint32_t d = dado(semilla + (uint32_t)(y * 512 + x));
            const int32_t sx = x + (int32_t)(d % CASILLA), sy = y + (int32_t)((d >> 8) % CASILLA);
            if (sx + 4 >= r.x + r.w || sy + 4 >= r.y + r.h || sy - 3 < r.y) continue;
            const uint32_t clase = (d >> 16) % 16;
            if (clase < 5) continue;
            p(l, sx, sy, luz);
            if (clase >= 11) {
                p(l, sx + 1, sy, luz);
                p(l, sx, sy + 1, luz);
                p(l, sx + 1, sy + 1, luz);
            }
            if (clase == 15)  // las que brillan
                for (int32_t k = 2; k <= 4; k++) {
                    p(l, sx + 1 + k, sy, luz);
                    p(l, sx - k, sy, luz);
                    p(l, sx, sy + 1 + k, luz);
                    p(l, sx, sy - k, luz);
                }
        }
}

static void pino(n0_lienzo_t *l, int32_t x, int32_t y, int32_t alto, uint8_t luz) {
    const int32_t copa = alto * 5 / 6;
    for (int32_t k = 0; k < copa; k++) {
        // Tres faldas: cada una empieza más estrecha que acaba la de encima.
        const int32_t falda = copa / 3 + 1, en = k % falda;
        const int32_t m = (k * 2 + en * 3) * alto / copa / 14 + 1;
        n0_hlinea(l, (int16_t)(x - m), (int16_t)(y - alto + k), (int16_t)(2 * m + 1), en == falda - 1 ? !luz : luz);
    }
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x - 1), (int16_t)(y - alto + copa), 3, (int16_t)(alto - copa + 3)}, luz);
}

void n0_cielo_astro(n0_lienzo_t *l, int astro, int32_t cx, int32_t cy, int32_t r, uint8_t luz) {
    switch (astro) {
        case N0_ASTRO_SOL:
            bola(l, cx, cy, r + 8, !luz);
            for (int32_t k = 0; k < 24; k++) {
                const int32_t g = k * 150, a = r + 4, b = r + (k & 1 ? 8 : 14);
                raya(l, cx + a * seno(g) / 1000, cy - a * seno(g + 900) / 1000, cx + b * seno(g) / 1000,
                     cy - b * seno(g + 900) / 1000, luz);
            }
            bola(l, cx, cy, r, luz);
            return;
        case N0_ASTRO_GEMELOS: {
            const int32_t q = r * 5 / 8, d = r;
            bola(l, cx, cy, r + 3, !luz);
            mundo(l, cx - d, cy, q, luz);
            bola(l, cx + d, cy, q + 2, !luz);
            bola(l, cx + d, cy, q, luz);
            for (int32_t x = -d + q; x <= d - q; x++) {
                p(l, cx + x, cy, luz);
                p(l, cx + x, cy + (x & 1 ? 1 : -1), luz);
            }
            for (int32_t y = 1; y < q - 1; y += 2)  // la arena que le queda dentro
                for (int32_t x = -q + 3 + (y & 2) / 2; x < q - 2; x += 2)
                    if (x * x + y * y < (q - 2) * (q - 2)) p(l, cx - d + x, cy + y, luz);
            return;
        }
        case N0_ASTRO_LUMBRE:
            mundo(l, cx, cy, r, luz);
            bola(l, cx - r / 3, cy - r / 4, r / 4, luz);
            bola(l, cx - r / 3, cy - r / 4, r / 4 - 1, !luz);
            bola(l, cx + r / 3, cy + r / 3, r / 6, luz);
            for (int32_t k = -2; k <= 2; k++) {  // pinos en el borde
                const int32_t g = k * 260 + 200, a = r, b = r + (k & 1 ? 4 : 6);
                for (int32_t o = -1; o <= 1; o++)
                    raya(l, cx + a * seno(g) / 1000 + o, cy - a * seno(g + 900) / 1000,
                         cx + b * seno(g) / 1000, cy - b * seno(g + 900) / 1000, luz);
            }
            return;
        case N0_ASTRO_HUECO:
            mundo(l, cx, cy, r, luz);
            for (int32_t k = 0; k < 6; k++) {  // las grietas, que dejan el borde a trozos
                const int32_t g = k * 600 + 170 * (k % 3), a = r / 2 + 1, b = r + 1;
                for (int32_t o = 0; o < 2; o++)
                    raya(l, cx + a * seno(g) / 1000 + o, cy - a * seno(g + 900) / 1000,
                         cx + b * seno(g + 60) / 1000 + o, cy - b * seno(g + 960) / 1000, k & 1 ? !luz : luz);
            }
            bola(l, cx, cy, r / 3 + 2, luz);
            bola(l, cx, cy, r / 3, !luz);
            return;
        case N0_ASTRO_GIGANTE:
            bola(l, cx, cy, r + 3, !luz);
            bola(l, cx, cy, r, luz);
            for (int32_t y = -r + 4; y < r - 2; y += 6)  // las nubes, en bandas que ondulan
                for (int32_t x = -r; x <= r; x++) {
                    const int32_t o = seno((x * 90 + y * 70)) * 2 / 1000;
                    if (x * x + (y + o) * (y + o) >= (r - 2) * (r - 2)) continue;
                    if ((x + r + y * 3) % 17 < 12) p(l, cx + x, cy + y + o, !luz);
                    if (y % 4 == 0) p(l, cx + x, cy + y + o + 1, !luz);
                }
            return;
        case N0_ASTRO_ZARZA:
            bola(l, cx, cy, r + 2, !luz);
            for (int32_t k = 0; k < 9; k++) {
                const int32_t g = k * 400 + 90 * (k % 3), b = r + (k % 3) * r / 5, m = b * 6 / 10;
                const int32_t mx = cx + m * seno(g) / 1000, my = cy - m * seno(g + 900) / 1000;
                const int32_t fx = cx + b * seno(g + 160) / 1000, fy = cy - b * seno(g + 1060) / 1000;
                raya(l, cx, cy, mx, my, luz);
                raya(l, cx + 1, cy, mx + 1, my, luz);
                raya(l, mx, my, fx, fy, luz);
                raya(l, mx, my, cx + b * seno(g - 190) * 8 / 10000, cy - b * seno(g + 710) * 8 / 10000, luz);
            }
            bola(l, cx, cy, r / 2, luz);
            bola(l, cx + r / 8, cy, r / 5, !luz);
            return;
        case N0_ASTRO_COMETA:
            for (int32_t k = -2; k <= 2; k++)
                for (int32_t d = r; d < r * (6 - (k < 0 ? -k : k)); d += 2 + (k & 1))
                    p(l, cx + d * 9 / 10 + k * 2, cy - d / 2 + k * 3, luz);
            bola(l, cx, cy, r + 1, !luz);
            bola(l, cx, cy, r, luz);
            return;
        case N0_ASTRO_LUNA:
            mundo(l, cx, cy, r, luz);
            // La cara oscura y un remolino de niebla: no se sabe bien qué hay debajo.
            for (int32_t y = -r; y <= r; y++)
                for (int32_t x = -r; x <= r; x++) {
                    if (x * x + y * y >= (r - 2) * (r - 2)) continue;
                    const int32_t q = (x + r / 3) * (x + r / 3) + (y + r / 4) * (y + r / 4);
                    if (q > r * r * 8 / 10) p(l, cx + x, cy + y, ((x ^ y) & 1) ? luz : !luz);
                }
            bola(l, cx - r / 3, cy - r / 4, r / 5, luz);
            bola(l, cx - r / 3, cy - r / 4, r / 5 - 2, !luz);
            bola(l, cx + r / 6, cy + r / 4, r / 7, luz);
            return;
        default:
            return;
    }
}

// De dentro afuera: qué es, a qué distancia, su tamaño, dónde empieza y cuánto anda en
// cada vuelta. Los de fuera van más despacio, como tiene que ser.
static const struct {
    uint8_t astro;
    int16_t lejos, r, desde, anda;
} MUNDOS[] = {
    {N0_ASTRO_GEMELOS, 62, 9, 700, 1370}, {N0_ASTRO_LUMBRE, 102, 12, 2300, 890},
    {N0_ASTRO_HUECO, 146, 13, 500, 610},  {N0_ASTRO_GIGANTE, 194, 19, 3150, 410},
    {N0_ASTRO_ZARZA, 246, 14, 1300, 230},
};
enum { N_MUNDOS = sizeof(MUNDOS) / sizeof(MUNDOS[0]) };

static int32_t donde(int k, uint32_t vuelta) {
    return (int32_t)((uint32_t)MUNDOS[k].desde + vuelta % 3600u * (uint32_t)MUNDOS[k].anda) % 3600;
}

static bool cabe(const n0_lienzo_t *l, int32_t x, int32_t y, int32_t r, const n0_rect_t *t, int n) {
    if (x < r || y < r || x + r >= l->ancho || y + r >= l->alto) return false;
    for (int k = 0; k < n; k++)
        if (x + r >= t[k].x && x - r < t[k].x + t[k].w && y + r >= t[k].y && y - r < t[k].y + t[k].h) return false;
    return true;
}

void n0_cielo_sistema(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t abre, uint32_t vuelta,
                      const n0_rect_t *tapado, int n_tapado, uint8_t luz) {
    for (int k = 0; k < N_MUNDOS; k++) orbita(l, cx, cy, MUNDOS[k].lejos * abre / 1000, 6, luz);
    if (cabe(l, cx, cy, 34, tapado, n_tapado)) n0_cielo_astro(l, N0_ASTRO_SOL, cx, cy, 22, luz);
    for (int k = 0; k < N_MUNDOS; k++) {
        const int32_t g = donde(k, vuelta);
        const int32_t d = MUNDOS[k].lejos * abre / 1000;
        for (int32_t mas = 0; mas < 3600; mas += 45) {
            const int32_t x = cx + d * seno(g + mas) / 1000, y = cy - d * seno(g + mas + 900) / 1000;
            if (!cabe(l, x, y, MUNDOS[k].r + 7, tapado, n_tapado)) continue;
            n0_cielo_astro(l, MUNDOS[k].astro, x, y, MUNDOS[k].r, luz);
            break;
        }
    }
}

void n0_cielo_miniatura(n0_lienzo_t *l, int32_t cx, int32_t cy, uint32_t vuelta, uint8_t luz) {
    static const uint8_t LEJOS[N_MUNDOS] = {13, 20, 28, 37, 46}, R[N_MUNDOS] = {2, 3, 4, 6, 4};
    bola(l, cx, cy, LEJOS[N_MUNDOS - 1] + 8, !luz);
    for (int k = 0; k < N_MUNDOS; k++) orbita(l, cx, cy, LEJOS[k], 4, luz);
    bola(l, cx, cy, 7, luz);
    for (int k = 0; k < N_MUNDOS; k++) {
        const int32_t g = donde(k, vuelta), r = R[k];
        const int32_t x = cx + LEJOS[k] * seno(g) / 1000, y = cy - LEJOS[k] * seno(g + 900) / 1000;
        if (k == 0) {
            bola(l, x, y, 5, !luz);
            bola(l, x - 3, y, r, luz);
            bola(l, x + 3, y, r, luz);
            continue;
        }
        bola(l, x, y, r + 2, !luz);
        bola(l, x, y, r, luz);
        if (k == 2) bola(l, x, y, 2, !luz);  // el agujero
        if (k == 3)                          // las bandas
            for (int32_t b = -2; b <= 2; b += 4) n0_hlinea(l, (int16_t)(x - 4), (int16_t)(y + b), 8, !luz);
        if (k == 4)  // las espinas
            for (int32_t e = 0; e < 8; e++)
                raya(l, x, y, x + 7 * seno(e * 450 + 200) / 1000, y - 7 * seno(e * 450 + 1100) / 1000, luz);
    }
}

static void hoguera(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t luz) {
    for (int32_t k = 0; k < 11; k++) {  // el resplandor
        const int32_t g = 2700 + 180 * k;
        for (int32_t a = 40; a < 58; a += 4)
            p(l, x + a * seno(g) / 1000, y - 14 - a * seno(g + 900) / 1000, luz);
    }
    for (int32_t k = 0; k < 34; k++) {  // la llama y su corazón
        const int32_t m = k < 12 ? k * 3 / 4 : k < 24 ? 9 : 9 - (k - 24) * 2 / 3;
        const int32_t o = seno(k * 140) * 3 / 1000;
        n0_hlinea(l, (int16_t)(x - m + o), (int16_t)(y - 38 + k), (int16_t)(2 * m + 1), luz);
        if (k > 17 && k < 32) {
            const int32_t c = k < 26 ? (k - 16) / 2 : 4;
            n0_hlinea(l, (int16_t)(x - c + o), (int16_t)(y - 38 + k), (int16_t)(2 * c), !luz);
        }
    }
    for (int32_t s = -1; s <= 1; s += 2)  // los leños, cruzados
        for (int32_t g = 0; g < 4; g++) raya(l, x - s * 17, y - 6 + g, x + s * 17, y + g, g ? luz : !luz);
    static const int8_t CHISPA[][2] = {{-8, -48}, {6, -54}, {-2, -62}, {11, -44}, {3, -71}};
    for (int k = 0; k < 5; k++) {
        p(l, x + CHISPA[k][0], y + CHISPA[k][1], luz);
        p(l, x + CHISPA[k][0] + 1, y + CHISPA[k][1], luz);
    }
}

// Media anchura de una lengua de fuego a `u` milésimas de su alto.
static int32_t lengua(int32_t b, int32_t u) { return u < 260 ? b * (720 + u * 280 / 260) / 1000 : b * (1000 - u) / 740 * (1000 + (u - 260) / 4) / 1000; }

void n0_cielo_hoguera(n0_lienzo_t *l, int32_t x, int32_t y, int32_t alto, uint8_t luz) {
    #define E(n) ((n) * alto / 100)
    // Tres lenguas, cada una: dónde nace, alto, media anchura y hacia dónde se va la punta.
    static const int16_t L[3][4] = {{-20, 56, 13, -9}, {21, 66, 13, 9}, {0, 100, 27, 5}};
    static const int16_t CAPA[3][2] = {{1000, 1000}, {660, 620}, {440, 360}};  // la llama, su sombra y el corazón
    for (int c = 0; c < 3; c++)
        for (int i = c ? 2 : 0; i < 3; i++) {
            const int32_t h = E(L[i][1]) * CAPA[c][0] / 1000, b = E(L[i][2]) * CAPA[c][1] / 1000;
            for (int32_t j = 0; j < h; j++) {
                const int32_t u = j * 1000 / h, m = lengua(b, u);
                const int32_t cx = x + E(L[i][0]) + E(L[i][3]) * u / 1000 * u / 1000 + E(5) * seno(u * 3 + i * 1200) / 1000 * u / 1000;
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - m), (int16_t)(y - E(10) - j), (int16_t)(2 * m + 1), 1}, c == 1 ? !luz : luz);
            }
        }
    // Los leños, cruzados y con su corte a la vista.
    for (int32_t s = -1; s <= 1; s += 2) {
        const int32_t g = E(9);
        for (int32_t k = -E(36); k <= E(36); k++) {
            const int32_t yc = y - E(6) + s * k * 9 / 36;
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + k), (int16_t)(yc - g / 2 - 2), 1, (int16_t)(g + 4)}, !luz);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + k), (int16_t)(yc - g / 2), 1, (int16_t)g}, luz);
        }
        const int32_t px = x - s * E(36), py = y - E(6) - E(9);
        bola(l, px, py, g / 2 + 3, !luz);
        bola(l, px, py, g / 2 + 1, luz);
        bola(l, px, py, g / 4, !luz);
    }
    // El cerco de piedras.
    for (int32_t k = -3; k <= 3; k++) {
        const int32_t r = E(7) + (k & 1), px = x + E(k * 17), py = y + E(9) - E(k * k) / 2;
        bola(l, px, py, r + 2, !luz);
        bola(l, px, py, r, luz);
        bola(l, px + r / 3, py + r / 3, r * 6 / 10, !luz);
    }
    static const int8_t CHISPA[][3] = {{-22, 78, 3}, {-9, 112, 4}, {24, 92, 3}, {15, 118, 2}, {-28, 100, 2}, {33, 74, 2}};
    for (int k = 0; k < 6; k++) {
        const int32_t g = CHISPA[k][2] * alto / 100 + 1;
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + E(CHISPA[k][0])), (int16_t)(y - E(CHISPA[k][1])), (int16_t)g, (int16_t)g}, luz);
    }
    #undef E
}

void n0_cielo_claro(n0_lienzo_t *l, int16_t y0, int16_t y1, uint32_t semilla, uint8_t luz) {
    const int32_t cx = l->ancho / 2, r = 640, suelo = 46;
    n0_cielo_estrellas(l, (n0_rect_t){0, y0, l->ancho, (int16_t)(y1 - y0 - suelo - 30)}, 7, luz);
    if (y1 - y0 > 380) {
        const uint32_t d = dado(semilla);
        const int32_t alto = (y1 - y0) - 330;
        n0_cielo_astro(l, N0_ASTRO_LUNA, 60 + (int32_t)(d % 360u), y1 - 210 - (int32_t)((d >> 12) % (uint32_t)alto), 26, luz);
    }
    // El suelo, curvo: el mundo es pequeño. Lo de dentro, ralo.
    #define SUELO(x) (y1 - suelo + ((x) - cx) * ((x) - cx) / (2 * r))
    for (int32_t x = 0; x < l->ancho; x++) {
        const int32_t y = SUELO(x);
        p(l, x, y, luz);
        p(l, x, y + 1, luz);
        for (int32_t k = y + 8; k < y1; k++)
            if ((k - y) % 8 == 0 && (x + (k - y) * 3) % 14 < 3) p(l, x, k, luz);
    }
    static const int16_t PINOS[][2] = {{24, 74}, {60, 54}, {92, 88}, {128, 46}, {398, 60}, {430, 92}, {463, 66}};
    for (int k = 0; k < 7; k++) pino(l, PINOS[k][0], SUELO(PINOS[k][0]) + 1, PINOS[k][1], luz);
    #undef SUELO
}
void n0_cielo_campamento(n0_lienzo_t *l, int16_t y0, int16_t y1, uint32_t semilla, uint8_t luz) {
    n0_cielo_claro(l, y0, y1, semilla, luz);
    hoguera(l, 214, y1 - 46, luz);
}

void n0_cielo_espiral(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t luz) {
    enum { PASOS = 90 };
    for (int32_t k = 0; k <= PASOS; k++) {
        const int32_t g = 2500 - k * 80, d = r * 1000 * (PASOS + 12 - k) / (PASOS + 12);
        const int32_t x = cx + d / 100 * seno(g) / 10000, y = cy - d / 100 * seno(g + 900) / 10000;
        p(l, x, y, luz);
        p(l, x + 1, y, luz);
        if (k < PASOS / 2) p(l, x, y + 1, luz);
    }
}
