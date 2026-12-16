// App Estado y diagnóstico: lo que queda de Ajustes.
//
// Es la prueba de que las apps son pantallas igual que lo es el sistema: en
// vez de un caso especial tallado en C, es una app con cinco capacidades.
#include <stdio.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"

typedef struct {
    char bateria[32];
    char sync[48];
    char reloj[40];
    char fallo[64];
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
    return N0_OK;
}

// Aquí no hay nada que seleccionar: las cuatro filas son información, y
// "elegir" sincroniza mires la fila que mires. Tener una selección que no
// selecciona nada era ruido —en el aparato movía un recuadro que no cambiaba
// qué hacía el botón, y en el móvil convertía en botones unas filas que no lo
// son—, así que la lista se declara sin selección y se quitan Arriba y Abajo.
static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    if (ev->accion == N0_ACT_ELEGIR && c->sv->sync_forzar) return c->sv->sync_forzar(c);
    // Calibrar va en la pulsación LARGA de OK, no en una fila propia: tarda
    // varios segundos y parpadea entero, así que no conviene que se dispare
    // por un toque despistado mientras se mira el estado.
    if (ev->accion == N0_ACT_ELEGIR_LARGO && c->sv->pantalla_calibrar)
        return c->sv->pantalla_calibrar(c);
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = (estado_t *)c->estado;
    int16_t p = n0_pantalla(v, "Estado");
    int16_t l = n0_lista(v, p, -1, 0, 1, N0_LISTA_ABRE);   // -1: informativa; el modo da igual
    n0_fila(v, l, "Batería", e->bateria, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronización", e->sync, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Reloj", e->reloj, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Último fallo", e->fallo, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Sincronizar");
    if (c->sv->pantalla_calibrar)
        n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Calibrar pantalla");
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
                   N0_CAP_DIAG | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = NULL,
    .pintar = pintar,
};
