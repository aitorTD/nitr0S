// autonomia — ver autonomia.h.
#include "autonomia.h"

#define CADA_S 3600
#define MINIMO_S 600  // el medidor baila entre dos valores: no se apunta cada baile
#define GASTO_MINIMO 5

bool n0_autonomia_mira(n0_autonomia_t *a, const n0_nivel_t *m) {
    if (m->hora_s <= 0) return false;  // sin hora no hay ritmo
    const bool cable = m->cable || m->cargando;

    // Se mide de borde a borde: mientras no baje del nivel de partida, la partida se mueve.
    // Así no cuenta el rato que pasó lleno y enchufado, con el cargador ya parado.
    if (cable) {
        a->midiendo = false;
    } else if (!a->midiendo || m->pct >= a->desde_pct || m->hora_s < a->bajada_s) {
        a->midiendo = true;
        a->desde_pct = a->pct = m->pct;
        a->desde_s = a->bajada_s = m->hora_s;
    } else if (m->pct < a->pct) {
        a->pct = m->pct;
        a->bajada_s = m->hora_s;
    }

    const int64_t hace = m->hora_s - a->apuntada_s;
    if (a->apuntada_s && cable == a->apuntada_cable && hace >= 0 && hace < CADA_S &&
        (hace < MINIMO_S || m->pct == a->apuntada_pct))
        return false;
    a->apuntada_s = m->hora_s;
    a->apuntada_pct = m->pct;
    a->apuntada_cable = cable;
    return true;
}

int n0_autonomia_horas(const n0_autonomia_t *a) {
    const int gastado = a->desde_pct - a->pct;
    if (!a->midiendo || gastado < GASTO_MINIMO) return -1;
    return (int)((a->bajada_s - a->desde_s) * a->pct / gastado / 3600);
}
