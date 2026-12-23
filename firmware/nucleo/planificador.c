// planificador — ver planificador.h.
#include "planificador.h"

#include <stddef.h>

#define FACIL_INICIAL 2500
#define FACIL_MINIMA 1300
#define FACIL_POR_FALLO 200
#define MAX_INTERVALO 365

uint16_t n0_plan_dia(int64_t hora_s) {
    return hora_s > 7200 ? (uint16_t)((hora_s - 7200) / 86400) : 0;
}

// Donde está, o el hueco donde iría. La tabla nunca se llena del todo, así que siempre acaba.
static n0_plan_t *sitio(const n0_plan_tabla_t *p, uint64_t id) {
    uint32_t i = (uint32_t)((id * 0x9E3779B97F4A7C15ull) >> 32);
    while (p->t[i & (p->cap - 1)].facilidad && p->t[i & (p->cap - 1)].question_id != id) i++;
    return &p->t[i & (p->cap - 1)];
}

const n0_plan_t *n0_plan_de(const n0_plan_tabla_t *p, uint64_t question_id) {
    if (!p || !p->t) return NULL;
    const n0_plan_t *q = sitio(p, question_id);
    return q->facilidad ? q : NULL;
}

bool n0_plan_apunta(n0_plan_tabla_t *p, uint64_t question_id, bool acierto, int64_t hora_s) {
    if (!p || !p->t) return false;
    n0_plan_t *q = sitio(p, question_id);
    if (!q->facilidad) {
        if (p->n >= p->cap / 4 * 3) return false;
        p->n++;
        q->question_id = question_id;
        q->facilidad = FACIL_INICIAL;
    }
    const uint16_t dia = n0_plan_dia(hora_s);
    q->mal = !acierto;
    if (!acierto) {
        if (q->fallos < 127) q->fallos++;
        q->seguidas = 0;
        q->intervalo = 1;
        q->vence = dia ? (uint16_t)(dia + 1) : 0;
        q->facilidad = q->facilidad > FACIL_MINIMA + FACIL_POR_FALLO
                           ? (uint16_t)(q->facilidad - FACIL_POR_FALLO) : FACIL_MINIMA;
        return true;
    }
    // Acertarla antes de que toque no la aleja: hacer tres tests seguidos el mismo día no es
    // haberla recordado tres veces.
    if (!dia || dia < q->vence) return true;
    if (q->seguidas < 255) q->seguidas++;
    uint32_t dias = q->seguidas == 1 ? 1 : q->seguidas == 2 ? 6
                    : ((uint32_t)q->intervalo * q->facilidad + 500) / 1000;
    if (dias > MAX_INTERVALO) dias = MAX_INTERVALO;
    q->intervalo = (uint16_t)dias;
    q->vence = (uint16_t)(dia + dias);
    return true;
}
