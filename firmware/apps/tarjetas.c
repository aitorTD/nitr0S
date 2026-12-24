// App Tarjetas: estudiar con tarjetas de dos caras.
//
// Un mazo es un banco de preguntas (estudio.h) con una sola opción por pregunta: el enunciado
// es el anverso y la opción, el reverso. Por eso no hace falta nada nuevo para traerlos,
// saber cuáles tocan ni guardar lo contestado: es lo mismo que en Test.
//
// UNA SESIÓN son las que tocan hoy y las nuevas, veinte como mucho. Las que no se saben
// vuelven al final hasta que se saben, y esa segunda vuelta no se apunta: la planificación
// cuenta lo que se sabía al empezar, no lo que se acaba de leer.
#include <stdio.h>
#include <string.h>

#include "../nucleo/diario.h"
#include "../nucleo/banco.h"
#include "../nucleo/render.h"
#include "estudio.h"
#include "registro.h"

#define DS_TARJETAS 1006u
#define MAX_MAZOS 16
#define POR_SESION 20

typedef enum { VISTA_MAZOS = 0, VISTA_ANVERSO, VISTA_REVERSO, VISTA_FIN } vista_t;

typedef struct {
    vista_t vista;
    int16_t sel, fpp, n;
    n0_mazo_t mazos[MAX_MAZOS];
    // La sesión. En `cola`, las que quedan; la de delante es la primera.
    int16_t cola[POR_SESION], quedan, total;
    int16_t vistas, sabidas, perdidas;
    uint32_t bank_id, desde_ms;
    bool hay_p;
    n0_banco_pregunta_t p;
    char titulo[40], sub[MAX_MAZOS][24];
} estado_t;
_Static_assert(sizeof(estado_t) <= N0_ARENA_TARJETAS, "no cabe en su arena");

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->n = n0_estudio_mazos(c, DS_TARJETAS, e->mazos, MAX_MAZOS);
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    memset(c->estado, 0, sizeof(estado_t));
    est(c)->fpp = 8;  // el shell lo corrige
    releer(c);
    return N0_OK;
}

void n0_tarjetas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado && fpp > 0) est(c)->fpp = fpp;
}

static n0_err_t cambiaron_datos(n0_ctx_t *c, uint32_t ds) {
    (void)ds;
    // Con una sesión a medias no se toca nada: el mazo cambiaría debajo.
    if (est(c)->vista == VISTA_MAZOS) releer(c);
    return N0_OK;
}

static int16_t nuevas(const n0_mazo_t *m) { return m->preguntas > 0 ? (int16_t)(m->preguntas - m->vistas) : 0; }

// La de delante de la cola, leída cada vez: el documento es de la plataforma.
static void cargar(n0_ctx_t *c) {
    estado_t *e = est(c);
    const char *datos = NULL;
    size_t n = 0;
    e->vista = VISTA_ANVERSO;
    e->hay_p = c->sv->banco_bytes && c->sv->banco_bytes(c, e->mazos[e->sel].hash, &datos, &n) == N0_OK && datos &&
               n0_banco_pregunta(datos, n, e->cola[0], &e->p) && e->p.n_opciones > 0;
    if (!e->hay_p) return;
    e->bank_id = n0_banco_id(datos, n);
    e->desde_ms = c->sv->ahora_ms ? c->sv->ahora_ms(c) : 0;
}

static void empezar(n0_ctx_t *c) {
    estado_t *e = est(c);
    const n0_mazo_t *m = &e->mazos[e->sel];
    if (m->preguntas <= 0) return;
    // Al día, se puede repasar igual.
    int16_t quiere = (int16_t)(m->hoy + nuevas(m));
    if (quiere == 0 || quiere > POR_SESION) quiere = m->preguntas < POR_SESION && !quiere ? m->preguntas : POR_SESION;
    e->total = e->quedan = n0_estudio_elegir(c, m->hash, false, quiere, e->cola);
    e->vistas = e->sabidas = e->perdidas = 0;
    if (e->total) cargar(c);
}

static void contestar(n0_ctx_t *c, bool la_sabia) {
    estado_t *e = est(c);
    if (e->vistas < e->total) {  // la primera vez que sale
        e->vistas++;
        if (la_sabia) e->sabidas++;
        n0_diario_sumar(N0_DIARIO_TARJETAS, 1);
        const n0_respuesta_t r = {
            .question_id = e->p.question_id,
            .bank_id = e->bank_id,
            .tardo_ms = c->sv->ahora_ms ? c->sv->ahora_ms(c) - e->desde_ms : 0,
            .elegida = la_sabia ? 0 : 1,
            .acierto = la_sabia,
            .primera = e->vistas == 1,
        };
        if (!c->sv->test_respuesta || c->sv->test_respuesta(c, &r) != N0_OK) e->perdidas++;
    }
    const int16_t esta = e->cola[0];
    memmove(e->cola, e->cola + 1, sizeof(e->cola[0]) * (size_t)(e->quedan - 1));
    if (la_sabia) e->quedan--;
    else e->cola[e->quedan - 1] = esta;
    if (e->quedan > 0) {
        cargar(c);
        return;
    }
    e->vista = VISTA_FIN;
    n0_estudio_contar(c, &e->mazos[e->sel]);  // con lo que se acaba de contestar
}

static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) { return a == N0_ACT_ATRAS && est(c)->vista != VISTA_MAZOS; }

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_FILA) {
        const int16_t i = (int16_t)(e->sel / e->fpp * e->fpp + (int16_t)ev->arg);
        if (e->vista == VISTA_MAZOS && i < e->n) e->sel = i;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    if (e->vista != VISTA_MAZOS && (ev->accion == N0_ACT_ATRAS || !(e->hay_p || e->vista == VISTA_FIN))) {
        e->vista = VISTA_MAZOS;
        releer(c);
        return N0_OK;
    }
    switch (e->vista) {
        case VISTA_MAZOS:
            if (ev->accion == N0_ACT_ELEGIR && e->n > 0) empezar(c);
            else e->sel = n0_mover_sel(e->sel, e->n, e->fpp, ev->accion, (int16_t)(ev->repeat > 0 ? ev->repeat : 1));
            break;
        case VISTA_ANVERSO:
            if (ev->accion == N0_ACT_ELEGIR) e->vista = VISTA_REVERSO;
            break;
        case VISTA_REVERSO:
            if (ev->accion == N0_ACT_SIGUIENTE || ev->accion == N0_ACT_DERECHA) contestar(c, true);
            else if (ev->accion == N0_ACT_ANTERIOR || ev->accion == N0_ACT_IZQUIERDA) contestar(c, false);
            break;
        case VISTA_FIN:
            if (ev->accion == N0_ACT_ELEGIR) {
                e->vista = VISTA_MAZOS;
                releer(c);
            }
            break;
    }
    return N0_OK;
}

static void pintar_mazos(n0_vista_t *v, estado_t *e) {
    const int16_t p = n0_pantalla(v, "Tarjetas");
    if (e->n == 0) {
        n0_vacio(v, p, "Sin tarjetas", "Crea un mazo en el panel y sincroniza.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return;
    }
    const int16_t l = n0_lista(v, p, e->sel, (int16_t)(e->sel / e->fpp), (int16_t)((e->n + e->fpp - 1) / e->fpp), N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Mazos");
    for (int16_t i = 0; i < e->n; i++) {
        const n0_mazo_t *m = &e->mazos[i];
        const int16_t nue = nuevas(m);
        if (!m->bajado) snprintf(e->sub[i], sizeof(e->sub[i]), "Sin descargar");
        else if (m->preguntas <= 0) snprintf(e->sub[i], sizeof(e->sub[i]), "Vacío");
        else if (m->hoy > 0) snprintf(e->sub[i], sizeof(e->sub[i]), "%d para hoy", m->hoy);
        else if (nue > 0) snprintf(e->sub[i], sizeof(e->sub[i]), nue == 1 ? "%d nueva" : "%d nuevas", nue);
        else snprintf(e->sub[i], sizeof(e->sub[i]), "Al día");
        n0_fila(v, l, m->nombre, e->sub[i], !m->bajado ? N0_MARCA_SIN_ENTREGAR
                                            : m->hoy > 0 || nue > 0 ? N0_MARCA_PENDIENTE : N0_MARCA_HECHO);
    }
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Estudiar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    if (e->vista == VISTA_MAZOS) {
        pintar_mazos(v, e);
        return N0_OK;
    }
    const n0_mazo_t *m = &e->mazos[e->sel];
    if (e->vista == VISTA_FIN) {
        const int16_t pct = (int16_t)(100 * e->sabidas / e->total), p = n0_pantalla(v, "Repaso hecho");
        snprintf(e->sub[0], sizeof(e->sub[0]), "%d", pct);
        snprintf(e->sub[1], sizeof(e->sub[1]), "%d de %d", e->sabidas, e->total);
        const int16_t nota = n0_nota(v, p, e->sub[0], m->nombre, pct);
        n0_kv(v, nota, "Las sabías", e->sub[1]);
        if (nuevas(m) > 0) {
            snprintf(e->sub[2], sizeof(e->sub[2]), "%d", nuevas(m));
            n0_kv(v, nota, "Sin estrenar", e->sub[2]);
        }
        if (m->hay_plan && n0_estudio_hora(c)) {
            snprintf(e->sub[3], sizeof(e->sub[3]), "%d", m->manana);
            n0_kv(v, nota, "Para mañana", e->sub[3]);
        }
        if (e->perdidas) {
            snprintf(e->sub[4], sizeof(e->sub[4]), "%d", e->perdidas);
            n0_kv(v, nota, "Sin guardar", e->sub[4]);
        }
        const int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_ELEGIR, "Mazos");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->vistas < e->total) snprintf(e->titulo, sizeof(e->titulo), "Tarjeta %d de %d", e->vistas + 1, e->total);
    else snprintf(e->titulo, sizeof(e->titulo), e->quedan == 1 ? "Queda %d" : "Quedan %d", e->quedan);
    const int16_t p = n0_pantalla(v, e->titulo);
    if (!e->hay_p) {
        const char *por_que = c->sv->banco_por_que ? c->sv->banco_por_que(c) : NULL;
        n0_error(v, p, "TAR-01", "No se puede abrir", por_que && por_que[0] ? por_que : "Sincroniza para descargarlo otra vez.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    const bool vuelta = e->vista == VISTA_REVERSO;
    n0_tarjeta(v, p, e->p.enunciado, vuelta ? e->p.opciones[0] : NULL, vuelta ? "¿La sabías?" : m->nombre);
    const int16_t b = n0_barra(v, p);
    if (vuelta) {
        n0_accion(v, b, N0_ACT_ANTERIOR, "No");
        n0_accion(v, b, N0_ACT_SIGUIENTE, "Sí");
    } else {
        n0_accion(v, b, N0_ACT_ELEGIR, "Girar");
    }
    n0_accion(v, b, N0_ACT_ATRAS, "Dejarlo");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_ESTUDIO,
    .a_demanda = true,
    .subtitulo = "Repaso a dos caras",
    .texto = "Lee el anverso, piensa la respuesta y dale la vuelta. Las que no sabías vuelven hasta que "
             "salen, y las demás te las trae el día que toca.",
    .novedades = "Aplicación nueva.",
    .version = "0.9.16",
    .datos = "Panel web",
};

const n0_app_t n0_app_tarjetas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "tarjetas",
    .nombre = "Tarjetas",
    .capacidades = N0_CAP_STORE | N0_CAP_SYNC_STATUS | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiaron_datos,
    .retiene_atras = retiene_atras,
    .pintar = pintar,
};
