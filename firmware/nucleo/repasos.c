// repasos — ver repasos.h.
#include "repasos.h"

#include <string.h>

static uint8_t *pon(uint8_t *p, uint64_t v, int n) {
    for (int i = 0; i < n; i++) *p++ = (uint8_t)(v >> (8 * i));
    return p;
}

size_t n0_repaso_codificar(uint8_t *dst, size_t cap, const n0_respuesta_t *r, uint64_t aparato,
                           uint64_t lamport, uint64_t sesion, int64_t hora_s) {
    static n0_op_t op;  // lleva dentro 4 KB: en la pila del aparato no
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_CREAR;
    op.autor = aparato;
    op.autor_tipo = N0_AUTOR_APARATO;
    op.lamport = lamport;
    op.reloj_pared = hora_s;
    op.tipo_entidad = N0_TIPO_REPASO;
    op.entidad = (n0_entidad_t){aparato, lamport};
    op.campo = 1;
    op.version_campo = 1;
    op.n_valor = N0_REPASO_VALOR;
    uint8_t *p = op.valor;
    p = pon(p, 0, 1);                       // kind: repaso
    p = pon(p, r->question_id, 8);
    p = pon(p, r->bank_id, 4);
    p = pon(p, sesion, 8);
    p = pon(p, r->examen ? 0 : 1, 1);       // session_mode
    p = pon(p, r->acierto ? 3 : 1, 1);      // grade: bien / otra vez
    p = pon(p, 0, 1);                       // grade_source: derivada del acierto
    p = pon(p, 0, 1);                       // prev_state
    p = pon(p, r->acierto ? 1 : 0, 1);
    p = pon(p, r->elegida, 1);
    p = pon(p, hora_s > 0 ? 1 : 0, 1);      // clock_trusted
    p = pon(p, (uint64_t)(hora_s > 0 ? hora_s : 0), 8);
    p = pon(p, 0, 8);                       // mono_ms: aún no hay época guardada
    p = pon(p, 0xFFFF, 2);                  // elapsed_days: no se sabe
    p = pon(p, 0, 2);                       // prev_interval_days
    p = pon(p, 0, 2);                       // prev_ease
    p = pon(p, r->tardo_ms > 0xFFFF ? 0xFFFF : r->tardo_ms, 2);
    p = pon(p, 0, 2);                       // scheduler_version: ninguno
    pon(p, 0, 4);                           // progress_epoch
    return n0_op_codificar(dst, cap, &op);
}

static uint64_t lee(const uint8_t *p, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

uint64_t n0_repaso_numero(const uint8_t *reg, uint64_t aparato) {
    // Las posiciones son las de opfmt.c. Se leen a pelo por no gastar otros 4 KB de RAM en
    // una n0_op_t; la prueba lo compara con el decodificador de verdad.
    const size_t n = N0_REPASO_BYTES - 4;
    if (lee(reg, 4) != n - 4 || lee(reg + n, 4) != n0_crc32(reg, n)) return 0;
    if (lee(reg + 4 + 2, 8) != aparato || lee(reg + 4 + 27, 2) != N0_TIPO_REPASO) return 0;
    return lee(reg + 4 + 11, 8);
}
