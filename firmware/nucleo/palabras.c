#include "palabras.h"

#include <string.h>

// La letra sin tilde y en minúscula; la eñe es 'n' + 1000. O -1. `n`, lo que ocupa.
static int letra(const char *s, int *n) {
    const unsigned char a = (unsigned char)s[0];
    int c = -1;
    *n = 1;
    if (a == 0xC3 && s[1]) {
        *n = 2;
        // Las mayúsculas van 0x20 antes que las suyas.
        const unsigned char b = (unsigned char)((unsigned char)s[1] | 0x20u);
        c = b == 0xA1 ? 'a' : b == 0xA9 ? 'e' : b == 0xAD ? 'i' : b == 0xB3 ? 'o' : b == 0xBA || b == 0xBC ? 'u' : b == 0xB1 ? 'n' + 1000 : -1;
    } else if ((a >= 'a' && a <= 'z') || (a >= 'A' && a <= 'Z')) c = a | 0x20;
    return c;
}

int n0_pal_inicio(const char *t, int n) {
    int i = n;
    while (i > 0) {
        int k = i - 1, va;
        while (k > 0 && ((unsigned char)t[k] & 0xC0u) == 0x80u) k--;
        if (letra(t + k, &va) < 0) break;
        i = k;
    }
    return i;
}

typedef enum { ANTES = -1, IGUAL = 0, SIGUE = 1, DETRAS = 2 } comparada_t;

// Una palabra contra lo empezado. Por orden alfabético la eñe es una ene; una eñe escrita, en
// cambio, solo la cumple otra: `vale` dice si lo hace.
static comparada_t comparar(const char *w, const char *empezada, bool *vale) {
    *vale = true;
    int nw, ne;
    for (; *empezada; empezada += ne, w += nw) {
        if (!*w) return ANTES;
        const int a = letra(w, &nw), b = letra(empezada, &ne);
        if (a % 1000 != b % 1000) return a % 1000 < b % 1000 ? ANTES : DETRAS;
        if (b >= 1000 && a != b) *vale = false;
    }
    return *w ? SIGUE : IGUAL;
}

static void copiar(char out[N0_PAL_MAX], const char *p, size_t n) {
    if (n >= N0_PAL_MAX) n = 0;
    memcpy(out, p, n);
    out[n] = 0;
}

// --- El diccionario -----------------------------------------------------------

bool n0_pal_leer(const char **p, char palabra[N0_PAL_MAX], int *uso) {
    const char *q = *p;
    if (!*q) return false;
    *uso = *q++ - '#';
    int n = *q++ - '0';
    while ((unsigned char)*q > '@' && n < N0_PAL_MAX - 1) palabra[n++] = *q++;
    palabra[n] = 0;
    *p = q;
    return true;
}

// El último bloque que empieza antes que ella.
static int bloque_de(const char *empezada) {
    int a = 0, b = n0_palabras_n - 1;
    while (a < b) {
        const int m = (a + b + 1) / 2;
        const char *p = n0_palabras[m];
        char w[N0_PAL_MAX];
        int uso;
        bool vale;
        n0_pal_leer(&p, w, &uso);
        if (comparar(w, empezada, &vale) == ANTES) a = m;
        else b = m - 1;
    }
    return a;
}

static char g_propias[N0_PAL_PROPIAS];
static bool g_nuevas;

// La misma, aunque una lleve la primera en mayúscula, que es cosa de dónde va.
static bool ya_escrita(const char *w, const char *empezada) {
    int nw, ne;
    return letra(w, &nw) == letra(empezada, &ne) && nw == ne && strcmp(w + nw, empezada + ne) == 0 &&
           (nw == 1 || (w[1] | 0x20) == (empezada[1] | 0x20));
}

int n0_pal_buscar(const char *empezada, char out[N0_PAL_OPCIONES][N0_PAL_MAX]) {
    static const char *const CORRIENTES[N0_PAL_OPCIONES] = {"de", "la", "que", "el", "en", "y"};
    if (!empezada[0]) {
        for (int i = 0; i < N0_PAL_OPCIONES; i++) copiar(out[i], CORRIENTES[i], strlen(CORRIENTES[i]));
        return N0_PAL_OPCIONES;
    }
    // Lo que puntúa cada una: lo que se usa y, de iguales, la más corta.
    int puntos[N0_PAL_OPCIONES], n = 0;
    bool sigue = true, vale;
    for (int b = bloque_de(empezada); sigue && b < n0_palabras_n; b++) {
        const char *p = n0_palabras[b];
        char w[N0_PAL_MAX];
        for (int uso; sigue && n0_pal_leer(&p, w, &uso);) {
            const comparada_t r = comparar(w, empezada, &vale);
            if (r == DETRAS) sigue = false;
            if (r == ANTES || r == DETRAS || !vale || ya_escrita(w, empezada)) continue;
            const int largo = (int)strlen(w), puntua = (r == IGUAL ? 1000 : 0) + uso * 100 - largo;
            int k = n;
            while (k > 0 && puntos[k - 1] < puntua) k--;
            if (k == N0_PAL_OPCIONES) continue;
            if (n < N0_PAL_OPCIONES) n++;
            memmove(&out[k + 1], &out[k], (size_t)(n - 1 - k) * sizeof(out[0]));
            memmove(&puntos[k + 1], &puntos[k], (size_t)(n - 1 - k) * sizeof(puntos[0]));
            copiar(out[k], w, (size_t)largo);
            puntos[k] = puntua;
        }
    }
    // Las dos últimas aprendidas, detrás de la primera.
    const char *mias[2] = {NULL, NULL};
    char w[N0_PAL_MAX];
    for (const char *p = g_propias; *p; p = strchr(p, '\n') + 1) {
        copiar(w, p, (size_t)(strchr(p, '\n') - p));
        const comparada_t r = comparar(w, empezada, &vale);
        if ((r != SIGUE && r != IGUAL) || !vale || ya_escrita(w, empezada)) continue;
        mias[1] = mias[0];
        mias[0] = p;
    }
    for (int i = 0, k = n > 0; i < 2 && mias[i]; i++, k++) {
        if (n < N0_PAL_OPCIONES) n++;
        memmove(&out[k + 1], &out[k], (size_t)(n - 1 - k) * sizeof(out[0]));
        copiar(out[k], mias[i], (size_t)(strchr(mias[i], '\n') - mias[i]));
    }
    return n;
}

// --- Las aprendidas -----------------------------------------------------------

bool n0_pal_propias_guardar(void) {
    const bool si = g_nuevas;
    g_nuevas = false;
    return si;
}

void n0_pal_propias_poner(const char *texto) {
    g_propias[0] = 0;
    g_nuevas = true;
    // Una a una: lo que venga estropeado de la flash no entra.
    while (texto && *texto) {
        const char *fin = strchr(texto, '\n');
        char uno[N0_PAL_MAX];
        if (!fin) return;
        copiar(uno, texto, (size_t)(fin - texto));
        n0_pal_aprender(uno);
        texto = fin + 1;
    }
}

const char *n0_pal_propias(void) { return g_propias; }

int n0_pal_propias_n(void) {
    int n = 0;
    for (const char *p = g_propias; *p; p++) n += *p == '\n';
    return n;
}

// Si está, tildes, eñes y mayúsculas aparte.
static bool conocida(const char *palabra) {
    char w[N0_PAL_MAX];
    bool vale;
    for (int b = bloque_de(palabra); b < n0_palabras_n; b++) {
        const char *p = n0_palabras[b];
        for (int uso; n0_pal_leer(&p, w, &uso);) {
            const comparada_t r = comparar(w, palabra, &vale);
            if (r != ANTES) return r == IGUAL;
        }
    }
    return false;
}

bool n0_pal_aprender(const char *palabra) {
    const size_t k = strlen(palabra);
    int letras = 0;
    for (int i = 0, va; palabra[i]; i += va, letras++)
        if (letra(palabra + i, &va) < 0) return false;
    if (k >= N0_PAL_MAX || letras < 3 || conocida(palabra)) return false;
    for (const char *p = g_propias; *p;) {
        char w[N0_PAL_MAX];
        bool vale;
        const char *fin = strchr(p, '\n');
        copiar(w, p, (size_t)(fin - p));
        if (comparar(w, palabra, &vale) == IGUAL) return false;
        p = fin + 1;
    }
    size_t n = strlen(g_propias);
    while (n + k + 2 > sizeof(g_propias)) {
        const char *resto = strchr(g_propias, '\n') + 1;
        n -= (size_t)(resto - g_propias);
        memmove(g_propias, resto, n + 1);
    }
    memcpy(g_propias + n, palabra, k);
    g_propias[n + k] = '\n';
    g_propias[n + k + 1] = 0;
    g_nuevas = true;
    return true;
}
