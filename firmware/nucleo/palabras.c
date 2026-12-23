#include "palabras.h"

#include <string.h>

const char *const n0_pal_grupos[4] = {"abcdef", "ghijkl", "mnñopqr", "stuvwxyz"};

// La letra sin tilde y en minúscula; la eñe es 'n' + 1000. O -1.
static int letra(const char *s, int *n) {
    const unsigned char a = (unsigned char)s[0];
    int c = -1;
    *n = 1;
    if (a == 0xC3) {
        *n = 2;
        // Las mayúsculas van 0x20 antes que las suyas.
        const unsigned char b = (unsigned char)((unsigned char)s[1] | 0x20u);
        c = b == 0xA1 ? 'a' : b == 0xA9 ? 'e' : b == 0xAD ? 'i' : b == 0xB3 ? 'o' : b == 0xBA || b == 0xBC ? 'u' : b == 0xB1 ? 'n' + 1000 : -1;
    } else if ((a >= 'a' && a <= 'z') || (a >= 'A' && a <= 'Z')) c = a | 0x20;
    return c;
}

int n0_pal_tecla(const char *s, int *n) {
    const int c = letra(s, n) % 1000;
    if (c < 0) return -1;
    return c <= 'f' ? 0 : c <= 'l' ? 1 : c <= 'r' ? 2 : 3;
}

bool n0_pal_cifras(const char *p, char out[N0_PAL_LETRAS + 1]) {
    int k = 0;
    for (int n; *p; p += n) {
        const int t = n0_pal_tecla(p, &n);
        if (t < 0 || k == N0_PAL_LETRAS) return false;
        out[k++] = (char)('0' + t);
    }
    out[k] = 0;
    return k > 0;
}

// --- El diccionario -----------------------------------------------------------
// Cada palabra lleva delante lo que se usa, de '0' a '@'. Eso, un salto de línea o el cero acaban
// la de antes.

static bool acaba(char c) { return (unsigned char)c <= '@'; }

// La que empieza en `p`, contra unas cifras: <0 va antes, 0 es la misma, 1 empieza así y es más
// larga, 2 va detrás. Deja `*p` en la siguiente.
static int comparar(const char **p, const char *cifras) {
    const char *q = *p;
    int r = 0;
    for (; !acaba(*q); cifras += *cifras != 0) {
        int n;
        const int t = n0_pal_tecla(q, &n);
        q += n;
        if (r) continue;
        if (!*cifras) r = 1;
        else if (t != *cifras - '0') r = t < *cifras - '0' ? -1 : 2;
    }
    if (!r && *cifras) r = -1;
    *p = q;
    return r;
}

static void copiar(char out[N0_PAL_MAX], const char *p, size_t n) {
    if (n >= N0_PAL_MAX) n = 0;
    memcpy(out, p, n);
    out[n] = 0;
}

static bool esta(char (*out)[N0_PAL_MAX], int n, const char *p, size_t k) {
    for (int i = 0; i < n; i++)
        if (strlen(out[i]) == k && memcmp(out[i], p, k) == 0) return true;
    return false;
}

// La misma, tildes y mayúsculas aparte.
static bool parecidas(const char *a, const char *b) {
    int na, nb;
    for (; *a && *b; a += na, b += nb)
        if (letra(a, &na) != letra(b, &nb)) return false;
    return *a == *b;
}

static char g_propias[N0_PAL_PROPIAS];
static bool g_nuevas;

int n0_pal_buscar(const char *cifras, char out[N0_PAL_OPCIONES][N0_PAL_MAX], int *enteras) {
    int n = 0;
    *enteras = 0;
    if (!cifras[0]) return 0;
    // El último bloque que empieza antes que ellas.
    int a = 0, b = n0_palabras_n - 1;
    while (a < b) {
        const int m = (a + b + 1) / 2;
        const char *p = n0_palabras[m] + 1;
        if (comparar(&p, cifras) < 0) a = m;
        else b = m - 1;
    }
    // Las que empiezan así, de más a menos usadas, y de iguales la más corta.
    struct { const char *p; size_t n; char uso; } largas[N0_PAL_OPCIONES];
    int nl = 0;
    bool sigue = true;
    for (; sigue && a < n0_palabras_n; a++) {
        for (const char *p = n0_palabras[a]; *p && sigue;) {
            const char uso = *p++, *ini = p;
            const int r = comparar(&p, cifras);
            if (r == 0 && n < N0_PAL_OPCIONES - 1) copiar(out[n++], ini, (size_t)(p - ini));
            else if (r == 1) {
                int k = nl;
                while (k > 0 && largas[k - 1].uso < uso) k--;
                if (k == N0_PAL_OPCIONES) continue;
                if (nl < N0_PAL_OPCIONES) nl++;
                memmove(&largas[k + 1], &largas[k], (size_t)(nl - 1 - k) * sizeof(largas[0]));
                largas[k].p = ini;
                largas[k].n = (size_t)(p - ini);
                largas[k].uso = uso;
            } else if (r == 2) sigue = false;
        }
    }
    // Las aprendidas, detrás de la más corriente: son menos que las veces que se quiere esa.
    int mias = n > 0;
    for (const char *p = g_propias; *p;) {
        const char *ini = p, *fin = strchr(p, '\n');
        const size_t k = (size_t)(fin - ini);
        const int r = comparar(&p, cifras);
        p = fin + 1;
        if (r != 0 || mias == N0_PAL_OPCIONES || esta(out, n, ini, k)) continue;
        if (n == N0_PAL_OPCIONES) n--;
        memmove(out[mias + 1], out[mias], (size_t)(n - mias) * sizeof(out[0]));
        copiar(out[mias++], ini, k);
        n++;
    }
    *enteras = n;
    // Una letra no da para adivinar el resto.
    if (!cifras[1]) return n;
    for (const char *p = g_propias; *p && n < N0_PAL_OPCIONES;) {
        const char *ini = p, *fin = strchr(p, '\n');
        if (comparar(&p, cifras) == 1) copiar(out[n++], ini, (size_t)(fin - ini));
        p = fin + 1;
    }
    for (int i = 0; i < nl && n < N0_PAL_OPCIONES; i++)
        if (!esta(out, n, largas[i].p, largas[i].n)) copiar(out[n++], largas[i].p, largas[i].n);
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

bool n0_pal_aprender(const char *palabra) {
    char cifras[N0_PAL_LETRAS + 1], hay[N0_PAL_OPCIONES][N0_PAL_MAX];
    const size_t k = strlen(palabra);
    int enteras;
    if (k >= N0_PAL_MAX || !n0_pal_cifras(palabra, cifras) || !cifras[1]) return false;
    n0_pal_buscar(cifras, hay, &enteras);
    for (int i = 0; i < enteras; i++)
        if (parecidas(hay[i], palabra)) return false;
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
