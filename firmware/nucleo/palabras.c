#include "palabras.h"

#include <string.h>

#include "prensado.h"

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

typedef struct {
    const uint8_t *usos;
    uint16_t bloque[N0_PAL_TIRA];  // dónde empieza cada uno
} tira_t;

static int palabras_de(int tira) {
    const int n = n0_palabras_n - tira * N0_PAL_BLOQUE * N0_PAL_TIRA;
    return n < N0_PAL_BLOQUE * N0_PAL_TIRA ? n : N0_PAL_BLOQUE * N0_PAL_TIRA;
}

static const tira_t *tira(int cual) {
    static tira_t *abiertas[16];
    if (cual >= 16) return NULL;
    if (abiertas[cual]) return abiertas[cual];
    const n0_pal_tira_t *t = &n0_palabras[cual];
    tira_t *a = n0_prensado_pedir(sizeof(*a) + t->mide);
    if (!a) return NULL;
    uint8_t *d = (uint8_t *)(a + 1);
    // Una que no se abre es que la imagen está rota, y no se arranca con una así: vacía, y a otra cosa.
    if (!n0_inflar(t->datos, t->n, d, t->mide)) memset(d, 0, t->mide);
    a->usos = d;
    const int n = palabras_de(cual);
    const uint8_t *p = d + n;
    for (int i = 0; i < n; i++) {
        if (i % N0_PAL_BLOQUE == 0) a->bloque[i / N0_PAL_BLOQUE] = (uint16_t)(p - d);
        if (*p) p++;
        while (*p > '@') p++;
    }
    return abiertas[cual] = a;
}

int n0_pal_bloques(void) { return (n0_palabras_n + N0_PAL_BLOQUE - 1) / N0_PAL_BLOQUE; }

void n0_pal_abrir(n0_pal_lector_t *l, int bloque) {
    const int cual = bloque / N0_PAL_TIRA, b = bloque % N0_PAL_TIRA, quedan = palabras_de(cual) - b * N0_PAL_BLOQUE;
    const tira_t *t = tira(cual);
    l->quedan = 0;
    if (!t) return;
    l->p = (const char *)t->usos + t->bloque[b];
    l->usos = t->usos + b * N0_PAL_BLOQUE;
    l->quedan = quedan < N0_PAL_BLOQUE ? quedan : N0_PAL_BLOQUE;
}

bool n0_pal_leer(n0_pal_lector_t *l) {
    if (l->quedan <= 0 || !*l->p) return false;
    l->quedan--;
    l->uso = *l->usos++;
    int n = *l->p++ - '0';
    while ((unsigned char)*l->p > '@' && n < N0_PAL_MAX - 1) l->palabra[n++] = *l->p++;
    l->palabra[n] = 0;
    return true;
}

// El último bloque que empieza antes que ella. La tira, sin abrir ninguna: solo la suya.
static int bloque_de(const char *empezada) {
    const int bloques = n0_pal_bloques();
    int t = (bloques - 1) / N0_PAL_TIRA;
    bool vale;
    while (t > 0 && comparar(n0_palabras[t].primera, empezada, &vale) != ANTES) t--;
    int a = t * N0_PAL_TIRA, b = a + N0_PAL_TIRA - 1 < bloques - 1 ? a + N0_PAL_TIRA - 1 : bloques - 1;
    while (a < b) {
        const int m = (a + b + 1) / 2;
        n0_pal_lector_t l;
        n0_pal_abrir(&l, m);
        if (n0_pal_leer(&l) && comparar(l.palabra, empezada, &vale) == ANTES) a = m;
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
    n0_pal_lector_t lee;
    for (int b = bloque_de(empezada); sigue && b < n0_pal_bloques(); b++) {
        n0_pal_abrir(&lee, b);
        while (sigue && n0_pal_leer(&lee)) {
            const char *w = lee.palabra;
            const comparada_t r = comparar(w, empezada, &vale);
            if (r == DETRAS) sigue = false;
            if (r == ANTES || r == DETRAS || !vale || ya_escrita(w, empezada)) continue;
            const int largo = (int)strlen(w), puntua = (r == IGUAL ? 1000 : 0) + lee.uso * 100 - largo;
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
    n0_pal_lector_t l;
    bool vale;
    for (int b = bloque_de(palabra); b < n0_pal_bloques(); b++) {
        n0_pal_abrir(&l, b);
        while (n0_pal_leer(&l)) {
            const comparada_t r = comparar(l.palabra, palabra, &vale);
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
