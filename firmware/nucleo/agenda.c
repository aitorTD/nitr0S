// agenda — ver agenda.h.
#include "agenda.h"

#define DIA_S 86400

static int32_t dia_de(int64_t s, int32_t desfase) { return (int32_t)((s + desfase) / DIA_S); }

// Las siete de ese día, en hora universal.
static int64_t manana_de(int32_t dia, int32_t desfase) {
    return (int64_t)dia * DIA_S + N0_MANANA_S - desfase;
}

void n0_agenda_carga(n0_agenda_t *a, bool cargando) {
    if (cargando && !a->cargaba) a->por_carga = true;
    if (!cargando) a->por_carga = false;
    a->cargaba = cargando;
}

// Cuándo toca la de hoy, o -1 si ya está hecha o se han gastado los intentos.
static int64_t la_de_hoy(const n0_agenda_t *a, int64_t ahora_s, int32_t desfase, int64_t ultima_s) {
    const int32_t hoy = dia_de(ahora_s, desfase);
    const int64_t siete = manana_de(hoy, desfase);
    if (ultima_s >= siete) return -1;
    const int n = a->dia == hoy ? a->intentos : 0;
    if (n >= N0_MANANA_INTENTOS) return -1;
    return n ? a->ultimo_s + N0_MANANA_REINTENTO_S : siete;
}

bool n0_agenda_toca(const n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s, int64_t ultima_s) {
    if (a->por_carga) {
        // Un último intento «en el futuro» es un reloj que se ha corregido: no cuenta.
        const int64_t hace = ahora_s - a->ultimo_s;
        if (ahora_s <= 0 || a->ultimo_s <= 0 || hace < 0 || hace >= N0_CARGA_HUECO_S) return true;
    }
    if (ahora_s <= 0) return false;
    const int64_t t = la_de_hoy(a, ahora_s, desfase_s, ultima_s);
    return t >= 0 && ahora_s >= t;
}

void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s) {
    a->por_carga = false;
    if (ahora_s <= 0) return;
    a->ultimo_s = ahora_s;
    const int32_t hoy = dia_de(ahora_s, desfase_s);
    if (a->dia != hoy) {
        a->dia = hoy;
        a->intentos = 0;
    }
    // Los de antes de las siete no gastan los de la mañana.
    if (ahora_s >= manana_de(hoy, desfase_s) && a->intentos < 255) a->intentos++;
}

int64_t n0_agenda_faltan_s(const n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s, int64_t ultima_s) {
    if (ahora_s <= 0) return -1;
    int64_t t = la_de_hoy(a, ahora_s, desfase_s, ultima_s);
    if (t < 0) t = manana_de(dia_de(ahora_s, desfase_s) + 1, desfase_s);
    return t > ahora_s ? t - ahora_s : 0;
}
