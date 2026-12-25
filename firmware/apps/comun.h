// comun — lo que hacen igual varias apps.
#ifndef NITR0S_COMUN_H
#define NITR0S_COMUN_H

#include "../nucleo/app.h"

static inline bool n0_misma_id(n0_id_t a, n0_id_t b) { return a.creador == b.creador && a.seq == b.seq; }

// La hora y lo que la acompaña. Sin una de fiar, `ahora_s` es 0. Vale hasta la llamada siguiente.
const n0_tablero_hora_t *n0_hora(n0_ctx_t *c);

// «25 min», «3 h 05», «120 h».
void n0_duracion(char *out, size_t cap, uint32_t s);

// Cuántas páginas de `fpp` filas hacen `n`, y dónde se queda el cursor si ahora hay `n`.
int16_t n0_paginas(int n, int fpp);
int16_t n0_sel_dentro(int sel, int n);

// Lo que hacen las cuatro direcciones, en la barra `b`. Las páginas no se pintan en ella, que
// son cuatro huecos: se declaran, que es lo que leen el panel y el validador. Con `paginas` a
// false no se declaran.
void n0_accion_mover(n0_vista_t *v, int16_t b, const char *atras, const char *adelante, bool paginas);

#endif
