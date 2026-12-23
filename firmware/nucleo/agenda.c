// agenda — ver agenda.h.
#include "agenda.h"

#define DIA_S 86400

// Las siete del día de ese instante, en hora universal.
static int64_t siete_de(int64_t s, int32_t desfase) {
    return (s + desfase) / DIA_S * DIA_S + N0_MANANA_S - desfase;
}

void n0_agenda_carga(n0_agenda_t *a, bool cargando) {
    if (cargando && !a->cargaba) a->por_carga = true;
    if (!cargando) a->por_carga = false;
    a->cargaba = cargando;
}

static int32_t espera(const n0_agenda_t *a, bool por_subir, bool en_uso) {
    switch (a->intento) {
        case N0_INTENTO_SIN_RED: return en_uso ? N0_ESPERA_EN_USO_S : N0_ESPERA_SIN_RED_S;
        case N0_INTENTO_FALLO: return N0_ESPERA_FALLO_S;
        case N0_INTENTO_CORTADO: return N0_ESPERA_CORTADA_S;
        default: return por_subir ? N0_ESPERA_POR_SUBIR_S : N0_ESPERA_AL_DIA_S;
    }
}

static int64_t la_proxima(const n0_agenda_t *a, const n0_agenda_ahora_t *h, bool en_uso) {
    // Un último intento «en el futuro» es un reloj que se ha corregido: no cuenta.
    if (a->ultimo_s <= 0 || a->ultimo_s > h->ahora_s) return h->ahora_s;
    int64_t t = a->ultimo_s + espera(a, h->por_subir, en_uso);
    // La de la mañana no espera a nada: es para tener el día puesto al levantarse.
    const int64_t siete = siete_de(h->ahora_s, h->desfase_s);
    if (h->ultima_s < siete && a->ultimo_s < siete && t > siete) t = siete;
    return t;
}

bool n0_agenda_toca(const n0_agenda_t *a, const n0_agenda_ahora_t *h) {
    if (a->por_carga) {
        const int64_t hace = h->ahora_s - a->ultimo_s;
        if (h->ahora_s <= 0 || a->ultimo_s <= 0 || hace < 0 || hace >= N0_CARGA_HUECO_S) return true;
    }
    return h->ahora_s > 0 && h->ahora_s >= la_proxima(a, h, true);
}

void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, n0_intento_t como) {
    a->por_carga = false;
    a->intento = (uint8_t)como;
    if (ahora_s > 0) a->ultimo_s = ahora_s;
}

int64_t n0_agenda_faltan_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h) {
    if (h->ahora_s <= 0) return -1;
    int64_t t = la_proxima(a, h, false);
    if (t < h->ahora_s) t = h->ahora_s;
    const int64_t siete = siete_de(t, h->desfase_s);
    if (t < siete) t = siete;  // de madrugada
    return t - h->ahora_s;
}
