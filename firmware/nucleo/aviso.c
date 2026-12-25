// aviso — ver aviso.h.
#include "aviso.h"

#include <stdio.h>
#include <string.h>

#include "cielo.h"
#include "logo.h"
#include "mar.h"
#include "menhir.h"
#include "patio.h"
#include "surcos.h"

enum { W = 480, H = 800, CX = W / 2, CY = H / 2 };
#define BLANCO N0_PAPEL
#define NEGRO N0_TINTA

typedef struct {
    n0_lienzo_t *l;
    const n0_maqueta_t *m;
    const n0_alarma_t *q;
    int n, total;
    const char *hora, *que;
    bool apagado;
} aviso_t;

// --- Con qué se dibuja ---------------------------------------------------------

static const n0_fuente_t *fuerte(const aviso_t *a) { return a->m->f_fuerte ? a->m->f_fuerte : a->m->f_cuerpo; }
static const n0_fuente_t *dato(const aviso_t *a) { return a->m->f_valor ? a->m->f_valor : a->m->f_cuerpo; }
static int32_t abs32(int32_t x) { return x < 0 ? -x : x; }

// Seno por mil, con el ángulo en décimas de grado.
static int32_t seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t s = 4000 * (g * (1800 - g) / 100) / (40500 - g * (1800 - g) / 100);
    return menos ? -s : s;
}
static int32_t coseno(int32_t g) { return seno(g + 900); }

static uint32_t dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

static void p(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < l->ancho && y < l->alto) n0_punto(l, (int16_t)x, (int16_t)y, v);
}
// Un rectángulo que puede salirse: se queda en lo que haya de lienzo.
static void caja(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t v) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > l->ancho) w = l->ancho - x;
    if (y + h > l->alto) h = l->alto - y;
    if (w > 0 && h > 0) n0_rect_lleno(l, (n0_rect_t){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h}, v);
}
static void todo(n0_lienzo_t *l, uint8_t v) { caja(l, 0, 0, l->ancho, l->alto, v); }
static void del_reves(n0_lienzo_t *l) { n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto}); }
static void disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) { n0_surcos_llena(l, cx, cy, r, v); }
static void aro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, uint8_t v) {
    for (int32_t y = cy - r1 < 0 ? 0 : cy - r1; y <= cy + r1 && y < l->alto; y++)
        for (int32_t x = cx - r1 < 0 ? 0 : cx - r1; x <= cx + r1 && x < l->ancho; x++) {
            const int32_t d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d <= r1 * r1 + r1 && d > r0 * r0 + r0) p(l, x, y, v);
        }
}
static void raya(n0_lienzo_t *l, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g, uint8_t v) {
    const int32_t dx = abs32(x1 - x0), dy = abs32(y1 - y0), n = dx > dy ? dx : dy;
    for (int32_t k = 0; k <= n; k++)
        caja(l, x0 + (n ? (x1 - x0) * k / n : 0) - g / 2, y0 + (n ? (y1 - y0) * k / n : 0) - g / 2, g, g, v);
}
// Un rectángulo con las cuatro esquinas mordidas, como los del tema nitr0S.
static void mordida(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, int32_t q, uint8_t v) {
    caja(l, x + q, y, w - 2 * q, h, v);
    caja(l, x, y + q, w, h - 2 * q, v);
}
// Un marco de `g` puntos, por dentro.
static void marco(n0_lienzo_t *l, int32_t x, int32_t y, int32_t w, int32_t h, int32_t g, uint8_t v) {
    caja(l, x, y, w, g, v);
    caja(l, x, y + h - g, w, g, v);
    caja(l, x, y, g, h, v);
    caja(l, x + w - g, y, g, h, v);
}

static void centrado(n0_lienzo_t *l, const n0_fuente_t *f, int32_t cx, int32_t base, const char *s, uint8_t v) {
    n0_texto_pintar(l, f, (int16_t)(cx - n0_texto_ancho(f, s) / 2), (int16_t)base, s, v);
}
// La línea base para que las mayúsculas queden centradas en `cy`.
static int32_t base_en(const n0_fuente_t *f, int32_t cy) { return cy + n0_texto_subida(f, "X") / 2; }

// La hora con las cifras del Pomodoro, que no traen dos puntos. Empieza en `x`; devuelve su ancho.
static int32_t hora_grande(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t cy, uint8_t v) {
    enum { HUECO = 34 };
    const n0_fuente_t *f = a->m->f_contador ? a->m->f_contador : a->m->f_titulo;
    const char h[3] = {a->hora[0], a->hora[1], 0}, min[3] = {a->hora[3], a->hora[4], 0};
    const int32_t alto = n0_texto_subida(f, "0"), wh = n0_texto_ancho(f, h), wm = n0_texto_ancho(f, min);
    if (l) {
        n0_texto_pintar(l, f, (int16_t)x, (int16_t)(cy + alto / 2), h, v);
        n0_texto_pintar(l, f, (int16_t)(x + wh + HUECO), (int16_t)(cy + alto / 2), min, v);
        for (int k = -1; k <= 1; k += 2) disco(l, x + wh + HUECO / 2 - 1, cy + k * alto / 5, 7, v);
    }
    return wh + HUECO + wm;
}
static void hora_en_medio(n0_lienzo_t *l, const aviso_t *a, int32_t cx, int32_t cy, uint8_t v) {
    hora_grande(l, a, cx - hora_grande(NULL, a, 0, 0, v) / 2, cy, v);
}
// La misma con las del inicio, que son la mitad.
static void hora_media(n0_lienzo_t *l, const aviso_t *a, int32_t cx, int32_t cy, uint8_t v) {
    const n0_fuente_t *f = a->m->f_reloj ? a->m->f_reloj : a->m->f_titulo;
    centrado(l, f, cx, cy + n0_texto_subida(f, "0") / 2, a->hora, v);
}

// --- Los recordatorios -----------------------------------------------------------

typedef struct { uint8_t a, b; } renglon_t;
enum { RENGLONES = 48 };

// Parte `s` en renglones de `w`. Una palabra que no quepa se corta, y entonces `corta` lo dice.
static int partir(const n0_fuente_t *f, const char *s, int32_t w, renglon_t *t, bool *corta) {
    int n = 0;
    uint32_t i = 0;
    *corta = false;
    while (s[i] == ' ' || s[i] == '\n') i++;
    while (s[i] && n < RENGLONES) {
        uint32_t fin = i, sig = i;
        while (s[sig] && s[sig] != '\n') {
            while (s[sig] && s[sig] != ' ' && s[sig] != '\n') sig++;
            if (n0_texto_ancho_n(f, s + i, (int)(sig - i)) > w) break;
            fin = sig;
            while (s[sig] == ' ') sig++;
        }
        if (fin == i) {
            *corta = true;
            uint32_t cp;
            do fin += (uint32_t)n0_utf8(s + fin, &cp);
            while (s[fin] && n0_texto_ancho_n(f, s + i, (int)(fin - i) + n0_utf8(s + fin, &cp)) <= w);
        }
        t[n++] = (renglon_t){(uint8_t)i, (uint8_t)fin};
        i = fin;
        while (s[i] == ' ' || s[i] == '\n') i++;
    }
    return n;
}

// Un texto, en los renglones justos y todos parecidos: nada de una palabra sola en el último.
// Devuelve lo que ocupa.
static int32_t parrafo(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, int32_t x, int32_t y, int32_t w, bool centro, uint8_t v) {
    static renglon_t t[RENGLONES];
    const int32_t salto = f->alto_linea + (f->alto_linea > 44 ? 0 : 4);
    bool corta;
    int32_t cabe = w;
    int n = partir(f, s, w, t, &corta);
    if (!l) return n * salto;
    for (int32_t q = w - 8; n > 1 && !corta && q > w / 3; q -= 8) {
        if (partir(f, s, q, t, &corta) > n || corta) break;
        cabe = q;
    }
    n = partir(f, s, cabe, t, &corta);
    for (int k = 0; k < n; k++) {
        const int largo = t[k].b - t[k].a;
        const int32_t dx = centro ? (w - n0_texto_ancho_n(f, s + t[k].a, largo)) / 2 : 0;
        n0_texto_pintar_n(l, f, (int16_t)(x + dx), (int16_t)(y + k * salto + f->ascenso), s + t[k].a, largo, v);
    }
    return n * salto;
}

// Lo que suena a otra hora que la grande la lleva encima, una vez para todos los de esa hora.
static bool con_hora(const aviso_t *a, int i) { return strcmp(a->q[i].hora, i ? a->q[i - 1].hora : a->hora) != 0; }

// Lo que va entre un recordatorio y otro, en un hueco de AIRE puntos.
enum { AIRE = 26 };
static void separa(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t y, int32_t w, bool centro, uint8_t v) {
    const int32_t n = centro ? 72 : w, x0 = x + (w - n) / 2;
    switch (a->m->cajas) {
        case N0_CAJA_REDONDA: caja(l, x, y - 1, 24, 3, v); return;
        case N0_CAJA_CHAPA:
            for (int32_t k = 0; k < n; k += 6) caja(l, x0 + k, y, 2, 2, v);
            return;
        case N0_CAJA_MAR: n0_mar_ola(l, (int16_t)x0, (int16_t)y, (int16_t)n, 1, v); return;
        case N0_CAJA_SURCO: n0_surcos_regla(l, (int16_t)x, (int16_t)y, (int16_t)w, v); return;
        case N0_CAJA_CARTELA:
            for (int32_t k = -1; k <= 1; k++) n0_patio_rombo(l, x + w / 2 + k * 16, y, 4 - abs32(k), 4 - abs32(k), v);
            return;
        case N0_CAJA_LOSA: n0_menhir_picado(l, (int16_t)x0, (int16_t)y, (int16_t)n, v); return;
        default: caja(l, x0, y, n, 1, v);
    }
}

// Los recordatorios dentro del hueco, con la letra más grande con la que quepan todos. Si no caben
// ni con la de las listas, los que quepan y cuántos más hay. Devuelve hasta dónde llega.
static int32_t recordatorios(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t y, int32_t w, int32_t h, bool centro, bool en_medio, uint8_t v) {
    const n0_fuente_t *F[] = {a->m->f_aviso ? a->m->f_aviso : a->m->f_titulo, a->m->f_titulo, fuerte(a), dato(a)}, *fp = dato(a);
    int k = 0, van = a->n;
    int32_t alto;
    for (;;) {
        alto = van < a->total ? AIRE + fp->alto_linea : 0;
        for (int i = 0; i < van; i++)
            alto += (i ? AIRE : 0) + (con_hora(a, i) ? fp->alto_linea + 2 : 0) + parrafo(NULL, F[k], a->q[i].texto, 0, 0, w, false, v);
        if (alto <= h) break;
        if (k < 2) k++;
        else if (van > 3) van--;
        else if (k < 3) k++;
        else if (van > 1) van--;
        else break;
    }
    if (en_medio && alto < h) y += (h - alto) / 2;
    for (int i = 0; i < van; i++) {
        if (i) {
            separa(l, a, x, y + AIRE / 2 - 1, w, centro, v);
            y += AIRE;
        }
        if (con_hora(a, i)) {
            n0_texto_pintar(l, fp, (int16_t)(centro ? x + (w - n0_texto_ancho(fp, a->q[i].hora)) / 2 : x), (int16_t)(y + fp->ascenso), a->q[i].hora, v);
            y += fp->alto_linea + 2;
        }
        y += parrafo(l, F[k], a->q[i].texto, x, y, w, centro, v);
    }
    if (van < a->total) {
        char t[24];
        snprintf(t, sizeof(t), "y %d más", a->total - van);
        n0_texto_pintar(l, fp, (int16_t)(centro ? x + (w - n0_texto_ancho(fp, t)) / 2 : x), (int16_t)(y + AIRE - 8 + fp->ascenso), t, v);
        y += AIRE + fp->alto_linea;
    }
    return y;
}

// Abajo, cómo se quita. Apagado no se quita con una tecla: se dice que está apagado, en negativo.
static void pie(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t base, bool centro, uint8_t v) {
    const n0_fuente_t *f = a->apagado ? fuerte(a) : dato(a);
    const char *t = a->apagado ? "Apagado" : "Pulsa cualquier botón";
    const int32_t w = n0_texto_ancho(f, t), alto = n0_texto_subida(f, "A");
    if (centro) x -= w / 2;
    else if (a->apagado) x += 16;
    if (a->apagado) {
        const bool recta = a->m->cajas == N0_CAJA_VENTANA || a->m->cajas == N0_CAJA_RAYA || a->m->cajas == N0_CAJA_BISEL;
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(x - 16), (int16_t)(base - alto - 9), (int16_t)(w + 32), (int16_t)(alto + 18)}, recta ? 0 : 12, v);
    }
    n0_texto_pintar(l, f, (int16_t)x, (int16_t)base, t, a->apagado ? (uint8_t)!v : v);
}

// `k` es la estampa; con CARTEL, lo que se queda puesto.
enum { CARTEL = 99 };

// --- La campana ------------------------------------------------------------------

// ¿Está este punto en la campana? El origen es de donde cuelga, y mide mil de alto. El badajo
// va por su cuenta, que siempre llega tarde.
static bool en_campana(int32_t x, int32_t y, int32_t badajo) {
    const int32_t ax = abs32(x);
    if (y < 0) return false;
    if (y < 130) return ax <= 75;
    if (y < 420) return ax * ax + (430 - y) * (430 - y) <= 300 * 300;
    if (y < 740) return ax <= 300 + (y - 420) * (y - 420) / 850;
    if (y < 830) return ax <= 500;
    const int32_t bx = x - badajo;
    return y >= 860 && y <= 1000 && bx * bx + (y - 860) * (y - 860) <= 140 * 140;
}
// A celdas de `c` puntos y con `n` de alto, empezando en `y0` y girada sobre su centro.
static void campana(n0_lienzo_t *l, int32_t cx, int32_t y0, int32_t c, int32_t n, int32_t giro, uint8_t v) {
    const int32_t s = seno(giro), q = coseno(giro);
    for (int32_t j = -n / 4; j <= n + n / 4; j++)
        for (int32_t i = -n; i <= n; i++) {
            const int32_t x = i * 1000 / n, y = (2 * j + 1) * 500 / n - 500;
            if (en_campana((x * q + y * s) / 1000, (y * q - x * s) / 1000 + 500, giro / 2)) caja(l, cx + i * c - c / 2, y0 + j * c, c, c, v);
        }
}
// La misma, pero de píxeles gordos: girada a tan pocas celdas se deshace, así que no gira, se
// inclina fila a fila, y las líneas de abajo siguen siendo rectas. El badajo va al otro lado.
static void campana_gorda(n0_lienzo_t *l, int32_t cx, int32_t y0, int32_t c, int32_t n, int32_t sesgo, uint8_t v) {
    for (int32_t j = 0; j < n; j++) {
        const int32_t dx = (2 * j - n) * sesgo / 2000;
        for (int32_t i = -n; i <= n; i++)
            if (en_campana(i * 1000 / n, (2 * j + 1) * 500 / n, -sesgo / 2)) caja(l, cx + (i + dx) * c - c / 2, y0 + j * c, c, c, v);
    }
}
// Lo que suena, a celdas: `n` arcos a un lado (-1 o 1).
static void ondas(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t c, int32_t r0, int32_t n, int32_t lado, uint8_t v) {
    const int32_t R = r0 + n * 4;
    for (int32_t j = -R; j <= R; j++)
        for (int32_t i = 1; i <= R; i++) {
            const int32_t d = i * i + j * j;
            if (abs32(j) * 10 > i * 7) continue;
            for (int32_t k = 0; k < n; k++) {
                const int32_t r = r0 + k * 4;
                if (d >= r * r && d < (r + 1) * (r + 1) + 2) caja(l, cx + lado * i * c - c / 2, cy + j * c - c / 2, c, c, v);
            }
        }
}

// --- nitr0S: una campana de píxeles, que da la vuelta a la pantalla a cada golpe ---------------

static void de_nitros(n0_lienzo_t *l, const aviso_t *a, int k) {
    static const int16_t C[6] = {7, 11, 14, 17, 20, 17};
    if (k < 6) {
        const int32_t c = C[k], sesgo = k == 0 ? 0 : k & 1 ? -380 : 380, y0 = CY - 10 * c;
        todo(l, NEGRO);
        campana_gorda(l, CX, y0, c, 20, sesgo, BLANCO);
        if (k) {
            ondas(l, CX, CY, c, 14, 2, 1, BLANCO);
            ondas(l, CX, CY, c, 14, 2, -1, BLANCO);
        }
        if (k & 1) del_reves(l);
        return;
    }
    const n0_fuente_t *fp = dato(a);
    todo(l, NEGRO);
    hora_grande(l, a, 24, 128, BLANCO);
    // La sombra dura de las tarjetas, que sobre negro es blanca.
    mordida(l, 34, 246, 424, 470, 8, BLANCO);
    mordida(l, 20, 232, 432, 478, 8, NEGRO);
    mordida(l, 24, 236, 424, 470, 8, BLANCO);
    const char *t = a->total > 1 ? "RECORDATORIOS" : "RECORDATORIO";
    const int32_t w = n0_texto_ancho(fp, t);
    mordida(l, 44, 258, w + 40, 32, 4, NEGRO);
    caja(l, 54, 269, 10, 10, BLANCO);
    n0_texto_pintar(l, fp, 74, (int16_t)base_en(fp, 274), t, BLANCO);
    // Si queda sitio, la campana va en la esquina de la tarjeta; si no, arriba.
    if (recordatorios(l, a, 44, 318, 384, 366, false, false, NEGRO) < 540) {
        campana_gorda(l, 362, 566, 6, 20, -380, NEGRO);
        ondas(l, 362, 620, 6, 16, 1, -1, NEGRO);
    } else campana_gorda(l, 404, 88, 4, 20, -380, BLANCO);
    pie(l, a, 24, H - 34, false, BLANCO);
    if (k == 6) del_reves(l);
}

// --- Limpio: su marca, que crece hasta ser la pantalla ----------------------------------------

static void de_limpio(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { X = 30, HORA = 632 };
    todo(l, BLANCO);
    if (k >= 6) {
        caja(l, X, 44, 64, 8, NEGRO);
        n0_texto_pintar(l, fuerte(a), X, 92, a->que, NEGRO);
        recordatorios(l, a, X, 122, W - 2 * X, 410, false, false, NEGRO);
        hora_grande(l, a, X - 4, HORA, NEGRO);
        pie(l, a, X, H - 42, false, NEGRO);
        if (k == 6) del_reves(l);
        return;
    }
    static const int16_t Q[6][4] = {{X, 44, 64, 8}, {0, 44, W, 240}, {0, 0, W, H}, {0, 0, 0, 0}, {0, CY, W, CY}, {0, 0, W, CY}};
    caja(l, Q[k][0], Q[k][1], Q[k][2], Q[k][3], NEGRO);
    if (k >= 2) hora_grande(l, a, X - 4, HORA, k == 2 || k == 4 ? BLANCO : NEGRO);
}

// --- Papel: el periódico que viene girando, y la primera plana ---------------------------------

// ¿Hay tinta de `s` en (x, y), con el texto empezando en cero y la línea base en cero?
static bool en_texto(const n0_fuente_t *f, const char *s, int32_t x, int32_t y) {
    uint32_t cp;
    for (int n; x >= -8 && (n = n0_utf8(s, &cp)) > 0; s += n)
        for (int i = 0; i < f->n_glifos; i++) {
            const n0_glifo_t *g = &f->glifos[i];
            if (g->cp != cp) continue;
            const int32_t u = x - g->xoff, w = y - g->yo;
            if (u >= 0 && w >= 0 && u < g->w && w < g->h && (f->bits[g->off + (uint32_t)(w * ((g->w + 7) / 8) + u / 8)] >> (7 - u % 8) & 1)) return true;
            x -= g->avance;
            break;
        }
    return false;
}
// La plana, punto a punto, para poder girarla.
static bool plana(const aviso_t *a, int32_t x, int32_t y, int32_t ancho_hora) {
    if (x < 6 || y < 6 || x >= W - 6 || y >= H - 6) return true;
    if (x < 28 || x >= W - 28) return false;
    if ((y >= 34 && y < 40) || y == 44 || y == 218 || (y >= 222 && y < 226) || y == 262) return true;
    if (y > 56 && y < 210) {
        const n0_fuente_t *f = a->m->f_contador;
        const int32_t base = 128 + n0_texto_subida(f, "0") / 2, x0 = CX - ancho_hora / 2;
        const char h[3] = {a->hora[0], a->hora[1], 0}, m[3] = {a->hora[3], a->hora[4], 0};
        const int32_t wh = n0_texto_ancho(f, h);
        const int32_t dx = x - x0 - wh - 16, dy = abs32(y - 128) - 20;
        return en_texto(f, h, x - x0, y - base) || en_texto(f, m, x - x0 - wh - 34, y - base) || dx * dx + dy * dy < 49;
    }
    if (y >= 292 && y < 450) return (y - 292) % 54 < 36 && x < W - 28 - ((y - 292) / 54 == 2 ? 150 : 20 * ((y - 292) / 54));
    if (y >= 480 && y < H - 40) return abs32(x - CX) > 10 && (y - 480) % 12 < 3;
    return false;
}

static void de_papel(n0_lienzo_t *l, const aviso_t *a, int k) {
    if (k < 7) {
        static const int16_t VA[7][2] = {{3150, 260}, {2150, 420}, {1350, 600}, {750, 760}, {350, 900}, {110, 1020}, {-50, 1100}};
        const int32_t s = seno(VA[k][0]), c = coseno(VA[k][0]), e = VA[k][1], w = hora_grande(NULL, a, 0, 0, NEGRO);
        todo(l, NEGRO);
        for (int32_t j = 0; j < H; j++)
            for (int32_t i = 0; i < W; i++) {
                const int32_t u = i - CX, t = j - CY, x = (u * c + t * s) / e + CX, y = (t * c - u * s) / e + CY;
                if (x >= 0 && y >= 0 && x < W && y < H && !plana(a, x, y, w)) p(l, i, j, BLANCO);
            }
        return;
    }
    enum { X = 28 };
    const n0_fuente_t *fp = dato(a);
    todo(l, BLANCO);
    // La cabecera del periódico es la hora.
    caja(l, X, 34, W - 2 * X, 6, NEGRO);
    caja(l, X, 44, W - 2 * X, 1, NEGRO);
    hora_en_medio(l, a, CX, 128, NEGRO);
    caja(l, X, 218, W - 2 * X, 1, NEGRO);
    caja(l, X, 222, W - 2 * X, 4, NEGRO);
    n0_texto_pintar(l, fp, X, (int16_t)base_en(fp, 244), "Última hora", NEGRO);
    n0_texto_pintar(l, fp, (int16_t)(W - X - n0_texto_ancho(fp, a->que)), (int16_t)base_en(fp, 244), a->que, NEGRO);
    caja(l, X, 262, W - 2 * X, 1, NEGRO);
    // Con dos o tres, la noticia del día y debajo las otras, en columnas.
    const bool columnas = a->total == a->n && (a->n == 2 || a->n == 3);
    aviso_t una = *a;
    if (columnas) una.n = una.total = 1;
    int32_t y = recordatorios(l, &una, X, 286, W - 2 * X, columnas ? 236 : 430, false, false, NEGRO) + 14;
    if (columnas) {
        const int32_t cuantas = a->n - 1, w = (W - 2 * X - 24 * (cuantas - 1)) / cuantas;
        caja(l, X, y, W - 2 * X, 3, NEGRO);
        for (int32_t i = 0; i < cuantas; i++) {
            aviso_t otra = *a;
            otra.q = &a->q[i + 1];
            otra.n = otra.total = 1;
            const n0_maqueta_t *m = a->m;
            n0_maqueta_t menor = *m;
            menor.f_aviso = m->f_titulo;
            otra.m = &menor;
            recordatorios(l, &otra, X + i * (w + 24), y + 20, w, H - 92 - y - 20, false, false, NEGRO);
            if (i) caja(l, X + i * (w + 24) - 12, y + 16, 1, H - 100 - y - 16, NEGRO);
        }
    }
    caja(l, X, H - 74, W - 2 * X, 1, NEGRO);
    pie(l, a, CX, H - 38, true, NEGRO);
}

// --- Clásico: el despertador de 1984, y la ventana que se abre desde él ------------------------

// Un despertador a celdas de `c`, con la hora que es. Mide 25 celdas de alto.
static void despertador(n0_lienzo_t *l, const aviso_t *a, int32_t cx, int32_t cy, int32_t c, int32_t giro, uint8_t v) {
    const int32_t s = seno(giro), q = coseno(giro);
    const int32_t h = (a->hora[0] - '0') * 10 + a->hora[1] - '0', m = (a->hora[3] - '0') * 10 + a->hora[4] - '0';
    const int32_t gm = m * 60, gh = (h % 12) * 300 + m * 5;
    for (int32_t j = -15; j <= 14; j++)
        for (int32_t i = -14; i <= 14; i++) {
            const int32_t x = (i * q + j * s) / 100, y = (j * q - i * s) / 100, ax = abs32(x);  // en décimas de celda
            const int32_t d = x * x + y * y;
            int que = 0;  // 1 tinta, 2 hueco
            const int32_t bx = ax - 66, by = y + 88;
            if (bx * bx + by * by <= 42 * 42 && bx * 66 - by * 88 > -900) que = 1;  // las dos campanas
            if (ax <= 5 && y < -100 && y > -135) que = 1;                          // el martillo
            if (ax <= 24 && y <= -125 && y > -145) que = 1;
            if (abs32(ax - 72 - (y - 80) / 2) <= 12 && y > 70 && y < 122) que = 1;  // las patas
            if (d <= 112 * 112) que = 2;
            if (d <= 104 * 104) que = 1;
            if (d <= 82 * 82) que = 2;
            if (d <= 75 * 75 && d >= 60 * 60 && (ax <= 5 || abs32(y) <= 5)) que = 1;  // las cuatro marcas
            // Las agujas: lo que se aleja de la recta y lo que avanza por ella.
            for (int g = 0; g < 2; g++) {
                const int32_t ag = g ? gm : gh, sx = seno(ag), sy = -coseno(ag), va = (x * sx + y * sy) / 1000, lejos = abs32(x * sy - y * sx) / 1000;
                if (va >= -5 && va <= (g ? 58 : 38) && lejos <= (g ? 5 : 8)) que = 1;
            }
            if (que) caja(l, cx + i * c - c / 2, cy + j * c - c / 2, c, c, que == 1 ? v : (uint8_t)!v);
        }
}

static void ventana_clasica(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t y, int32_t w, int32_t h) {
    const n0_fuente_t *f = fuerte(a);
    caja(l, x + 5, y + 5, w, h, NEGRO);
    caja(l, x, y, w, h, BLANCO);
    marco(l, x, y, w, h, 2, NEGRO);
    for (int32_t k = 0; k < 6; k++) caja(l, x + 6, y + 9 + 4 * k, w - 12, 2, NEGRO);
    const int32_t tw = n0_texto_ancho(f, a->que);
    caja(l, x + (w - tw) / 2 - 10, y + 4, tw + 20, 32, BLANCO);
    centrado(l, f, x + w / 2, base_en(f, y + 20), a->que, NEGRO);
    caja(l, x + 16, y + 6, 28, 28, BLANCO);
    marco(l, x + 20, y + 10, 20, 20, 2, NEGRO);
    caja(l, x, y + 38, w, 2, NEGRO);
}

static void de_clasico(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { VX = 20, VY = 28, VW = 435, VH = 672, RX = VX + 92, RY = VY + 134 };
    todo(l, BLANCO);
    if (k < 5) {
        static const int16_t C[5] = {6, 10, 14, 16, 16}, G[5] = {0, -130, 130, -130, 130};
        despertador(l, a, CX, CY, C[k], G[k], NEGRO);
        for (int32_t s = -1; k && s <= 1; s += 2) ondas(l, CX, CY, C[k], 15, 2, s, NEGRO);
        if (k & 1) del_reves(l);
        return;
    }
    if (k == 5) {  // los marcos que van del icono a su ventana
        for (int32_t i = 0; i < 9; i++) {
            const int32_t e = i * 1000 / 8, x = RX - 60 + (VX - RX + 60) * e / 1000, y = RY - 60 + (VY - RY + 60) * e / 1000;
            marco(l, x, y, 120 + (VW - 120) * e / 1000, 120 + (VH - 120) * e / 1000, 3, NEGRO);
        }
        del_reves(l);
        despertador(l, a, RX, RY, 5, 0, BLANCO);
        return;
    }
    ventana_clasica(l, a, VX, VY, VW, VH);
    despertador(l, a, RX, RY, 5, 0, NEGRO);
    hora_media(l, a, (RX + 62 + VX + VW) / 2 - 4, RY, NEGRO);
    caja(l, VX + 24, VY + 222, VW - 48, 2, NEGRO);
    recordatorios(l, a, VX + 26, VY + 244, VW - 52, a->apagado ? 400 : 330, false, false, NEGRO);
    if (!a->apagado) {  // el botón de siempre, con su doble borde
        const int32_t bx = VX + VW - 176, by = VY + VH - 74;
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(bx - 5), (int16_t)(by - 5), 160, 58}, 14, NEGRO);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(bx - 2), (int16_t)(by - 2), 154, 52}, 12, BLANCO);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)bx, (int16_t)by, 150, 48}, 10, NEGRO);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(bx + 2), (int16_t)(by + 2), 146, 44}, 9, BLANCO);
        centrado(l, fuerte(a), bx + 75, base_en(fuerte(a), by + 24), "Aceptar", NEGRO);
    }
    pie(l, a, CX, H - 40, true, NEGRO);
    if (k == 6) del_reves(l);
}

// --- Cupertino: una cápsula que se abre, y las notificaciones ----------------------------------

// Una bola con la luz por arriba, a puntos: el fondo de pantalla.
static void esfera(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r) {
    static const uint8_t T[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int32_t y = cy - r < 0 ? 0 : cy - r; y < cy + r && y < l->alto; y++)
        for (int32_t x = cx - r < 0 ? 0 : cx - r; x < cx + r && x < l->ancho; x++) {
            const int32_t dx = x - cx, dy = y - cy, d = dx * dx + dy * dy;
            if (d > r * r) continue;
            // Un filo de luz que se apaga hacia dentro, y más arriba que abajo.
            const int32_t borde = (r * r - d) / r, luz = (520 - borde * 5) * (r - dy) / (2 * r);
            if (luz > 0 && luz * 16 / 520 > T[(y >> 1) & 3][(x >> 1) & 3]) p(l, x, y, BLANCO);
        }
}

static void de_cupertino(n0_lienzo_t *l, const aviso_t *a, int k) {
    const n0_fuente_t *fp = dato(a), *ff = fuerte(a);
    todo(l, NEGRO);
    if (k < 6) {
        static const int16_t C[4][3] = {{150, 40, 20}, {300, 74, 37}, {432, 300, 56}, {W, H, 0}};
        if (k < 4) {
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - C[k][0] / 2), (int16_t)(k < 3 ? 26 : 0), C[k][0], C[k][1]}, C[k][2], BLANCO);
            if (k == 1) campana(l, CX, 42, 2, 21, 0, NEGRO);
            if (k == 2) campana(l, CX, 76, 4, 50, 180, NEGRO);
            if (k == 3) campana(l, CX, 200, 4, 100, -200, NEGRO);
            return;
        }
        campana(l, CX, 200, 4, 100, k == 4 ? 200 : -200, BLANCO);
        if (k == 5) del_reves(l);
        return;
    }
    esfera(l, CX, 560, 300);
    centrado(l, ff, CX, 74, a->que, BLANCO);
    hora_en_medio(l, a, CX, 162, BLANCO);
    // De abajo arriba, como llegan. Primero cuántas caben, y luego se pintan.
    enum { X = 16, ANCHO = W - 2 * X, SUELO = 706, TECHO = 262, SEP = 10 };
    const n0_fuente_t *F[] = {a->m->f_aviso, a->m->f_titulo, ff};
    int f = a->n > 1 ? 1 : 0, van = a->n;
    int32_t alto, mas;
    for (;;) {
        alto = 0;
        for (int i = 0; i < van; i++) alto += parrafo(NULL, F[f], a->q[i].texto, 0, 0, ANCHO - 44, false, NEGRO) + 74 + (i ? SEP : 0);
        mas = van < a->total ? 40 : 0;
        if (alto + mas <= SUELO - TECHO) break;
        if (f < 2) f++;
        else if (van > 1) van--;
        else break;
    }
    int32_t y = SUELO - alto - mas;
    if (y < TECHO) y = TECHO;
    for (int i = 0; i < van; i++) {
        const int32_t h = parrafo(NULL, F[f], a->q[i].texto, 0, 0, ANCHO - 44, false, NEGRO) + 74;
        n0_rect_redondo(l, (n0_rect_t){X - 4, (int16_t)(y - 4), ANCHO + 8, (int16_t)(h + 8)}, 30, NEGRO);
        n0_rect_redondo(l, (n0_rect_t){X, (int16_t)y, ANCHO, (int16_t)h}, 26, BLANCO);
        n0_rect_redondo(l, (n0_rect_t){X + 20, (int16_t)(y + 16), 32, 32}, 9, NEGRO);
        campana(l, X + 36, y + 21, 1, 22, 0, BLANCO);
        n0_texto_pintar(l, fp, X + 62, (int16_t)base_en(fp, y + 32), "Recordatorios", NEGRO);
        n0_texto_pintar(l, fp, (int16_t)(X + ANCHO - 22 - n0_texto_ancho(fp, a->q[i].hora)), (int16_t)base_en(fp, y + 32), a->q[i].hora, NEGRO);
        parrafo(l, F[f], a->q[i].texto, X + 22, y + 58, ANCHO - 44, false, NEGRO);
        y += h + SEP;
    }
    if (mas) {
        char t[24];
        snprintf(t, sizeof(t), "y %d más", a->total - van);
        const int32_t w = n0_texto_ancho(fp, t) + 32;
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - w / 2), (int16_t)y, (int16_t)w, 32}, 16, BLANCO);
        centrado(l, fp, CX, base_en(fp, y + 16), t, NEGRO);
    }
    caja(l, 0, SUELO + 12, W, H - SUELO - 12, NEGRO);
    pie(l, a, CX, H - 46, true, BLANCO);
    n0_rect_redondo(l, (n0_rect_t){CX - 70, H - 18, 140, 6}, 3, BLANCO);
}

// --- Windows 95: el aviso que deja un rastro de ventanas ---------------------------------------

static void ventana_95(n0_lienzo_t *l, const aviso_t *a, int32_t x, int32_t y, int32_t w, int32_t h) {
    const n0_fuente_t *f = fuerte(a);
    caja(l, x, y, w, h, NEGRO);
    caja(l, x + 1, y + 1, w - 3, h - 3, BLANCO);
    caja(l, x + 5, y + 5, w - 11, 32, NEGRO);
    if (w > 200) n0_texto_pintar(l, f, (int16_t)(x + 14), (int16_t)base_en(f, y + 21), a->que, BLANCO);
    caja(l, x + w - 34, y + 10, 22, 22, BLANCO);
    for (int32_t k = 0; k < 10; k++) {
        caja(l, x + w - 29 + k, y + 16 + k, 3, 1, NEGRO);
        caja(l, x + w - 20 - k, y + 16 + k, 3, 1, NEGRO);
    }
}
static void barra_de_tareas(n0_lienzo_t *l, const aviso_t *a) {
    enum { ALTO = 50 };
    const n0_fuente_t *f = fuerte(a), *fp = dato(a);
    const int32_t y = H - ALTO, wi = n0_texto_ancho(f, "Inicio") + 28, wh = n0_texto_ancho(fp, a->hora) + 24;
    caja(l, 0, y, W, ALTO, BLANCO);
    caja(l, 0, y, W, 2, NEGRO);
    caja(l, 8, y + 8, wi, 36, NEGRO);
    caja(l, 9, y + 9, wi - 3, 33, BLANCO);
    centrado(l, f, 8 + wi / 2, base_en(f, y + 25), "Inicio", NEGRO);
    marco(l, W - 8 - wh, y + 8, wh, 36, 1, NEGRO);
    centrado(l, fp, W - 8 - wh / 2, base_en(fp, y + 26), a->hora, NEGRO);
}
static void escritorio(n0_lienzo_t *l) {
    todo(l, BLANCO);
    for (int32_t y = 0; y < H; y += 2)
        for (int32_t x = y & 2 ? 2 : 0; x < W; x += 4) p(l, x, y, NEGRO);
}

static void de_noventa_y_cinco(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { VX = 40, VY = 104, VW = 412, VH = 586 };
    escritorio(l);
    if (k < 7) {
        // Rebota por la pantalla y no se borra: cada vuelta hay más.
        static const uint8_t HASTA[7] = {1, 5, 12, 22, 36, 54, 80};
        int32_t x = 40, y = 40, dx = 27, dy = 31;
        for (int i = 0; i < HASTA[k]; i++) {
            ventana_95(l, a, x, y, 296, 150);
            campana(l, x + 50, y + 62, 3, 20, 0, NEGRO);
            hora_media(l, a, x + 188, y + 93, NEGRO);
            x += dx;
            y += dy;
            if (x < -40 || x > W - 200) { dx = -dx; x += 2 * dx; }
            if (y < -20 || y > H - 170) { dy = -dy; y += 2 * dy + 9; }
        }
        if (k & 1) del_reves(l);
        return;
    }
    for (int32_t i = 4; i > 0; i--) ventana_95(l, a, VX - i * 9, VY - i * 24, VW, VH);
    ventana_95(l, a, VX, VY, VW, VH);
    campana(l, VX + 84, VY + 66, 5, 20, 0, NEGRO);
    hora_media(l, a, VX + 268, VY + 118, NEGRO);
    caja(l, VX + 24, VY + 192, VW - 50, 1, NEGRO);
    recordatorios(l, a, VX + 26, VY + 212, VW - 54, a->apagado ? 340 : 280, false, false, NEGRO);
    if (!a->apagado) {
        const int32_t bx = VX + VW / 2 - 84, by = VY + VH - 74;
        caja(l, bx, by, 166, 48, NEGRO);
        caja(l, bx + 2, by + 2, 161, 43, BLANCO);
        marco(l, bx + 7, by + 7, 150, 32, 1, NEGRO);
        centrado(l, fuerte(a), bx + 82, base_en(fuerte(a), by + 23), "Aceptar", NEGRO);
    }
    barra_de_tareas(l, a);
    const n0_fuente_t *f = a->apagado ? fuerte(a) : dato(a);
    const int32_t w = n0_texto_ancho(f, a->apagado ? "Apagado" : "Pulsa cualquier botón") + 44;
    caja(l, CX - w / 2, H - 98, w, 36, NEGRO);
    caja(l, CX - w / 2 + 1, H - 97, w - 3, 33, BLANCO);
    pie(l, a, CX, base_en(f, H - 81), true, NEGRO);
}

// --- Outer Wilds: el sol se hincha, se encoge y estalla. Y otra vez la hoguera ------------------

// Un sol con el borde vivo: las llamas cambian con la semilla.
static void sol(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t llama, int32_t semilla, uint8_t v) {
    disco(l, cx, cy, r, v);
    for (int32_t g = 0; g < 3600; g += 2) {
        const int32_t o = 3000 - abs32(seno(g * 11 + semilla)) - abs32(seno(g * 17 + semilla * 2)) - abs32(seno(g * 29));
        const int32_t s = seno(g), c = coseno(g), q = r + llama * o / 3000;
        for (int32_t k = r - 3; k <= q; k++) caja(l, cx + k * s / 1000, cy - k * c / 1000, 2, 2, v);
    }
}
static void rayos(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t n, int32_t r0, int32_t r1, int32_t g, uint8_t v) {
    for (int32_t k = 0; k < n; k++) {
        const int32_t s = seno(k * 3600 / n + 40), c = coseno(k * 3600 / n + 40), corto = dado((uint32_t)k + 9) % 5 * (uint32_t)(r1 - r0) / 9;
        raya(l, cx + r0 * s / 1000, cy - r0 * c / 1000, cx + (r1 - corto) * s / 1000, cy - (r1 - corto) * c / 1000, g, v);
    }
}

static void de_hoguera(n0_lienzo_t *l, const aviso_t *a, int k) {
    todo(l, NEGRO);
    switch (k) {
        case 0:
            n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 22, BLANCO);
            n0_cielo_sistema(l, CX, CY, 900, 3, NULL, 0, BLANCO);
            return;
        case 1:
            n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 22, BLANCO);
            n0_cielo_sistema(l, CX, CY, 900, 3, NULL, 0, BLANCO);
            sol(l, CX, CY, 146, 24, 0, NEGRO);
            sol(l, CX, CY, 138, 24, 0, BLANCO);
            return;
        case 2:
            sol(l, CX, CY, 330, 60, 500, BLANCO);
            return;
        case 3:  // todo se le viene encima
            rayos(l, CX, CY, 40, 60, 420, 2, BLANCO);
            disco(l, CX, CY, 13, BLANCO);
            return;
        case 4:
            todo(l, BLANCO);
            rayos(l, CX, CY, 28, 90, 520, 6, NEGRO);
            return;
        case 5:
            aro(l, CX, CY, 440, 330, BLANCO);
            aro(l, CX, CY, 300, 250, BLANCO);
            aro(l, CX, CY, 214, 196, BLANCO);
            disco(l, CX, CY, 8, BLANCO);
            return;
        case 6:
            aro(l, CX, CY, 470, 436, NEGRO);
            del_reves(l);
            n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 22, NEGRO);
            sol(l, CX, 100, 226, 26, 900, NEGRO);
            return;
        default: break;
    }
    enum { SOL = 100, SUELO = H - 56 };
    n0_cielo_campamento(l, 380, SUELO, 3, BLANCO);
    n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, 380}, 5, BLANCO);
    sol(l, CX, SOL, 234, 26, 900, NEGRO);
    sol(l, CX, SOL, 226, 26, 900, BLANCO);
    centrado(l, fuerte(a), CX, 58, a->que, NEGRO);
    hora_en_medio(l, a, CX, 142, NEGRO);
    // Detrás del texto, el cielo se queda sin estrellas.
    caja(l, 16, 368, W - 32, 252, NEGRO);
    recordatorios(l, a, 20, 366, W - 40, 256, true, true, BLANCO);
    caja(l, 0, SUELO, W, H - SUELO, NEGRO);
    pie(l, a, CX, H - 22, true, BLANCO);
}

// --- Abisal: la ballena salta en mitad de la noche ---------------------------------------------

// Lo que salta: gotas en abanico desde (cx, agua).
static void gotas(n0_lienzo_t *l, int32_t cx, int32_t agua, int32_t alto, int32_t n, uint8_t v) {
    for (int32_t k = 0; k < n; k++) {
        const uint32_t d = dado((uint32_t)k + 40);
        const int32_t g = (int32_t)(d % 1500u) - 750, r = alto * (300 + (int32_t)((d >> 11) % 700u)) / 1000;
        disco(l, cx + r * seno(g) / 1000, agua - r * coseno(g) / 1000, 2 + (int32_t)((d >> 21) % 7u) * (alto * 12 / 10 - r) / alto, v);
    }
}
// La espuma: una fila de borbotones a la altura del agua.
static void espuma(n0_lienzo_t *l, int32_t cx, int32_t agua, int32_t ancho, int32_t alto, uint8_t v) {
    for (int32_t k = -12; k <= 12; k++) {
        const int32_t r = (8 + (int32_t)(dado((uint32_t)(k + 60)) % 14u)) * alto / 40 * (16 - abs32(k)) / 16;
        disco(l, cx + k * ancho / 24, agua - r / 3, r, v);
    }
}
// Ondas en el agua, vistas de lado: elipses aplastadas.
static void corros(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t n, uint8_t v) {
    for (int32_t k = 0; k < n; k++) {
        const int32_t a = r - k * 46;
        if (a < 12) return;
        for (int32_t g = 0; g < 3600; g += 4) caja(l, cx + a * seno(g) / 1000, cy + a * coseno(g) / 5000, 2, 2, v);
    }
}

static void de_mar(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { AGUA = 520, MAR = 300 };
    todo(l, NEGRO);
    if (k < 7) {
        const int32_t cx = 262;
        n0_mar_via_lactea(l, AGUA - 24, 250, BLANCO);
        switch (k) {
            case 0: corros(l, cx, AGUA + 60, 190, 4, BLANCO); break;
            case 1: n0_mar_salta(l, cx, AGUA - 70, 850, AGUA, BLANCO); break;
            case 2: n0_mar_salta(l, cx - 10, AGUA - 240, 780, AGUA, BLANCO); break;
            case 3: n0_mar_salta(l, cx - 40, AGUA - 190, 560, AGUA, BLANCO); break;
            case 4: n0_mar_salta(l, cx - 60, AGUA - 84, 260, AGUA, BLANCO); break;
            default: break;
        }
        caja(l, 0, AGUA, W, H - AGUA, NEGRO);
        if (k == 0) corros(l, cx, AGUA + 60, 190, 4, BLANCO);
        n0_mar_ola(l, 0, AGUA, W, 3, BLANCO);
        if (k >= 1 && k <= 4) {
            espuma(l, cx - (k == 4 ? 90 : 0), AGUA + 6, k == 1 ? 260 : 380, k == 1 ? 24 : 34, BLANCO);
            corros(l, cx, AGUA + 70, 150 + 60 * k, 3 + k / 2, BLANCO);
            gotas(l, cx, AGUA, 90 + 70 * k, 14 + 6 * k, BLANCO);
        }
        if (k == 5) {  // cae, y lo levanta todo
            caja(l, 0, AGUA - 40, W, H, BLANCO);
            espuma(l, 200, AGUA - 40, 520, 150, BLANCO);
            espuma(l, 200, AGUA - 150, 320, 130, BLANCO);
            gotas(l, 200, AGUA - 60, 500, 90, BLANCO);
        }
        if (k == 6) corros(l, 200, AGUA + 110, 330, 7, BLANCO);
        if (k == 2 || k == 4) del_reves(l);  // un relámpago
        return;
    }
    n0_mar_via_lactea(l, MAR - 16, 150, BLANCO);
    const int32_t hw = hora_grande(NULL, a, 0, 0, BLANCO);
    n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - hw / 2 - 24), 96, (int16_t)(hw + 48), 148}, 70, NEGRO);
    centrado(l, fuerte(a), CX, 76, a->que, BLANCO);
    hora_en_medio(l, a, CX, 170, BLANCO);
    // La hora, en el agua: del revés, a trozos y cada vez más rota. Con varios, ese sitio es suyo.
    const bool refleja = a->n == 1;
    for (int32_t j = 0; refleja && j < 46; j++) {
        if (j % 5 > 3 - j / 16) continue;
        const int32_t dx = seno(j * 420) * (2 + j / 7) / 1000;
        for (int32_t x = 30; x < W - 30; x++)
            if (n0_leer(l, (int16_t)x, (int16_t)(222 - j * 2)) == BLANCO) p(l, x + dx, MAR + 12 + j, BLANCO);
    }
    n0_mar_ola(l, 0, MAR, W, 3, BLANCO);
    recordatorios(l, a, 24, MAR + (refleja ? 74 : 26), W - 48, refleja ? 200 : 250, true, true, BLANCO);
    n0_mar_pasa(l, 588, H - 60, BLANCO);
    caja(l, 0, H - 56, W, 56, NEGRO);
    pie(l, a, CX, H - 24, true, BLANCO);
}

// --- Vinilo: el disco sale de su funda y se pone a girar ---------------------------------------

// La funda, desde `y`, con su muesca para el dedo.
static void funda(n0_lienzo_t *l, int32_t y) {
    if (y >= H) return;
    const uint8_t v = BLANCO;
    for (int32_t j = y < 0 ? 0 : y; j < H; j++) {
        const int32_t d = j - y;
        if (d >= 46) { caja(l, 0, j, W, H - j, v); break; }
        int32_t m = 0;
        while (m < 74 && m * m * 46 * 46 + d * d * 74 * 74 <= 74 * 74 * 46 * 46) m++;
        caja(l, 0, j, CX - m, 1, v);
        caja(l, CX + m, j, W, 1, v);
        caja(l, CX - m - 3, j, 4, 1, NEGRO);
        caja(l, CX + m, j, 4, 1, NEGRO);
    }
    caja(l, 0, y, CX - 74, 4, NEGRO);
    caja(l, CX + 74, y, W, 4, NEGRO);
    caja(l, CX - 60, y + 44, 120, 3, NEGRO);
}
static void el_disco(n0_lienzo_t *l, int32_t cy, int32_t r, int32_t rg, int32_t giro) {
    n0_surcos_disco(l, CX, cy, r, rg, seno(giro) / 10, -coseno(giro) / 10, NEGRO);
    n0_surcos_hilo(l, CX, cy, rg - 7, NEGRO);
}

static void de_vinilo(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { R = 226, G = 124, DISCO = 250, BOCA = 392 };
    todo(l, BLANCO);
    if (k < 7) {
        static const int16_t D[7] = {640, 470, CY, CY, CY, CY, 330}, B[7] = {452, 520, 700, H, H, H, 560};
        const int32_t r = k >= 3 && k <= 5 ? 330 : R, g = r == R ? G : 150;
        el_disco(l, D[k], r, g, 550 + k * 610);
        disco(l, CX, D[k], 8, NEGRO);
        if (r != R) {  // una marca en la galleta, que es lo que se ve girar
            const int32_t w = k * 1150;
            disco(l, CX + 100 * seno(w) / 1000, CY - 100 * coseno(w) / 1000, 24, NEGRO);
        }
        funda(l, B[k]);
        if (k == 3 || k == 5) del_reves(l);
        return;
    }
    // La luz da una vuelta a la hora.
    const int32_t giro = 550 + ((a->hora[3] - '0') * 10 + a->hora[4] - '0') * 60;
    el_disco(l, DISCO, R, G, giro);
    hora_media(l, a, CX, DISCO, NEGRO);
    disco(l, CX, DISCO + 66, 7, NEGRO);
    centrado(l, dato(a), CX, DISCO - 60, a->que, NEGRO);
    funda(l, BOCA);
    recordatorios(l, a, 28, BOCA + 64, W - 56, 246, false, false, NEGRO);
    n0_surcos_onda(l, (n0_rect_t){28, H - 82, W - 56, 24}, 1000, NEGRO);
    pie(l, a, 28, H - 24, false, NEGRO);
}

// --- Alhambra: un farol se enciende y llena la pared de estrellas -------------------------------

static void cadena(n0_lienzo_t *l, int32_t x, int32_t y0, int32_t y1, uint8_t v) {
    for (int32_t y = y0; y < y1; y += 5) caja(l, x - 1, y, 2, 3, v);
}

static void de_alhambra(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { SX = CX, SY = 246, SR = 232 };
    const n0_rect_t entera = {0, 0, W, H};
    todo(l, NEGRO);
    if (k < 7) {
        static const int16_t R[4] = {0, 150, 330, 0};
        if (k >= 1) n0_patio_azulejos(l, entera, 48, SX, SY, k < 3 ? R[k] : 0, BLANCO);
        if (k == 3 || k == 5) del_reves(l);
        if (k <= 2) {
            if (k) disco(l, SX, SY, 84, BLANCO);
            cadena(l, SX, 0, SY - 56, k ? NEGRO : BLANCO);
            n0_patio_farol_cerca(l, SX, SY - 54, k ? NEGRO : BLANCO);
        }
        if (k >= 4) {
            static const int16_t E[3][2] = {{110, 0}, {180, 225}, {SR, 0}};
            const uint8_t v = k == 5 ? NEGRO : BLANCO;
            n0_patio_estrella(l, SX, SY, E[k - 4][0] + 10, E[k - 4][1], !v);
            n0_patio_estrella(l, SX, SY, E[k - 4][0], E[k - 4][1], v);
            for (int32_t j = E[k - 4][0] - 12; j > 20; j -= 44) {
                n0_patio_estrella(l, SX, SY, j, E[k - 4][1], !v);
                n0_patio_estrella(l, SX, SY, j - 4, E[k - 4][1], v);
            }
        }
        return;
    }
    n0_patio_azulejos(l, entera, 48, SX, SY, 0, BLANCO);
    // La estrella de ocho, con la hora dentro y el farol en la punta de arriba.
    n0_patio_estrella(l, SX, SY, SR + 8, 0, NEGRO);
    n0_patio_estrella(l, SX, SY, SR, 0, BLANCO);
    n0_patio_estrella(l, SX, SY, SR - 10, 0, NEGRO);
    n0_patio_estrella(l, SX, SY, SR - 12, 0, BLANCO);
    cadena(l, SX, 30, 66, NEGRO);
    n0_patio_farol(l, SX, 66, NEGRO);
    hora_en_medio(l, a, SX, SY, NEGRO);
    n0_patio_cenefa(l, SX - 100, SY + 78, 200, NEGRO);
    centrado(l, dato(a), SX, SY + 114, a->que, NEGRO);
    const n0_rect_t c = {22, 484, W - 44, H - 484 - 22};
    n0_patio_cartela(l, (n0_rect_t){(int16_t)(c.x - 6), (int16_t)(c.y - 6), (int16_t)(c.w + 12), (int16_t)(c.h + 12)}, NEGRO);
    n0_patio_cartela(l, c, BLANCO);
    recordatorios(l, a, c.x + 22, c.y + 18, c.w - 44, c.h - 74, true, true, NEGRO);
    pie(l, a, CX, c.y + c.h - 24, true, NEGRO);
}

// --- Menhir: la luna despierta la piedra -------------------------------------------------------

// Un prado: matas que suben desde `y` y se mueven con la semilla.
static void hierba(n0_lienzo_t *l, int32_t y, uint32_t semilla, uint8_t v) {
    for (int32_t x = 0; x < W; x += 5) {
        const uint32_t d = dado((uint32_t)x + semilla);
        const int32_t h = 8 + (int32_t)(d % 26u), dobla = (int32_t)((d >> 8) % 11u) - 3;
        for (int32_t j = 0; j < h; j++) caja(l, x + dobla * j * j / (h * h), y - j, j < h / 2 ? 3 : 2, 1, v);
    }
}
// Una piedra hincada que no cabe en la pantalla, con el canto a golpes.
static void piedra(n0_lienzo_t *l, int32_t y) {
    static const int16_t IZQ[7][2] = {{0, 236}, {16, 168}, {52, 96}, {116, 44}, {214, 20}, {380, 12}, {760, 6}};
    static const int16_t DER[7][2] = {{0, 262}, {10, 330}, {44, 396}, {108, 440}, {200, 460}, {380, 468}, {760, 474}};
    int k = 0, q = 0;
    for (int32_t j = 0; y + j < H; j++) {
        while (k < 5 && j > IZQ[k + 1][0]) k++;
        while (q < 5 && j > DER[q + 1][0]) q++;
        const int32_t m = j / 9, golpe = (int32_t)(dado((uint32_t)m) % 5u), otro = (int32_t)(dado((uint32_t)m + 900) % 6u);
        const int32_t a = IZQ[k][1] + (IZQ[k + 1][1] - IZQ[k][1]) * (j - IZQ[k][0]) / (IZQ[k + 1][0] - IZQ[k][0]) + golpe;
        const int32_t b = DER[q][1] + (DER[q + 1][1] - DER[q][1]) * (j - DER[q][0]) / (DER[q + 1][0] - DER[q][0]) - otro;
        caja(l, a - 8, y + j, b - a + 16, 1, NEGRO);
        caja(l, a, y + j, b - a, 1, BLANCO);
        // La cara que no mira a la luna, más oscura cuanto más al borde.
        for (int32_t x = b - 40; j > 24 && x < b; x++)
            if (j % 5 < 2 && dado((uint32_t)((j / 5) * 512 + x / 2)) % 260u < (uint32_t)(x - b + 40)) p(l, x, y + j, NEGRO);
    }
    caja(l, 236, y - 8, 26, 8, NEGRO);
}

static void de_menhir(n0_lienzo_t *l, const aviso_t *a, int k) {
    enum { PIEDRA = 66, PRADO = H - 58 };
    if (k < 4) {
        n0_menhir_noche(l);
        if (k) {
            static const int16_t R[4] = {0, 160, 340, 620};
            todo(l, NEGRO);
            n0_menhir_cazoleta(l, CX, 300, R[k], 52, 22, BLANCO);
            hierba(l, H - 1, (uint32_t)k, BLANCO);
        }
        if (k == 1 || k == 3) del_reves(l);
        return;
    }
    todo(l, NEGRO);
    if (k < 6) {
        n0_menhir_cazoleta(l, CX, 300, 620, 52, 22, BLANCO);
        piedra(l, k == 4 ? 470 : 240);
        if (k == 5) del_reves(l);
        return;
    }
    n0_menhir_canto(l, 404, 84, 50, BLANCO);  // la luna, detrás
    static const uint16_t E[12][2] = {{30, 40}, {74, 92}, {118, 28}, {24, 150}, {160, 52}, {300, 24}, {346, 40}, {462, 130}, {52, 200}, {470, 20}, {96, 60}, {250, 18}};
    for (int i = 0; i < 12; i++) caja(l, E[i][0], E[i][1], 2, 2, BLANCO);
    piedra(l, PIEDRA);
    n0_menhir_cazoleta(l, 238, PIEDRA + 92, 58, 18, 7, NEGRO);
    caja(l, 200, PIEDRA + 162, 90, 24, BLANCO);
    hora_en_medio(l, a, 236, 304, NEGRO);
    n0_menhir_picado(l, 60, 384, 350, NEGRO);
    recordatorios(l, a, 40, 400, 384, 304, true, true, NEGRO);
    caja(l, 0, PRADO, W, H - PRADO, NEGRO);
    hierba(l, PRADO, 7, NEGRO);
    pie(l, a, CX, H - 26, true, BLANCO);
    if (k == 6) del_reves(l);
}

// --- Lo de fuera -----------------------------------------------------------------

static const struct {
    void (*dibuja)(n0_lienzo_t *, const aviso_t *, int);
    uint8_t cuadros;
} TEMAS[] = {
    [N0_CAJA_SOMBRA] = {de_nitros, 7}, [N0_CAJA_REDONDA] = {de_limpio, 7}, [N0_CAJA_RAYA] = {de_papel, 7},
    [N0_CAJA_VENTANA] = {de_clasico, 7}, [N0_CAJA_GRUPO] = {de_cupertino, 6}, [N0_CAJA_BISEL] = {de_noventa_y_cinco, 7},
    [N0_CAJA_CHAPA] = {de_hoguera, 7}, [N0_CAJA_MAR] = {de_mar, 7}, [N0_CAJA_SURCO] = {de_vinilo, 7},
    [N0_CAJA_CARTELA] = {de_alhambra, 7}, [N0_CAJA_LOSA] = {de_menhir, 7},
};
static int cual(const n0_maqueta_t *m) {
    return (unsigned)m->cajas < sizeof(TEMAS) / sizeof(TEMAS[0]) && TEMAS[m->cajas].dibuja ? (int)m->cajas : N0_CAJA_SOMBRA;
}

static void pintar(n0_lienzo_t *l, const n0_maqueta_t *m, int k, const n0_alarma_t *q, int n, int total, const char *ahora) {
    if (n <= 0) return;
    const aviso_t a = {l, m, q, n, total < n ? n : total, ahora ? ahora : q[n - 1].hora, total > 1 ? "Recordatorios" : "Recordatorio", !ahora};
    TEMAS[cual(m)].dibuja(l, &a, k);
}

int n0_alarma_cuadros(const n0_maqueta_t *m) { return TEMAS[cual(m)].cuadros; }
void n0_alarma_cuadro(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const n0_alarma_t *q, int n, int total, const char *ahora) {
    if (cuadro >= 0) pintar(l, m, cuadro % n0_alarma_cuadros(m), q, n, total, ahora);
}
void n0_alarma_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_alarma_t *q, int n, int total, const char *ahora) {
    pintar(l, m, CARTEL, q, n, total, ahora);
}
