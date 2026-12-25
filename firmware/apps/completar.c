#include "completar.h"

bool n0_completar_misma(n0_id_t a, n0_id_t b) {
    return a.creador == b.creador && a.seq == b.seq;
}

static bool en_margen(const n0_completar_t *k, n0_id_t id) {
    return k->hay_margen && n0_completar_misma(k->margen, id);
}

bool n0_completar_visible(const n0_completar_t *k, n0_id_t id, uint8_t marca) {
    bool hecha = marca == N0_MARCA_HECHO;
    // La que está en su margen se queda en la lista de pendientes aunque ya
    // esté marcada, y por lo mismo NO sale todavía en Completados: estar en
    // dos sitios a la vez es peor que estar en el que no toca.
    if (en_margen(k, id)) return !k->mirando_hechos;
    return k->mirando_hechos ? hecha : !hecha;
}

n0_err_t n0_completar_elegir(n0_ctx_t *c, n0_completar_t *k, uint32_t ds, n0_id_t id) {
    if (!c->sv->marcar) return N0_ERR_ESTADO;

    // En Completados, elegir DEVUELVE a la lista. Es la salida de emergencia
    // de todo esto: si el margen no llegó a tiempo, o se marcó algo hace una
    // semana, aquí se deshace igual.
    if (k->mirando_hechos) {
        n0_err_t r = c->sv->marcar(c, ds, id, false);
        if (r != N0_OK) return r;
        if (en_margen(k, id)) k->hay_margen = false;
        return N0_OK;
    }

    // Dentro del margen, elegir otra vez es arrepentirse. Es la misma tecla
    // que lo marcó, que es como tiene que ser: deshacer se hace donde se hizo.
    if (en_margen(k, id)) {
        n0_err_t r = c->sv->marcar(c, ds, id, false);
        if (r != N0_OK) return r;
        k->hay_margen = false;
        return N0_OK;
    }

    n0_err_t r = c->sv->marcar(c, ds, id, true);
    if (r != N0_OK) return r;

    // El margen solo existe si hay quien avise de que se acabó. Sin servicio
    // de plazo la fila se va en el acto, que es honrado: mejor que quedarse
    // puesta para siempre fingiendo una cuenta atrás que nadie lleva.
    if (c->sv->avisar_en && c->sv->avisar_en(c, N0_MARGEN_HECHO_MS) == N0_OK) {
        k->hay_margen = true;
        k->margen = id;
    } else {
        k->hay_margen = false;
    }
    return N0_OK;
}

const char *n0_completar_etiqueta(const n0_completar_t *k, n0_id_t id, uint8_t marca) {
    if (k->mirando_hechos) return "Restaurar";
    if (en_margen(k, id)) return "Deshacer";
    return marca == N0_MARCA_HECHO ? "Desmarcar" : "Marcar";
}

void n0_completar_plazo(n0_completar_t *k) { k->hay_margen = false; }
