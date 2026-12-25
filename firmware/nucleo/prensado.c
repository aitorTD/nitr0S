#include "prensado.h"

#include <stdlib.h>
#include <string.h>

static void *(*g_pedir)(size_t) = malloc;

void n0_prensado_memoria(void *(*pedir)(size_t)) { g_pedir = pedir; }
void *n0_prensado_pedir(size_t n) {
    void *p = g_pedir(n);
    return p || g_pedir == malloc ? p : malloc(n);
}

// Un código de Huffman. Los de nueve bits o menos, que son casi todos, salen de una mirada.
#define RAPIDOS 9
typedef struct {
    uint16_t cuantos[16], cual[288];
    uint16_t rapida[1 << RAPIDOS];  // (símbolo << 4) | lo que mide; cero, por el camino largo
} arbol_t;

// La mesa de trabajo, para no llevarla en la pila: son 23 KB.
typedef struct {
    arbol_t letras, lejos;
    uint8_t largo[288 + 32];
    uint8_t crudo[N0_PRENSADO_MAX];
} mesa_t;
static mesa_t *g_mesa;

static bool mesa(void) {
    if (!g_mesa) g_mesa = n0_prensado_pedir(sizeof(*g_mesa));
    return g_mesa != NULL;
}

typedef struct {
    const uint8_t *p, *fin;
    uint32_t bits;
    int hay, de_mas;  // de más: los octetos que se han pedido y no estaban
} grifo_t;

static void llenar(grifo_t *g) {
    while (g->hay <= 24) {
        if (g->p < g->fin) g->bits |= (uint32_t)*g->p++ << g->hay;
        else g->de_mas++;
        g->hay += 8;
    }
}
static uint32_t sacar(grifo_t *g, int n) {
    if (g->hay < n) llenar(g);
    const uint32_t v = g->bits & ((1u << n) - 1u);
    g->bits >>= n;
    g->hay -= n;
    return v;
}

static bool plantar(arbol_t *a, const uint8_t *largo, int n) {
    memset(a, 0, sizeof(*a));
    for (int i = 0; i < n; i++) a->cuantos[largo[i]]++;
    a->cuantos[0] = 0;
    uint16_t van[16], codigo[16];
    int quedan = 1;
    van[0] = 0;
    codigo[0] = 0;
    for (int k = 1; k < 16; k++) {
        quedan = quedan * 2 - a->cuantos[k];
        if (quedan < 0) return false;
        van[k] = (uint16_t)(van[k - 1] + a->cuantos[k - 1]);
        codigo[k] = (uint16_t)((codigo[k - 1] + a->cuantos[k - 1]) << 1);
    }
    for (int i = 0; i < n; i++) {
        const int k = largo[i];
        if (!k) continue;
        a->cual[van[k]++] = (uint16_t)i;
        uint32_t c = codigo[k]++, r = 0;
        if (k > RAPIDOS) continue;
        for (int b = 0; b < k; b++, c >>= 1) r = r << 1 | (c & 1u);
        for (; r < 1u << RAPIDOS; r += 1u << k) a->rapida[r] = (uint16_t)(i << 4 | k);
    }
    return true;
}

static int leer(grifo_t *g, const arbol_t *a) {
    if (g->hay < 15) llenar(g);
    const uint32_t v = a->rapida[g->bits & ((1u << RAPIDOS) - 1u)];
    if (v) {
        g->bits >>= v & 15u;
        g->hay -= (int)(v & 15u);
        return (int)(v >> 4);
    }
    int codigo = 0, primero = 0, indice = 0;
    for (int k = 1; k < 16; k++) {
        codigo |= (int)sacar(g, 1);
        const int c = a->cuantos[k];
        if (codigo - c < primero) return a->cual[indice + codigo - primero];
        indice += c;
        primero = (primero + c) << 1;
        codigo <<= 1;
    }
    return -1;
}

// Las tablas de los dos códigos vienen comprimidas con otro.
static bool tablas(grifo_t *g) {
    static const uint8_t ORDEN[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t *l = g_mesa->largo;
    const int nl = (int)sacar(g, 5) + 257, nd = (int)sacar(g, 5) + 1, nc = (int)sacar(g, 4) + 4;
    if (nl > 286 || nd > 30) return false;
    memset(l, 0, 19);
    for (int i = 0; i < nc; i++) l[ORDEN[i]] = (uint8_t)sacar(g, 3);
    if (!plantar(&g_mesa->letras, l, 19)) return false;
    for (int i = 0; i < nl + nd;) {
        const int s = leer(g, &g_mesa->letras);
        if (s < 0) return false;
        if (s < 16) {
            l[i++] = (uint8_t)s;
            continue;
        }
        if (s == 16 && i == 0) return false;
        const uint8_t v = s == 16 ? l[i - 1] : 0;
        int veces = s == 16 ? 3 + (int)sacar(g, 2) : s == 17 ? 3 + (int)sacar(g, 3) : 11 + (int)sacar(g, 7);
        if (i + veces > nl + nd) return false;
        while (veces--) l[i++] = v;
    }
    return plantar(&g_mesa->letras, l, nl) && plantar(&g_mesa->lejos, l + nl, nd);
}

bool n0_inflar(const uint8_t *de, size_t n, uint8_t *a, size_t m) {
    static const uint16_t LARGO[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t LARGO_MAS[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t LEJOS[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    if (!mesa()) return false;
    grifo_t g = {de, de + n, 0, 0, 0};
    size_t van = 0;
    for (bool ultimo = false; !ultimo;) {
        ultimo = sacar(&g, 1) != 0;
        const uint32_t clase = sacar(&g, 2);
        if (clase == 0) {
            sacar(&g, g.hay & 7);
            const uint32_t k = sacar(&g, 16), no = sacar(&g, 16);
            if ((k ^ no) != 0xFFFFu || van + k > m) return false;
            for (uint32_t i = 0; i < k; i++) a[van++] = (uint8_t)sacar(&g, 8);
        } else if (clase == 3) return false;
        else {
            if (clase == 1) {
                uint8_t *l = g_mesa->largo;
                for (int i = 0; i < 288; i++) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                plantar(&g_mesa->letras, l, 288);
                memset(l, 5, 30);
                plantar(&g_mesa->lejos, l, 30);
            } else if (!tablas(&g)) return false;
            for (;;) {
                int s = leer(&g, &g_mesa->letras);
                if (s < 0 || g.de_mas > 4) return false;
                if (s < 256) {
                    if (van >= m) return false;
                    a[van++] = (uint8_t)s;
                    continue;
                }
                if (s == 256) break;
                if ((s -= 257) >= 29) return false;
                size_t k = LARGO[s] + sacar(&g, LARGO_MAS[s]);
                const int d = leer(&g, &g_mesa->lejos);
                if (d < 0 || d >= 30) return false;
                const size_t atras = LEJOS[d] + sacar(&g, d < 4 ? 0 : d / 2 - 1);
                if (atras > van || van + k > m) return false;
                for (const uint8_t *q = a + van - atras; k--;) a[van++] = *q++;
            }
        }
        if (g.de_mas > 4) return false;
    }
    return van == m && g.de_mas * 8 <= g.hay;  // y sin gastar nada de lo que no había
}

const uint8_t *n0_prensado_abrir(const uint8_t *de, size_t n, size_t m) {
    if (m > N0_PRENSADO_MAX || !mesa() || !n0_inflar(de, n, g_mesa->crudo, m)) return NULL;
    return g_mesa->crudo;
}

size_t n0_prensado_mapa(uint8_t *a, const uint8_t *de, int w, int h) {
    const int paso = (w + 7) / 8;
    for (int x = 0; x < paso; x++)
        for (int y = 0; y < h; y++) a[y * paso + x] = *de++;
    return (size_t)(paso * h);
}

const uint8_t *n0_estampa_bits(const n0_estampa_t *e) {
    if (*e->abierta) return *e->abierta;
    const size_t m = (size_t)((e->w + 7) / 8 * e->h);
    const uint8_t *c = n0_prensado_abrir(e->datos, e->n, m);
    uint8_t *a = c ? n0_prensado_pedir(m) : NULL;
    if (!a) return NULL;
    n0_prensado_mapa(a, c, e->w, e->h);
    return *e->abierta = a;
}
