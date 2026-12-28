// repasos — ver repasos.h.
#include "repasos.h"

#include <string.h>

static uint8_t *pon(uint8_t *p, uint64_t v, int n) {
    for (int i = 0; i < n; i++) *p++ = (uint8_t)(v >> (8 * i));
    return p;
}

static size_t cerrar(uint8_t *dst, size_t cap, uint16_t tipo, const uint8_t *valor,
                     uint64_t aparato, uint64_t lamport, int64_t hora_s) {
    static n0_op_t op;  // lleva dentro 4 KB: en la pila del aparato no
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_CREAR;
    op.autor = aparato;
    op.autor_tipo = N0_AUTOR_APARATO;
    op.lamport = lamport;
    op.reloj_pared = hora_s;
    op.tipo_entidad = tipo;
    op.entidad = (n0_entidad_t){aparato, lamport};
    op.campo = 1;
    op.version_campo = 1;
    op.n_valor = N0_REPASO_VALOR;
    memcpy(op.valor, valor, N0_REPASO_VALOR);
    return n0_op_codificar(dst, cap, &op);
}

size_t n0_repaso_codificar(uint8_t *dst, size_t cap, const n0_respuesta_t *r, uint64_t aparato,
                           uint64_t lamport, uint64_t sesion, int64_t hora_s) {
    uint8_t v[N0_REPASO_VALOR] = {0}, *p = v;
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
    return cerrar(dst, cap, N0_TIPO_REPASO, v, aparato, lamport, hora_s);
}

size_t n0_nivel_codificar(uint8_t *dst, size_t cap, const n0_nivel_t *m, uint64_t aparato,
                            uint64_t lamport) {
    uint8_t v[N0_REPASO_VALOR] = {0}, *p = v;  // lo que sobra, a cero, para lo que venga
    p = pon(p, 0, 1);  // versión
    p = pon(p, m->pct, 1);
    p = pon(p, m->mv, 2);
    p = pon(p, (m->cargando ? 1u : 0u) | (m->cable ? 2u : 0u) | (m->estimado ? 4u : 0u) | (m->apagado ? 8u : 0u), 1);
    p = pon(p, (uint64_t)m->hora_s, 8);
    p = pon(p, m->ms_despierto, 4);
    p = pon(p, m->ms_radio, 4);
    p = pon(p, m->pintados, 4);
    p = pon(p, m->despertares, 4);
    p = pon(p, m->forzados, 4);
    pon(p, m->parte, 1);
    return cerrar(dst, cap, N0_TIPO_MUESTRA, v, aparato, lamport, m->hora_s);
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
    const uint64_t tipo = lee(reg + 4 + 27, 2);
    if ((aparato && lee(reg + 4 + 2, 8) != aparato) || (tipo != N0_TIPO_REPASO && tipo != N0_TIPO_MUESTRA)) return 0;
    return lee(reg + 4 + 11, 8);
}

void n0_repaso_renumerar(uint8_t *reg, uint64_t numero, n0_sesion_t *s) {
    const uint64_t antes = lee(reg + 4 + 11, 8);
    pon(reg + 4 + 11, numero, 8);
    pon(reg + 4 + 37, numero, 8);  // la entidad, que es él mismo
    if (lee(reg + 4 + 27, 2) == N0_TIPO_REPASO) {
        uint8_t *sesion = reg + 4 + N0_OP_CARGA + 13;
        if (lee(sesion, 8) == antes) *s = (n0_sesion_t){antes, numero};
        if (lee(sesion, 8) == s->era) pon(sesion, s->es, 8);
    }
    pon(reg + N0_REPASO_BYTES - 4, n0_crc32(reg, N0_REPASO_BYTES - 4), 4);
}

bool n0_nivel_leer(const uint8_t *reg, uint64_t aparato, n0_nivel_t *m) {
    if (n0_repaso_numero(reg, aparato) == 0 || lee(reg + 4 + 27, 2) != N0_TIPO_MUESTRA) return false;
    const uint8_t *v = reg + 4 + N0_OP_CARGA;
    *m = (n0_nivel_t){.hora_s = (int64_t)lee(v + 5, 8), .pct = v[1], .parte = v[33], .mv = (uint16_t)lee(v + 2, 2),
                      .cargando = v[4] & 1, .cable = v[4] & 2, .estimado = v[4] & 4, .apagado = v[4] & 8};
    return true;
}

bool n0_repaso_leer(const uint8_t *reg, uint64_t aparato, uint64_t *question_id, bool *acierto,
                    int64_t *hora_s) {
    if (n0_repaso_numero(reg, aparato) == 0 || lee(reg + 4 + 27, 2) != N0_TIPO_REPASO) return false;
    const uint8_t *v = reg + 4 + N0_OP_CARGA;
    if (v[0] != 0) return false;  // otra clase de evento
    *question_id = lee(v + 1, 8);
    *acierto = v[25] == 1;
    *hora_s = v[27] == 1 ? (int64_t)lee(v + 28, 8) : 0;
    return true;
}
