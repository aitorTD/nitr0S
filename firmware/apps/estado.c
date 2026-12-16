// App Estado y diagnóstico: lo que queda de Ajustes.
//
// Es la prueba de que las apps son pantallas igual que lo es el sistema: en
// vez de un caso especial tallado en C, es una app con cinco capacidades.
//
// Tiene DOS pantallas: la de estado y el editor de teclas. No son dos apps
// porque el editor no se abre desde el inicio, se abre desde aquí, y porque
// comparte la arena: el borrador del mapa de teclas vive en ella.
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"

// Las filas de la pantalla de estado que hacen algo. Las cuatro primeras son
// información y no llevan a ningún sitio.
#define FILA_INFO_N 4
#define FILA_SINCRONIZAR (FILA_INFO_N + 0)
#define FILA_CALIBRAR (FILA_INFO_N + 1)
#define FILA_TECLAS (FILA_INFO_N + 2)
#define FILAS_ESTADO (FILA_INFO_N + 3)

// Las filas del editor. Por cada tecla, dos: la pulsación corta y la larga.
// Por cada combinación, tres: las dos teclas y la acción. Y una última para
// volver a los valores de fábrica.
#define EDIT_TECLAS (N0_TECLA__MAX * 2)
#define EDIT_COMBOS (N0_COMBOS_MAX * 3)
#define EDIT_FABRICA (EDIT_TECLAS + EDIT_COMBOS)
#define EDIT_FILAS (EDIT_FABRICA + 1)

typedef struct {
    char bateria[32];
    char sync[48];
    char reloj[40];
    char fallo[64];

    bool editando;
    n0_teclas_t borrador;
    int16_t sel;        // fila en la pantalla de estado
    int16_t sel_edit;   // fila en el editor
    int16_t fpp;        // filas por página: se lo dice el núcleo antes de pintar
    char aviso[80];     // por qué no se ha guardado, si no se ha guardado

    // Los rótulos del editor se arman aquí porque el árbol de vista guarda
    // PUNTEROS, no copias: una cadena en la pila del pintado sería un puntero
    // a basura en cuanto la función vuelva.
    char izq[EDIT_FILAS][24];
    char der[EDIT_FILAS][18];
} estado_t;

static const char *sync_txt(n0_sync_estado_t s) {
    switch (s) {
        case N0_SYNC_NUNCA: return "nunca";
        case N0_SYNC_AL_DIA: return "al día";
        case N0_SYNC_PENDIENTE: return "hay cambios sin subir";
        case N0_SYNC_FALLANDO: return "fallando; se reintenta";
    }
    return "?";
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = (estado_t *)c->estado;
    memset(e, 0, sizeof(*e));

    int pct = 0, mv = 0;
    if (c->sv->bateria && c->sv->bateria(c, &pct, &mv) == N0_OK) {
        snprintf(e->bateria, sizeof(e->bateria), "%d%% (%d mV)", pct, mv);
    } else {
        snprintf(e->bateria, sizeof(e->bateria), "sin lectura");
    }

    n0_sync_estado_t s = N0_SYNC_NUNCA;
    if (c->sv->sync_estado) c->sv->sync_estado(c, &s);
    snprintf(e->sync, sizeof(e->sync), "%s", sync_txt(s));

    n0_reloj_estado_t r = N0_RELOJ_FIABLE;
    if (c->sv->reloj_estado) c->sv->reloj_estado(c, &r);
    snprintf(e->reloj, sizeof(e->reloj), "%s",
             r == N0_RELOJ_FIABLE ? "en hora" : "dudoso desde el último apagón");

    const char *uf = NULL;
    uint32_t rein = 0;
    if (c->sv->diag && c->sv->diag(c, &uf, &rein) == N0_OK) {
        // El molde con (unsigned) no sobra: en xtensa uint32_t es
        // «long unsigned int» y %u pide «unsigned int». En x86 son lo mismo,
        // así que el simulador no podía ver este fallo; el compilador del
        // aparato lo paró al primer intento.
        snprintf(e->fallo, sizeof(e->fallo), "%s (%u reinicios)", uf ? uf : "ninguno",
                 (unsigned)rein);
    } else {
        snprintf(e->fallo, sizeof(e->fallo), "sin registro");
    }

    e->fpp = 8;  // el armazón lo corrige antes de pintar
    n0_teclas_defecto(&e->borrador);
    if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
    return N0_OK;
}

void n0_estado_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado && fpp > 0) ((estado_t *)c->estado)->fpp = fpp;
}

// --- El editor de teclas -----------------------------------------------------

// Girar un valor por su lista. Son listas CERRADAS y cortas, así que girar es
// todo el editor: con cuatro teclas no hay forma mejor de elegir entre doce
// cosas, y desde luego no una que quepa en esta pantalla.
static uint8_t gira_accion(uint8_t a) {
    // N0_ACT__MAX es «sin uso» y cuenta como una opción más.
    return (uint8_t)((a >= N0_ACT__MAX) ? 0 : a + 1);
}

static void cambiar(estado_t *e, int16_t fila) {
    if (fila < EDIT_TECLAS) {
        int tecla = fila / 2;
        if (fila % 2 == 0) e->borrador.corta[tecla] = gira_accion(e->borrador.corta[tecla]);
        else e->borrador.larga[tecla] = gira_accion(e->borrador.larga[tecla]);
        return;
    }
    if (fila < EDIT_FABRICA) {
        int i = (fila - EDIT_TECLAS) / 3;
        int cual = (fila - EDIT_TECLAS) % 3;
        n0_combo_t *k = &e->borrador.combo[i];
        if (cual == 0) k->a = (uint8_t)((k->a + 1) % N0_TECLA__MAX);
        else if (cual == 1) k->b = (uint8_t)((k->b + 1) % N0_TECLA__MAX);
        else k->accion = gira_accion(k->accion);
        return;
    }
    n0_teclas_defecto(&e->borrador);
    e->aviso[0] = 0;
}

static void armar_filas(estado_t *e) {
    for (int t = 0; t < N0_TECLA__MAX; t++) {
        snprintf(e->izq[t * 2], sizeof(e->izq[0]), "%s", n0_tecla_str((n0_tecla_t)t));
        snprintf(e->der[t * 2], sizeof(e->der[0]), "%s",
                 n0_accion_str((n0_accion_t)e->borrador.corta[t]));
        snprintf(e->izq[t * 2 + 1], sizeof(e->izq[0]), "%s · larga",
                 n0_tecla_str((n0_tecla_t)t));
        snprintf(e->der[t * 2 + 1], sizeof(e->der[0]), "%s",
                 n0_accion_str((n0_accion_t)e->borrador.larga[t]));
    }
    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        const n0_combo_t *k = &e->borrador.combo[i];
        int f = EDIT_TECLAS + i * 3;
        snprintf(e->izq[f], sizeof(e->izq[0]), "Combinación %d · 1ª", i + 1);
        snprintf(e->der[f], sizeof(e->der[0]), "%s", n0_tecla_str((n0_tecla_t)k->a));
        snprintf(e->izq[f + 1], sizeof(e->izq[0]), "Combinación %d · 2ª", i + 1);
        snprintf(e->der[f + 1], sizeof(e->der[0]), "%s", n0_tecla_str((n0_tecla_t)k->b));
        snprintf(e->izq[f + 2], sizeof(e->izq[0]), "Combinación %d · hace", i + 1);
        // Con las dos teclas iguales la combinación no existe, y decirlo es
        // más honrado que enseñar una acción que no se va a disparar nunca.
        snprintf(e->der[f + 2], sizeof(e->der[0]), "%s",
                 k->a == k->b ? "—" : n0_accion_str((n0_accion_t)k->accion));
    }
    snprintf(e->izq[EDIT_FABRICA], sizeof(e->izq[0]), "Valores de fábrica");
    snprintf(e->der[EDIT_FABRICA], sizeof(e->der[0]), "restaurar");
}

// Guardar, si se puede. Devuelve false y deja el aviso puesto si el mapa
// dejaría el aparato sin forma de manejarse.
static bool guardar(n0_ctx_t *c, estado_t *e) {
    n0_accion_t falta = N0_ACT__MAX;
    if (!n0_teclas_utilizable(&e->borrador, &falta)) {
        snprintf(e->aviso, sizeof(e->aviso),
                 "No se guarda: ninguna tecla hace «%s» y sin eso no se sale de aquí.",
                 n0_accion_str(falta));
        return false;
    }
    if (c->sv->teclas_fijar && c->sv->teclas_fijar(c, &e->borrador) != N0_OK) {
        snprintf(e->aviso, sizeof(e->aviso), "No se pudo guardar el mapa de teclas.");
        return false;
    }
    e->aviso[0] = 0;
    return true;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = (estado_t *)c->estado;
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    if (e->editando) {
        switch (ev->accion) {
            case N0_ACT_SIGUIENTE:
                e->sel_edit = (int16_t)((e->sel_edit + ev->repeat) % EDIT_FILAS);
                return N0_OK;
            case N0_ACT_ANTERIOR:
                e->sel_edit = (int16_t)((e->sel_edit - ev->repeat % EDIT_FILAS + EDIT_FILAS) %
                                        EDIT_FILAS);
                return N0_OK;
            case N0_ACT_ELEGIR:
                cambiar(e, e->sel_edit);
                return N0_OK;
            case N0_ACT_ATRAS:
                // Solo se sale si lo que hay guardaría bien. Si no, se queda
                // aquí con el aviso puesto, que es el único sitio donde se
                // puede arreglar.
                if (guardar(c, e)) e->editando = false;
                return N0_OK;
            case N0_ACT_ATRAS_LARGO:
                // La salida de emergencia: dejarlo como estaba y salir.
                n0_teclas_defecto(&e->borrador);
                if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
                e->aviso[0] = 0;
                e->editando = false;
                return N0_OK;
            default:
                return N0_OK;
        }
    }

    switch (ev->accion) {
        case N0_ACT_SIGUIENTE:
            e->sel = (int16_t)((e->sel + ev->repeat) % FILAS_ESTADO);
            return N0_OK;
        case N0_ACT_ANTERIOR:
            e->sel = (int16_t)((e->sel - ev->repeat % FILAS_ESTADO + FILAS_ESTADO) %
                               FILAS_ESTADO);
            return N0_OK;
        case N0_ACT_ELEGIR:
            if (e->sel == FILA_SINCRONIZAR && c->sv->sync_forzar) return c->sv->sync_forzar(c);
            if (e->sel == FILA_CALIBRAR && c->sv->pantalla_calibrar)
                return c->sv->pantalla_calibrar(c);
            if (e->sel == FILA_TECLAS && c->sv->teclas_leer) {
                e->editando = true;
                e->sel_edit = 0;
                e->aviso[0] = 0;
            }
            return N0_OK;
        // Calibrar sigue estando en la pulsación LARGA de OK además de en su
        // fila. La fila es para encontrarlo; el atajo es para quien ya sabe.
        case N0_ACT_ELEGIR_LARGO:
            if (c->sv->pantalla_calibrar) return c->sv->pantalla_calibrar(c);
            return N0_OK;
        default:
            return N0_OK;
    }
}

static n0_err_t pintar_editor(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    (void)c;
    armar_filas(e);
    int16_t p = n0_pantalla(v, "Teclas");
    if (e->aviso[0]) n0_error(v, p, "TEC-01", e->aviso, "Dale a otra fila una acción que falte.");
    // Veinticinco filas no caben en una pantalla de tinta. Se pagina como las
    // demás listas del proyecto: se entregan TODAS las filas con la selección
    // ABSOLUTA y el número de página, y quien recorta es el renderizador. La
    // primera versión de esto recortaba aquí y mandaba la selección relativa,
    // y la segunda página salía en blanco.
    int16_t fpp = e->fpp > 0 ? e->fpp : EDIT_FILAS;
    int16_t pags = (int16_t)((EDIT_FILAS + fpp - 1) / fpp);
    int16_t l = n0_lista(v, p, e->sel_edit, (int16_t)(e->sel_edit / fpp), pags,
                         N0_LISTA_MARCA);
    n0_lista_rotulo(v, l, "Teclas");
    for (int16_t i = 0; i < EDIT_FILAS; i++)
        n0_fila(v, l, e->izq[i], e->der[i], N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Cambiar");
    n0_accion(v, b, N0_ACT_ATRAS, "Guardar");
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = (estado_t *)c->estado;
    if (e->editando) return pintar_editor(c, v, e);

    int16_t p = n0_pantalla(v, "Estado");
    int16_t l = n0_lista(v, p, e->sel, 0, 1, N0_LISTA_ABRE);
    n0_fila(v, l, "Batería", e->bateria, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronización", e->sync, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Reloj", e->reloj, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Último fallo", e->fallo, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronizar ahora", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Calibrar pantalla", NULL, N0_MARCA_NINGUNA);
    // La fila solo aparece si el aparato sabe de teclas. En el navegador no
    // hay teclas que mapear y enseñar la fila sería prometer algo que no pasa.
    if (c->sv->teclas_leer)
        n0_fila(v, l, "Teclas y combinaciones", NULL, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

const n0_app_t n0_app_estado = {
    .api_required = 1,
    .id = "estado",
    // «Ajustes» y no «Estado»: es la baldosa que el diseño pone ahí, y lo que
    // esta app enseña —batería, sincronización, reloj y último fallo— es
    // exactamente lo que se busca al abrir los ajustes de un aparato. El id
    // sigue siendo «estado», porque el id es del sistema y el nombre es de la
    // pantalla; cambiar el id obligaría a tocar el guion y las capturas por
    // una palabra.
    .nombre = "Ajustes",
    .capacidades = N0_CAP_POWER_READ | N0_CAP_SYNC_STATUS | N0_CAP_SYNC_FORCE |
                   N0_CAP_DIAG | N0_CAP_TIME_STATUS | N0_CAP_DEVICE_CONTROL,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = NULL,
    .pintar = pintar,
};
