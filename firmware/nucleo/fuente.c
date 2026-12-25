#include "fuente.h"

#include <stdbool.h>
#include <stddef.h>

#include "prensado.h"

int n0_utf8(const char *s, uint32_t *cp) {
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] == 0) {
        *cp = 0;
        return 0;
    }
    if (u[0] < 0x80) {
        *cp = u[0];
        return 1;
    }
    if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
        *cp = (uint32_t)((u[0] & 0x1Fu) << 6) | (u[1] & 0x3Fu);
        return 2;
    }
    if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80) {
        *cp = (uint32_t)((u[0] & 0x0Fu) << 12) | (uint32_t)((u[1] & 0x3Fu) << 6) | (u[2] & 0x3Fu);
        return 3;
    }
    if ((u[0] & 0xF8) == 0xF0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80 && (u[3] & 0xC0) == 0x80) {
        *cp = (uint32_t)((u[0] & 0x07u) << 18) | (uint32_t)((u[1] & 0x3Fu) << 12) |
              (uint32_t)((u[2] & 0x3Fu) << 6) | (u[3] & 0x3Fu);
        return 4;
    }
    // Byte inválido: se consume uno y se pinta el sustituto. No se aborta: un
    // texto mal codificado tiene que verse raro, no tumbar la pantalla.
    *cp = 0xFFFD;
    return 1;
}

// Un signo que la fuente no tiene, por el que más se le parece. Los libros vienen
// llenos de comillas tipográficas y las letras de los menús no las llevan: un
// título entre interrogantes parece un error del libro.
static uint32_t parecido(uint32_t cp) {
    switch (cp) {
        case 0x2018: case 0x2019: case 0x201A: case 0x2032: return '\'';
        case 0x201C: case 0x201D: case 0x201E: case 0x2033: return '"';
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2212: return '-';
        case 0x2015: return 0x2014;
        case 0x2014: return '-';
        case 0x2022: return 0xB7;
        case 0xC0: case 0xC2: case 0xC4: return 'A';
        case 0xC8: case 0xCA: case 0xCB: return 'E';
        case 0xCC: case 0xCE: case 0xCF: return 'I';
        case 0xD2: case 0xD4: case 0xD6: return 'O';
        case 0xD9: case 0xDB: return 'U';
        case 0xE0: case 0xE2: case 0xE4: return 'a';
        case 0xE8: case 0xEA: case 0xEB: return 'e';
        case 0xEC: case 0xEE: case 0xEF: return 'i';
        case 0xF2: case 0xF4: case 0xF6: return 'o';
        case 0xF9: case 0xFB: return 'u';
        case 0xA0: case 0x2002: case 0x2003: case 0x2009: case 0x200A: case 0x202F: return ' ';
        default: return '?';
    }
}

// Lo que hay dentro de `datos`: el byte bajo de cada punto de código, el alto, w, h, xoff, yo y
// avance de cada glifo, y luego sus mapas seguidos, por columnas.
static bool abrir(const n0_fuente_t *f) {
    const int n = f->n_glifos;
    const uint8_t *c = n0_prensado_abrir(f->datos, f->n, f->mide);
    // Los mapas miden lo mismo del derecho que por columnas.
    uint8_t *todo = c ? n0_prensado_pedir((size_t)n * sizeof(n0_glifo_t) + f->mide - (size_t)n * 7) : NULL;
    if (!todo) return false;
    n0_glifo_t *g = (void *)todo;
    uint8_t *bits = todo + (size_t)n * sizeof(*g);
    const uint8_t *m = c + (size_t)n * 7;
    size_t van = 0;
    for (int i = 0; i < n; i++) {
        g[i] = (n0_glifo_t){(uint16_t)(c[i] | c[n + i] << 8), (int8_t)c[2 * n + i], (int8_t)c[3 * n + i],
                            (int8_t)c[4 * n + i], (int8_t)c[5 * n + i], (int8_t)c[6 * n + i], (uint16_t)van};
        van += n0_prensado_mapa(bits + van, m + van, g[i].w, g[i].h);
    }
    *f->abierta = (n0_letras_t){f->n_glifos, g, bits};
    return true;
}

const n0_letras_t *n0_fuente_abrir(const n0_fuente_t *f) {
    static const uint8_t NADA[1] = {0};
    static const n0_glifo_t HUECO[1] = {{'?', 1, 1, 0, 0, 8, 0}};
    static const n0_letras_t NINGUNA = {1, HUECO, NADA};
    return f->abierta->glifos || abrir(f) ? f->abierta : &NINGUNA;
}

// Los glifos están ordenados por punto de código, así que búsqueda binaria.
static const n0_glifo_t *buscar(const n0_letras_t *f, uint32_t cp) {
    // Casi todas empiezan en el espacio y siguen sin saltarse nada: se acierta a la primera.
    const uint32_t k = cp - f->glifos[0].cp;
    if (k < (uint32_t)f->n && f->glifos[k].cp == cp) return &f->glifos[k];
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->glifos[m].cp == cp) return &f->glifos[m];
        if (f->glifos[m].cp < cp) {
            lo = m + 1;
        } else {
            hi = m - 1;
        }
    }
    // Sin glifo: se cae a un signo parecido, y si no lo hay a '?', para que se vea
    // que falta algo en vez de que el texto se acorte en silencio.
    if (cp != '?') return buscar(f, parecido(cp));
    return NULL;
}

int16_t n0_texto_ancho_n(const n0_fuente_t *f, const char *s, int n) {
    const n0_letras_t *a = n0_fuente_abrir(f);
    int16_t w = 0;
    int i = 0;
    while (s[i] != 0 && (n < 0 || i < n)) {
        uint32_t cp;
        int k = n0_utf8(&s[i], &cp);
        if (k == 0) break;
        const n0_glifo_t *g = buscar(a, cp);
        if (g) w = (int16_t)(w + g->avance);
        i += k;
    }
    return w;
}

int16_t n0_texto_ancho(const n0_fuente_t *f, const char *s) {
    return n0_texto_ancho_n(f, s, -1);
}

int16_t n0_texto_subida(const n0_fuente_t *f, const char *s) {
    const n0_letras_t *a = n0_fuente_abrir(f);
    int16_t alto = 0;
    uint32_t cp;
    int n;
    while (s && (n = n0_utf8(s, &cp)) > 0) {
        s += n;
        const n0_glifo_t *g = buscar(a, cp);
        // yo es el borde de arriba del mapa respecto a la línea base, y es
        // negativo para todo lo que sube. Un glifo vacío (el espacio) no sube.
        if (g && g->h > 0 && -g->yo > alto) alto = (int16_t)(-g->yo);
    }
    return alto ? alto : f->ascenso;
}

static void glifo_pintar(n0_lienzo_t *l, const n0_letras_t *f, const n0_glifo_t *g,
                         int16_t x, int16_t y, uint8_t color) {
    if (g->w > 0 && g->h > 0) n0_sello(l, &f->bits[g->off], g->w, g->h, x + g->xoff, y + g->yo, color);
}

int16_t n0_texto_pintar(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                        const char *s, uint8_t color) {
    return n0_texto_pintar_n(l, f, x, y, s, -1, color);
}

int16_t n0_texto_pintar_n(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                          const char *s, int n, uint8_t color) {
    const n0_letras_t *a = n0_fuente_abrir(f);
    int16_t x0 = x;
    int i = 0;
    while (s[i] != 0 && (n < 0 || i < n)) {
        uint32_t cp;
        int k = n0_utf8(&s[i], &cp);
        if (k == 0) break;
        const n0_glifo_t *g = buscar(a, cp);
        if (g) {
            glifo_pintar(l, a, g, x, y, color);
            x = (int16_t)(x + g->avance);
        }
        i += k;
    }
    return (int16_t)(x - x0);
}

int n0_texto_pintar_ancho(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                          const char *s, int16_t ancho_max, uint8_t color) {
    if (n0_texto_ancho(f, s) <= ancho_max) {
        n0_texto_pintar(l, f, x, y, s, color);
        return 0;
    }
    // No cabe: se recorta y se marca con elipsis. Quien llama sabrá si lo que
    // procede es paginar en vez de truncar.
    const n0_letras_t *a = n0_fuente_abrir(f);
    const char *ell = "…";
    int16_t w_ell = n0_texto_ancho(f, ell);
    int16_t cursor = x;
    int i = 0;
    while (s[i] != 0) {
        uint32_t cp;
        int k = n0_utf8(&s[i], &cp);
        if (k == 0) break;
        const n0_glifo_t *g = buscar(a, cp);
        if (!g) {
            i += k;
            continue;
        }
        if (cursor + g->avance + w_ell > x + ancho_max) break;
        glifo_pintar(l, a, g, cursor, y, color);
        cursor = (int16_t)(cursor + g->avance);
        i += k;
    }
    n0_texto_pintar(l, f, cursor, y, ell, color);
    return 1;
}
