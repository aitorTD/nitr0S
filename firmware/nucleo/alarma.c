// alarma — cuándo suena un recordatorio. Ver alarma.h.
#include "alarma.h"

#include <stddef.h>

#include "almacen.h"

// Desde dónde se busca lo que no ha sonado todavía.
static int64_t desde(const n0_alarma_estado_t *e, int64_t ahora) {
    if (e->hasta_s) return e->hasta_s;
    if (e->vista_s <= 0) return ahora - N0_ALARMA_FRIO_S;
    if (e->vista_s > ahora) return ahora;  // el reloj iba adelantado
    return e->vista_s < ahora - N0_ALARMA_TARDE_S ? ahora - N0_ALARMA_TARDE_S : e->vista_s;
}

n0_alarma_que_t n0_alarma_mirar(n0_alarma_estado_t *e, int64_t ahora) {
    if (ahora <= 0) return N0_ALARMA_NADA;
    if (!e->hasta_s) e->vista_s = desde(e, ahora);
    else if (e->hasta_s > ahora) e->hasta_s = ahora;
    const int64_t t = n0_almacen_alarma_tras(desde(e, ahora));
    if (t > 0 && t <= ahora) {
        e->hasta_s = e->toque_s = ahora;
        e->toques = 1;
        return N0_ALARMA_SUENA;
    }
    if (!e->hasta_s) return N0_ALARMA_NADA;
    int total = 0;
    n0_almacen_alarmas(e->vista_s, e->hasta_s, NULL, 0, &total);
    if (total == 0) {
        n0_alarma_quitar(e);
        return N0_ALARMA_SE_FUE;
    }
    if (e->toques < N0_ALARMA_TOQUES && ahora / 60 != e->toque_s / 60) {
        e->toque_s = ahora;
        e->toques++;
        return N0_ALARMA_SUENA;
    }
    return N0_ALARMA_NADA;
}

void n0_alarma_quitar(n0_alarma_estado_t *e) {
    if (e->hasta_s) e->vista_s = e->hasta_s;
    e->hasta_s = 0;
    e->toques = 0;
}

int64_t n0_alarma_faltan_s(const n0_alarma_estado_t *e, int64_t ahora) {
    if (ahora <= 0) return -1;
    const int64_t t = n0_almacen_alarma_tras(desde(e, ahora));
    return t <= 0 ? -1 : t > ahora ? t - ahora : 0;
}
