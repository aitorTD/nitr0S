#include "horario.h"

#include <string.h>

// El campo: versión, hasta qué día (2) y cuántos días; de cada uno su clave (2) y cuántos
// bloques; de cada bloque inicio (2), fin (2), los dos largos y los dos textos.
#define CABECERA 4

static uint16_t u16(const uint8_t *b) { return (uint16_t)(b[0] << 8 | b[1]); }

bool n0_horario_leer(const uint8_t *b, size_t n, uint16_t clave, n0_horario_dia_t *out) {
    memset(out, 0, sizeof(*out));
    if (!b || n < CABECERA || b[0] != 1) return false;
    bool esta = false;
    size_t i = CABECERA;
    for (int d = 0; d < b[3]; d++) {
        if (i + 3 > n) goto roto;
        const bool es = u16(b + i) == clave;
        const int nb = b[i + 2];
        i += 3;
        if (nb > N0_HORARIO_MAX) goto roto;
        uint16_t antes = 0;
        for (int k = 0; k < nb; k++) {
            if (i + 6 > n) goto roto;
            const uint16_t ini = u16(b + i), fin = u16(b + i + 2);
            const size_t nt = b[i + 4], nl = b[i + 5];
            i += 6;
            if (i + nt + nl > n || nt >= sizeof(out->b[0].titulo) || nl >= sizeof(out->b[0].lugar) ||
                ini < antes || fin <= ini || fin > 1440)
                goto roto;
            if (es) {
                n0_bloque_t *q = &out->b[k];
                q->ini = ini;
                q->fin = fin;
                memcpy(q->titulo, b + i, nt);
                memcpy(q->lugar, b + i + nt, nl);
                out->n = (int16_t)(k + 1);
            }
            antes = fin;
            i += nt + nl;
        }
        esta = esta || es;
    }
    if (i == n) return esta;
roto:
    memset(out, 0, sizeof(*out));
    return false;
}

int32_t n0_horario_hasta(const uint8_t *b, size_t n) {
    return b && n >= CABECERA && b[0] == 1 ? u16(b + 1) : 0;
}

int n0_horario_ahora(const n0_horario_dia_t *d, int minuto) {
    for (int i = 0; i < d->n; i++)
        if (d->b[i].ini <= minuto && minuto < d->b[i].fin) return i;
    return -1;
}

int n0_horario_luego(const n0_horario_dia_t *d, int minuto) {
    for (int i = 0; i < d->n; i++)
        if (d->b[i].ini > minuto) return i;
    return -1;
}
