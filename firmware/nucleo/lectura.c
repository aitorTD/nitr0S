#include "lectura.h"
#include "app.h"

#include <stdbool.h>
#include <string.h>

extern const n0_fuente_t n0_fuente_lectura_21;
extern const n0_fuente_t n0_fuente_lectura_24;
extern const n0_fuente_t n0_fuente_lectura_28;
extern const n0_fuente_t n0_fuente_lectura_32;
extern const n0_fuente_t n0_fuente_fuerte;
extern const n0_fuente_t n0_fuente_titulo;
extern const n0_fuente_t n0_fuente_cabeza, n0_fuente_papel_dato;

static const n0_fuente_t *const LETRAS[N0_LETRAS] = {
    &n0_fuente_lectura_21, &n0_fuente_lectura_24, &n0_fuente_lectura_28, &n0_fuente_lectura_32};
// De línea base a línea base: un tercio más que el cuerpo. El alto de la propia
// fuente reserva sitio para mayúsculas con dos tildes, y sobra.
static const int16_t SALTO[N0_LETRAS] = {29, 33, 38, 43};

#define MARGEN_X 24
#define MARGEN_Y 24
#define PAL_MAX 40  // letras de una palabra que se intenta partir

const n0_fuente_t *n0_letra(int letra) {
    if (letra < 0) letra = 0;
    if (letra >= N0_LETRAS) letra = N0_LETRAS - 1;
    return LETRAS[letra];
}

// --- Las sílabas --------------------------------------------------------------
//
// La regla del español es corta: una consonante entre vocales se va con la de
// detrás, dos se reparten, y los grupos que suenan juntos no se separan. No se
// parte NUNCA entre dos vocales, aunque a veces se pueda: acertar con los hiatos
// pide un diccionario, y un corte de menos no se nota mientras que uno malo sí.

static uint32_t minuscula(uint32_t c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    return c;
}

static bool es_letra(uint32_t c) {
    c = minuscula(c);
    return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0xFF && c != 0xF7);
}

static bool es_vocal(uint32_t c) {
    switch (minuscula(c)) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 0xE1: case 0xE9: case 0xED: case 0xF3: case 0xFA: case 0xFC:
        case 0xE0: case 0xE8: case 0xF2: case 0xEF:
            return true;
        default:
            return false;
    }
}

static bool inseparables(uint32_t a, uint32_t b) {
    a = minuscula(a);
    b = minuscula(b);
    if (b == 'h') return a == 'c';
    if (a == 'l' && b == 'l') return true;
    if (a == 'r' && b == 'r') return true;
    if (b == 'l') return a == 'b' || a == 'c' || a == 'f' || a == 'g' || a == 'p';
    if (b == 'r')
        return a == 'b' || a == 'c' || a == 'd' || a == 'f' || a == 'g' || a == 'p' || a == 't';
    return false;
}

int n0_silabas(const char *pal, int n, uint8_t *cortes, int tope) {
    uint32_t cp[PAL_MAX];
    uint8_t en[PAL_MAX];
    int k = 0, i = 0;
    // Solo el corazón de la palabra: «—¡casa!», comas y comillas quedan fuera.
    while (i < n) {
        uint32_t c;
        int b = n0_utf8(pal + i, &c);
        if (b == 0) break;
        if (es_letra(c)) {
            if (k == PAL_MAX || i > 255) return 0;
            cp[k] = c;
            en[k++] = (uint8_t)i;
        } else if (k > 0) {
            // Después de las letras solo puede haber signos. Otra letra detrás de
            // un signo —un guion, una dirección de internet— y no se toca.
            for (int j = i; j < n;) {
                uint32_t d;
                int bb = n0_utf8(pal + j, &d);
                if (bb == 0) break;
                if (es_letra(d) || (d >= '0' && d <= '9')) return 0;
                j += bb;
            }
            break;
        }
        i += b;
    }
    if (k < 5) return 0;
    // Las siglas no se parten.
    if (cp[1] != minuscula(cp[1])) return 0;

    bool voc[PAL_MAX];
    for (int j = 0; j < k; j++) {
        voc[j] = es_vocal(cp[j]);
        // La «y» es vocal al final o ante consonante.
        if (minuscula(cp[j]) == 'y') voc[j] = j + 1 == k || !es_vocal(cp[j + 1]);
    }
    int salen = 0, ant = -1;
    for (int j = 0; j < k; j++) {
        if (!voc[j]) continue;
        int cons = ant >= 0 ? j - ant - 1 : 0;
        if (cons > 0) {
            int p = j - 1;
            if (cons >= 2 && inseparables(cp[j - 2], cp[j - 1])) p = j - 2;
            // Ni una letra sola a un lado ni dos al otro.
            if (p >= 2 && k - p >= 3 && salen < tope) cortes[salen++] = en[p];
        }
        ant = j;
    }
    return salen;
}

// --- La página ------------------------------------------------------------------

static bool fin_palabra(char c) {
    return c == 0 || c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == N0_LEC_TITULO ||
           c == N0_LEC_CAPITULO;
}

static bool fin_parrafo(char c) {
    return c == 0 || c == '\n' || c == N0_LEC_TITULO || c == N0_LEC_CAPITULO;
}

static uint32_t saltar_blancos(const char *t, uint32_t i) {
    while (t[i] == ' ' || t[i] == '\t' || t[i] == '\r') i++;
    return i;
}

typedef struct {
    uint32_t fin;    // dónde acaba lo que se pinta
    uint32_t sig;    // dónde sigue el texto
    int16_t ancho;   // lo que mide sin estirar, guion incluido
    int16_t huecos;  // espacios entre palabras
    bool guion;
    bool ultima;     // la última del párrafo: no se estira
} renglon_t;

static renglon_t medir_renglon(const n0_fuente_t *f, const char *t, uint32_t i, int16_t cabe,
                               bool partir) {
    renglon_t r = {.fin = i, .sig = i};
    const int16_t esp = n0_texto_ancho(f, " ");
    uint32_t p = i;
    for (;;) {
        uint32_t q = p;
        while (!fin_palabra(t[q])) q++;
        int16_t w = n0_texto_ancho_n(f, t + p, (int)(q - p));
        int16_t antes = (int16_t)(r.fin > i ? r.ancho + esp : 0);
        if (antes + w > cabe) {
            uint8_t cortes[16];
            int nc = partir && q - p < 250 ? n0_silabas(t + p, (int)(q - p), cortes, 16) : 0;
            const int16_t g = n0_texto_ancho(f, "-");
            for (int k = nc - 1; k >= 0; k--) {
                int16_t wp = (int16_t)(n0_texto_ancho_n(f, t + p, cortes[k]) + g);
                if (antes + wp > cabe) continue;
                if (r.fin > i) r.huecos++;
                r.fin = r.sig = p + cortes[k];
                r.ancho = (int16_t)(antes + wp);
                r.guion = true;
                return r;
            }
            if (r.fin > i) return r;
            // Una palabra sola más ancha que el renglón: a lo bruto, pero por
            // carácter entero. Sin esto el libro se quedaría clavado en ella.
            uint32_t k = p;
            while (k < q) {
                uint32_t cp;
                int b = n0_utf8(t + k, &cp);
                if (b == 0) break;
                if (k > p && n0_texto_ancho_n(f, t + p, (int)(k + (uint32_t)b - p)) > cabe) break;
                k += (uint32_t)b;
            }
            r.fin = r.sig = k;
            r.ancho = n0_texto_ancho_n(f, t + p, (int)(k - p));
            r.ultima = true;
            return r;
        }
        if (r.fin > i) r.huecos++;
        r.fin = q;
        r.ancho = (int16_t)(antes + w);
        p = saltar_blancos(t, q);
        r.sig = p;
        if (fin_parrafo(t[p])) {
            r.ultima = true;
            return r;
        }
    }
}

static void pintar_renglon(n0_lienzo_t *l, const n0_fuente_t *f, const char *t, uint32_t i,
                           const renglon_t *r, int16_t x, int16_t base, int16_t cabe) {
    const int16_t esp = n0_texto_ancho(f, " ");
    int16_t falta = (int16_t)(cabe - r->ancho);
    // Estirar tiene un tope. Cinco palabras separadas por dos dedos se leen peor
    // que un renglón corto.
    bool estirar = !r->ultima && r->huecos > 0 && falta <= r->huecos * (4 * esp);
    int16_t n = 0;
    uint32_t p = i;
    while (p < r->fin) {
        uint32_t q = p;
        while (q < r->fin && !fin_palabra(t[q])) q++;
        x = (int16_t)(x + n0_texto_pintar_n(l, f, x, base, t + p, (int)(q - p), N0_TINTA));
        p = saltar_blancos(t, q);
        if (p >= r->fin) break;
        x = (int16_t)(x + esp);
        if (estirar) {
            // El resto se reparte de uno en uno: el error nunca pasa de un píxel.
            x = (int16_t)(x + (falta * (n + 1)) / r->huecos - (falta * n) / r->huecos);
        }
        n++;
    }
    if (r->guion) n0_texto_pintar(l, f, x, base, "-", N0_TINTA);
}

// ¿Es un separador de escena —«***», «* * *», «—»—? Va centrado.
static bool es_separador(const char *t, uint32_t i) {
    int n = 0;
    while (!fin_parrafo(t[i])) {
        uint32_t c;
        int b = n0_utf8(t + i, &c);
        if (b == 0) break;
        if (es_letra(c) || (c >= '0' && c <= '9')) return false;
        i += (uint32_t)b;
        if (++n > 9) return false;
    }
    return n > 0;
}

int16_t n0_lectura_cabeza(n0_lienzo_t *l, int16_t ancho, const char *titular, const char *detalle) {
    const n0_fuente_t *ft = &n0_fuente_cabeza, *fd = &n0_fuente_papel_dato;
    const int16_t x0 = MARGEN_X, w = (int16_t)(ancho - 2 * MARGEN_X), salto = 37;
    int16_t y = 20;
    if (l) {
        const char *punto = NULL;
        for (const char *p = detalle; (p = strstr(p, " · ")); p += 4) punto = p;
        const char *fecha = punto ? punto + 4 : detalle;
        const int16_t fw = n0_texto_ancho(fd, fecha), base = (int16_t)(y + fd->ascenso);
        n0_texto_pintar(l, fd, (int16_t)(x0 + w - fw), base, fecha, N0_TINTA);
        if (punto) n0_texto_pintar_n(l, fd, x0, base, detalle, (int)(punto - detalle), N0_TINTA);
        n0_rect_lleno(l, (n0_rect_t){x0, (int16_t)(y + fd->alto_linea + 3), w, 2}, N0_TINTA);
    }
    y = (int16_t)(y + fd->alto_linea + 14);
    for (uint32_t i = 0; titular[i];) {
        renglon_t r = medir_renglon(ft, titular, i, w, false);
        r.ultima = true;
        if (l) pintar_renglon(l, ft, titular, i, &r, x0, (int16_t)(y + ft->ascenso), w);
        y = (int16_t)(y + salto);
        if (r.sig <= i) break;
        i = r.sig;
    }
    // El margen de arriba de la página ya separa el texto.
    return (int16_t)(y - 8);
}

uint32_t n0_lectura_pagina(n0_lienzo_t *l, int letra, int16_t ancho, int16_t alto, const char *t) {
    return n0_lectura_pagina_en(l, letra, 0, ancho, alto, t);
}

uint32_t n0_lectura_pagina_en(n0_lienzo_t *l, int letra, int16_t y0, int16_t ancho, int16_t alto,
                              const char *t) {
    if (!t) return 0;
    if (letra < 0) letra = 0;
    if (letra >= N0_LETRAS) letra = N0_LETRAS - 1;
    const n0_fuente_t *f = LETRAS[letra];
    const int16_t salto = SALTO[letra];
    const int16_t x0 = MARGEN_X, w = (int16_t)(ancho - 2 * MARGEN_X);
    const int16_t fin = (int16_t)(alto - N0_LEC_PIE);
    // Los títulos, en la letra fuerte de los menús: es la línea de diseño, y se
    // distinguen de lejos sin pedir una negrita más.
    const n0_fuente_t *ft = letra < 2 ? &n0_fuente_fuerte : &n0_fuente_titulo;

    int16_t y = (int16_t)(y0 + MARGEN_Y);
    uint32_t i = 0;
    bool nuevo = false;     // lo que viene empieza párrafo
    bool sangrar = false;   // y ya ha habido otro antes en este capítulo
    bool pintado = false;

    for (;;) {
        const uint32_t aqui = i;  // por donde se corta si lo siguiente no cabe
        bool titulo = false, capitulo = false;
        for (;;) {
            char c = t[i];
            if (c == '\n') {
                nuevo = sangrar = true;
                i++;
            } else if (c == '\r' || c == ' ' || c == '\t') {
                i++;
            } else if (c == N0_LEC_TITULO) {
                titulo = true;
                i++;
            } else if (c == N0_LEC_CAPITULO) {
                capitulo = true;
                i++;
            } else {
                break;
            }
        }
        // Al final del libro los blancos se dan por leídos: si no, la última
        // página sería una en blanco.
        if (t[i] == 0) return i;
        if (capitulo) {
            if (pintado) return aqui;
            // Un capítulo empieza más abajo, como en papel.
            y = (int16_t)(y + 2 * salto);
            sangrar = false;
        }

        if (titulo) {
            int16_t alto_t = (int16_t)(ft->alto_linea + 2);
            int16_t lineas = 0;
            for (uint32_t k = i;;) {
                renglon_t r = medir_renglon(ft, t, k, w, false);
                lineas++;
                k = r.sig;
                if (fin_parrafo(t[k]) || lineas > 8) break;
            }
            int16_t antes = (int16_t)(pintado ? salto / 2 : 0);
            // Un título no se queda solo al pie: necesita dos renglones debajo.
            if (pintado && y + antes + lineas * alto_t + salto / 2 + 2 * salto > fin) return aqui;
            y = (int16_t)(y + antes);
            for (;;) {
                if (pintado && y + alto_t > fin) return i;
                renglon_t r = medir_renglon(ft, t, i, w, false);
                r.ultima = true;
                if (l) pintar_renglon(l, ft, t, i, &r, x0, (int16_t)(y + ft->ascenso), w);
                pintado = true;
                y = (int16_t)(y + alto_t);
                i = r.sig;
                if (fin_parrafo(t[i])) break;
            }
            y = (int16_t)(y + salto / 2);
            nuevo = true;
            // Detrás de un título, el primer párrafo va sin sangría. El salto de
            // línea que lo separa se come aquí para que no la pida.
            while (t[i] == '\n' || t[i] == '\r' || t[i] == ' ') i++;
            sangrar = false;
            if (t[i] == 0) return i;
            if (t[i] == N0_LEC_TITULO || t[i] == N0_LEC_CAPITULO) continue;
        }

        if (es_separador(t, i)) {
            if (y + salto > fin) return aqui;
            renglon_t r = medir_renglon(f, t, i, w, false);
            r.ultima = true;
            if (l)
                pintar_renglon(l, f, t, i, &r, (int16_t)(x0 + (w - r.ancho) / 2),
                               (int16_t)(y + f->ascenso), w);
            pintado = true;
            y = (int16_t)(y + salto);
            i = r.sig;
            continue;
        }

        int16_t sangria = (int16_t)(nuevo && sangrar ? salto * 2 / 3 : 0);
        bool primero = true;
        for (;;) {
            if (y + salto > fin && pintado) return primero ? aqui : i;
            renglon_t r = medir_renglon(f, t, i, (int16_t)(w - sangria), true);
            if (l)
                pintar_renglon(l, f, t, i, &r, (int16_t)(x0 + sangria), (int16_t)(y + f->ascenso),
                               (int16_t)(w - sangria));
            pintado = true;
            primero = false;
            y = (int16_t)(y + salto);
            i = r.sig;
            sangria = 0;
            if (fin_parrafo(t[i])) break;
        }
        nuevo = false;
    }
}

// Lo que se guarda es dónde EMPIEZA la página, así que un libro acabado se queda a
// una página del final. Con menos de esto por delante se da por terminado.
#define CASI_NADA 700

int16_t n0_libro_pct(const n0_libro_t *b) {
    if (b->bytes == 0 || b->leido == 0) return 0;
    if (b->bytes > 4 * CASI_NADA && b->leido + CASI_NADA >= b->bytes) return 100;
    const uint32_t p = (uint32_t)((uint64_t)b->leido * 100 / b->bytes);
    // Empezado es empezado, aunque sea la segunda página.
    return (int16_t)(p > 99 ? 99 : p < 1 ? 1 : p);
}

static uint32_t sin_tilde(uint32_t c) {
    static const char DE[] = "aaaaaaaceeeeiiiidnooooo\0ouuuuy";  // desde la à
    c = minuscula(c);
    return c >= 0xE0 && c <= 0xFD && DE[c - 0xE0] ? (uint32_t)DE[c - 0xE0] : c;
}

// La letra o el número que sigue, o 0. Lo demás no cuenta: «¿Qué?» va con la Q.
static uint32_t siguiente(const char **s) {
    while (**s) {
        uint32_t c = 0;
        *s += n0_utf8(*s, &c);
        if (es_letra(c) || (c >= '0' && c <= '9')) return sin_tilde(c);
    }
    return 0;
}

int n0_libro_orden(const n0_libro_t *a, const n0_libro_t *b) {
    const int16_t pa = n0_libro_pct(a), pb = n0_libro_pct(b);
    const bool ea = pa > 0 && pa < 100, eb = pb > 0 && pb < 100;
    if (ea != eb) return ea ? -1 : 1;
    const char *x = a->titulo, *y = b->titulo;
    for (;;) {
        const uint32_t cx = siguiente(&x), cy = siguiente(&y);
        if (cx != cy) return cx < cy ? -1 : 1;
        if (!cx) return strcmp(a->id, b->id);
    }
}
