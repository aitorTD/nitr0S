#include "comun.h"

#include <stdio.h>
#include <string.h>

#include "../nucleo/vista.h"
#include "registro.h"

const n0_tablero_hora_t *n0_hora(n0_ctx_t *c) {
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    if (c->sv->tablero_hora && c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
    return &h;
}

void n0_duracion(char *out, size_t cap, uint32_t s) {
    const unsigned m = (unsigned)(s / 60);
    if (m < 60) snprintf(out, cap, "%u min", m);
    else if (m < 6000) snprintf(out, cap, "%u h %02u", m / 60, m % 60);
    else snprintf(out, cap, "%u h", m / 60);
}

int16_t n0_paginas(int n, int fpp) { return (int16_t)(fpp > 0 ? (n + fpp - 1) / fpp : 1); }

int16_t n0_sel_dentro(int sel, int n) { return (int16_t)(sel < n ? sel : n > 0 ? n - 1 : 0); }

void n0_accion_mover(n0_vista_t *v, int16_t b, const char *atras, const char *adelante, bool paginas) {
    n0_accion(v, b, N0_ACT_IZQUIERDA, atras);
    n0_accion(v, b, N0_ACT_DERECHA, adelante);
    if (!paginas) return;
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
}
