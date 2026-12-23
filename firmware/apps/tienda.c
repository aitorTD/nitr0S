// La App Store: qué apps salen en el inicio.
//
// Todas vienen dentro del firmware y aquí no se baja nada: obtener una es ponerla en el inicio
// y quitarla es sacarla. Por eso es al momento y sin wifi, y por eso quitar no pregunta: lo que
// la app tiene guardado se queda, y al volver a ponerla sigue por donde iba.
//
// Lo que se cuenta de cada una lo trae ella en su ficha (n0_ficha_t en app.h). Las que no
// tienen, Ajustes y esta misma, ni salen ni se quitan.
#include <stdio.h>
#include <string.h>

#include "capturas.h"
#include "registro.h"

#define POR_PAGINA 6

typedef struct {
    uint8_t cual[N0_MAX_APPS];    // el número de cada una en el registro, por categorías
    uint8_t pagina[N0_MAX_APPS];  // en cuál sale
    int16_t n, sel;
    bool ficha;
} estado_t;
_Static_assert(sizeof(estado_t) <= N0_ARENA_TIENDA, "no cabe en su arena");

static const char *const CATEGORIA[N0_CAT__N] = {"Estudio", "Lectura", "Día a día"};

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    estado_t *e = n0_reservar(c, sizeof(estado_t));
    if (!e) return N0_ERR_CUOTA;
    memset(e, 0, sizeof(*e));
    c->estado = e;
    int van = 0, pag = 0;
    for (int cat = 0; cat < N0_CAT__N; cat++) {
        int suyas = 0;
        for (int i = 0; i < n0_apps_n(); i++) {
            const n0_app_t *a = n0_apps_app(i);
            if (!a->ficha || a->ficha->categoria != cat) continue;
            e->cual[e->n + suyas++] = (uint8_t)i;
        }
        // Una categoría no se parte entre dos páginas si cabe en una.
        if (van && van + suyas > POR_PAGINA) van = 0, pag++;
        for (int k = 0; k < suyas; k++) {
            if (van == POR_PAGINA) van = 0, pag++;
            e->pagina[e->n++] = (uint8_t)pag;
            van++;
        }
    }
    return N0_OK;
}

static const n0_app_t *esta(const estado_t *e) { return n0_apps_app(e->cual[e->sel]); }

// La primera de una página, o la última app si no hay tantas.
static int16_t primera_de(const estado_t *e, int pag) {
    int16_t k = 0;
    while (k < e->n - 1 && e->pagina[k] < pag) k++;
    return k;
}

static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    return a == N0_ACT_ATRAS && ((const estado_t *)c->estado)->ficha;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = (estado_t *)c->estado;
    if (ev->tipo == N0_EV_FILA) {
        const int16_t k = (int16_t)(primera_de(e, e->pagina[e->sel]) + (int16_t)ev->arg);
        if (!e->ficha && k < e->n && e->pagina[k] == e->pagina[e->sel]) e->sel = k;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    const int i = e->cual[e->sel];
    const bool puesta = n0_inicio_tiene(c, i);
    switch (ev->accion) {
        // En la ficha las direcciones pasan de una app a otra, como en la lista.
        case N0_ACT_DERECHA:
        case N0_ACT_IZQUIERDA:
            e->sel = n0_mover_sel(e->sel, e->n, 1, ev->accion, paso);
            break;
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR: {
            const int va = e->pagina[e->sel] + (ev->accion == N0_ACT_SIGUIENTE ? paso : -paso);
            if (e->ficha) e->sel = n0_mover_sel(e->sel, e->n, 1, ev->accion, paso);
            else if (va <= e->pagina[e->n - 1]) e->sel = primera_de(e, va);
            break;
        }
        case N0_ACT_ELEGIR:
            if (!e->ficha) e->ficha = true;
            else if (puesta) c->abrir = esta(e)->id;
            else n0_inicio_poner(c, i, true);
            break;
        case N0_ACT_ELEGIR_LARGO:
            // En la lista no: ahí no se ve qué se está quitando.
            if (e->ficha && puesta) n0_inicio_poner(c, i, false);
            break;
        case N0_ACT_ATRAS:
            e->ficha = false;
            break;
        default:
            break;
    }
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    const estado_t *e = (const estado_t *)c->estado;
    const int16_t p = n0_pantalla(v, "App Store");
    const bool puesta = n0_inicio_tiene(c, e->cual[e->sel]);
    if (e->ficha) {
        const n0_app_t *a = esta(e);
        const n0_ficha_t *f = a->ficha;
        const int16_t n = n0_ficha(v, p, a->id, a->nombre, f->subtitulo, f->texto, puesta, n0_captura(a->id));
        if (n >= 0) v->nodos[n].pagina = e->sel, v->nodos[n].paginas = e->n;
        n0_kv(v, n, "Novedades", f->novedades);
        n0_kv(v, n, "Versión", f->version);
        n0_kv(v, n, "Tus datos", f->datos);
    } else {
        const int pag = e->pagina[e->sel];
        const int16_t primera = primera_de(e, pag);
        const int16_t l = n0_lista(v, p, (int16_t)(e->sel - primera), (int16_t)pag, (int16_t)(e->pagina[e->n - 1] + 1), N0_LISTA_APPS);
        for (int16_t k = primera; k < e->n && e->pagina[k] == pag; k++) {
            const n0_app_t *a = n0_apps_app(e->cual[k]);
            const bool empieza = k == primera || n0_apps_app(e->cual[k - 1])->ficha->categoria != a->ficha->categoria;
            n0_fila_app(v, l, empieza ? CATEGORIA[a->ficha->categoria] : NULL, a->id, a->nombre, a->ficha->subtitulo,
                        n0_inicio_tiene(c, e->cual[k]));
        }
    }
    const int16_t b = n0_barra(v, p);
    if (!e->ficha) {
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    }
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, !e->ficha ? "Ver" : puesta ? "Abrir" : "Obtener");
    if (e->ficha && puesta) n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Quitar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

const n0_app_t n0_app_tienda = {
    .api_required = 1,
    .id = "tienda",
    .nombre = "App Store",
    .al_arrancar = arrancar,
    .al_evento = evento,
    .retiene_atras = retiene_atras,
    .pintar = pintar,
};
