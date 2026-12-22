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

int n0_autonomia_gasto_dia(const n0_autonomia_t *a) {
    const int64_t s = a->bajada_s - a->desde_s;
    if (n0_autonomia_horas(a) < 0 || s <= 0) return -1;
    return (int)((int64_t)(a->desde_pct - a->pct) * 864000 / s);
}

void n0_niveles_apunta(n0_niveles_t *h, int64_t hora_s, int pct, bool cable) {
    if (hora_s <= 0 || pct < 0 || pct > 100) return;
    const int32_t n = (int32_t)(hora_s / N0_NIVELES_S);
    // Un salto mayor que la rueda, adelante o atrás, es otro reloj: se empieza de nuevo.
    if (h->ultimo == 0 || n - h->ultimo >= N0_NIVELES || h->ultimo - n >= N0_NIVELES) {
        for (int i = 0; i < N0_NIVELES; i++) h->v[i] = 0;
        h->ultimo = n;
    }
    while (h->ultimo < n) h->v[++h->ultimo % N0_NIVELES] = 0;
    h->v[n % N0_NIVELES] = (uint8_t)((pct + 1) | (cable ? N0_NIVEL_CABLE : 0));
}

void n0_niveles_en_orden(const n0_niveles_t *h, uint8_t out[N0_NIVELES]) {
    for (int i = 0; i < N0_NIVELES; i++) out[i] = h->v[(h->ultimo + 1 + i) % N0_NIVELES];
}
