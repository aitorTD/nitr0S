#include "edicion.h"

#include <string.h>

static const char CABECERA[] = "nitr0s-noticias 1\n";

// Un número y el carácter que lo cierra.
static int numero(const char *doc, size_t n, size_t *p, char cierre, uint32_t *out) {
    uint64_t v = 0;
    size_t i = *p;
    while (i < n && doc[i] >= '0' && doc[i] <= '9') {
        v = v * 10 + (uint64_t)(doc[i] - '0');
        if (v > UINT32_MAX) return 0;
        i++;
    }
    if (i == *p || i >= n || doc[i] != cierre) return 0;
    *p = i + 1;
    *out = (uint32_t)v;
    return 1;
}

int n0_edicion_leer(const char *doc, size_t n, n0_noticia_t *out, int max) {
    size_t p = sizeof(CABECERA) - 1;
    if (!doc || n < p || memcmp(doc, CABECERA, p) != 0) return -1;
    int k = 0;
    while (p < n) {
        uint32_t id, nt, nd, nx;
        if (!numero(doc, n, &p, ' ', &id) || !numero(doc, n, &p, ' ', &nt) ||
            !numero(doc, n, &p, ' ', &nd) || !numero(doc, n, &p, '\n', &nx))
            return -1;
        if (nt > UINT16_MAX || nd > UINT16_MAX) return -1;
        // Con un salto de línea detrás, que también se comprueba.
        uint64_t hasta = (uint64_t)p + nt + nd + nx;
        if (hasta >= n || doc[hasta] != '\n') return -1;
        if (k < max)
            out[k++] = (n0_noticia_t){id, (uint32_t)p, (uint32_t)(p + nt), (uint32_t)(p + nt + nd),
                                      (uint16_t)nt, (uint16_t)nd, nx};
        p = (size_t)hasta + 1;
    }
    return k;
}
