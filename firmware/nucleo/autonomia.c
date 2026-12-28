// autonomia — ver autonomia.h.
#include "autonomia.h"

#include <string.h>

#define CADA_S 3600
#define MINIMO_S 600  // el medidor baila entre dos valores: no se apunta cada baile
#define UNO 256       // un 1 %
#define DE_GOLPE 3    // sube más de esto: se ha cargado sin que nadie mirara

static const n0_gasto_t MINIMO[N0_MODOS] = {{6 * 3600, 5 * UNO}, {24 * 3600, UNO}};

static bool basta(const n0_gasto_t *g, n0_modo_t modo) {
    return g->s >= MINIMO[modo].s && g->gasto >= MINIMO[modo].gasto;
}

// Se acabó esta carga: lo que haya enseñado vale hasta que lo diga la siguiente.
static void cerrar(n0_autonomia_t *a) {
    for (int k = 0; k < N0_MODOS; k++) {
        if (a->midiendo && basta(&a->bajada[k], (n0_modo_t)k)) a->otra[k] = a->bajada[k];
        a->va[k] = a->bajada[k] = (n0_gasto_t){0, 0};
    }
    a->midiendo = false;
}

static void medir(n0_autonomia_t *a, const n0_nivel_t *m) {
    const uint16_t nivel = (uint16_t)(m->pct * UNO + m->parte);
    // Se mide de borde a borde: mientras no baje del nivel de partida, la partida se mueve.
    // Así no cuenta el rato que pasó lleno y enchufado, con el cargador ya parado.
    if (m->cable || m->cargando) {
        cerrar(a);
    } else if (!a->midiendo || nivel >= a->desde || nivel > a->antes + DE_GOLPE * UNO || m->hora_s < a->antes_s) {
        cerrar(a);
        a->midiendo = true;
        a->desde = a->minimo = nivel;
    } else {
        const int64_t s = m->hora_s - a->antes_s;
        n0_gasto_t *g = &a->va[a->antes_apagado || s > N0_SIN_TOCAR_S ? N0_APAGADO : N0_ENCENDIDO];
        g->s += (int32_t)s;
        g->gasto += a->antes - nivel;
        if (nivel < a->minimo) {
            a->minimo = nivel;
            memcpy(a->bajada, a->va, sizeof(a->bajada));
        }
    }
    a->antes = nivel;
    a->antes_s = m->hora_s;
    a->antes_apagado = m->apagado;
}

bool n0_autonomia_mira(n0_autonomia_t *a, const n0_nivel_t *m) {
    if (m->hora_s <= 0) return false;  // sin hora no hay ritmo
    medir(a, m);

    const bool cable = m->cable || m->cargando;
    const int64_t hace = m->hora_s - a->apuntada_s;
    if (a->apuntada_s && cable == a->apuntada_cable && m->apagado == a->apuntada_apagado && hace >= 0 &&
        hace < CADA_S && (hace < MINIMO_S || m->pct == a->apuntada_pct))
        return false;
    a->apuntada_s = m->hora_s;
    a->apuntada_pct = m->pct;
    a->apuntada_cable = cable;
    a->apuntada_apagado = m->apagado;
    return true;
}

static const n0_gasto_t *ritmo(const n0_autonomia_t *a, n0_modo_t modo) {
    if (basta(&a->bajada[modo], modo)) return &a->bajada[modo];
    return basta(&a->otra[modo], modo) ? &a->otra[modo] : NULL;
}

int n0_autonomia_gasto_dia(const n0_autonomia_t *a, n0_modo_t modo) {
    const n0_gasto_t *g = ritmo(a, modo);
    return g ? (int)((int64_t)g->gasto * 864000 / UNO / g->s) : -1;
}

int n0_autonomia_horas(const n0_autonomia_t *a) {
    const n0_gasto_t *g = ritmo(a, N0_ENCENDIDO);
    return a->midiendo && g ? (int)((int64_t)g->s * a->minimo / g->gasto / 3600) : -1;
}

void n0_niveles_apunta(n0_niveles_t *h, const n0_nivel_t *m) {
    if (m->hora_s <= 0 || m->pct > 100) return;
    const int32_t n = (int32_t)(m->hora_s / N0_NIVELES_S);
    // Un salto mayor que la rueda, adelante o atrás, es otro reloj: se empieza de nuevo.
    if (h->ultimo == 0 || n - h->ultimo >= N0_NIVELES || h->ultimo - n >= N0_NIVELES) {
        for (int i = 0; i < N0_NIVELES; i++) h->v[i] = 0;
        h->ultimo = n;
    }
    if (n - h->ultimo > N0_SIN_TOCAR_S / N0_NIVELES_S) h->v[h->ultimo % N0_NIVELES] |= N0_NIVEL_APAGADO;
    while (h->ultimo < n) h->v[++h->ultimo % N0_NIVELES] = 0;
    h->v[n % N0_NIVELES] = (uint16_t)((m->pct + 1) | (m->cable || m->cargando ? N0_NIVEL_CABLE : 0) |
                                      (m->apagado ? N0_NIVEL_APAGADO : 0));
}

void n0_niveles_en_orden(const n0_niveles_t *h, uint16_t out[N0_NIVELES]) {
    for (int i = 0; i < N0_NIVELES; i++) out[i] = h->v[(h->ultimo + 1 + i) % N0_NIVELES];
}
