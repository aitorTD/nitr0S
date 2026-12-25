// horario — lo que toca a cada hora.
//
// Se abre por hoy, y arriba está lo único que se quiere saber con prisa: qué toca ahora,
// cuánto le queda y qué viene después. Debajo, el día hora a hora. OK cambia a la semana
// entera en una rejilla, y ahí el día elegido se lee abajo.
//
// Los botones laterales pasan de día y los del pulgar de semana, en las dos vistas.
//
// La hora se mira al PINTAR y no al recibir un evento: la pantalla se repinta sola cada
// minuto y «quedan 20 min» tiene que ir bajando. Va de cinco en cinco, para que el cristal
// no parpadee cada minuto; el cambio de una cosa a otra sí es en su minuto.

#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"
#include "registro.h"

#define SEMANAS 4

typedef struct {
    bool hay, semana;   // hay datos; se ve la semana entera
    int32_t hoy;        // días desde 1970, en hora de aquí; 0 si no hay hora de fiar
    int32_t dia;        // el que se mira
    int32_t ultimo;     // hasta dónde se puede ir
    int32_t minuto;     // de hoy
    n0_horario_dia_t dias[7];  // la semana de `dia`, de lunes a domingo
    n0_horario_dia_t manana;   // lo primero de mañana, para cuando se acaba hoy

    // Los textos. El árbol solo guarda punteros.
    char horas[7][N0_HORARIO_MAX][12];
    char corto[7][16], largo[7][40], cuanto[7][24];
    char titulo[48], detalle[80], queda[24], luego[24];
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static int32_t lunes_de(int32_t dia) { return dia - (n0_dia_semana(dia) + 6) % 7; }

static void leer_dia(n0_ctx_t *c, int32_t dia, n0_horario_dia_t *d) {
    estado_t *e = est(c);
    int32_t hasta = 0;
    memset(d, 0, sizeof(*d));
    e->hay = c->sv->horario && c->sv->horario(c, dia, d, &hasta) == N0_OK;
    // Más allá de lo que la Pi ha contado, un día podría tener algo suyo que aquí no
    // consta: no se enseña como si se supiera.
    const int32_t lunes = lunes_de(e->hoy), tope = lunes + SEMANAS * 7 - 1;
    e->ultimo = hasta < lunes + 6 ? lunes + 6 : hasta > tope ? tope : hasta;
}

static void cargar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (!e->hoy) return;
    leer_dia(c, e->hoy + 1, &e->manana);
    if (e->dia > e->ultimo) e->dia = e->ultimo;
    const int32_t lunes = lunes_de(e->dia);
    for (int i = 0; i < 7; i++) leer_dia(c, lunes + i, &e->dias[i]);
}

// Pone la hora al día. Al cambiar de fecha, quien miraba hoy sigue mirando hoy.
static void mirar_hora(n0_ctx_t *c) {
    estado_t *e = est(c);
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    if (c->sv->tablero_hora && c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
    const int64_t local = h.ahora_s > 0 ? h.ahora_s + h.desfase_s : 0;
    const int32_t hoy = (int32_t)(local / 86400);
    e->minuto = (int32_t)(local % 86400 / 60);
    if (hoy == e->hoy) return;
    if (e->dia == e->hoy || e->dia < lunes_de(hoy)) e->dia = hoy;
    e->hoy = hoy;
    cargar(c);
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    memset(c->estado, 0, sizeof(estado_t));
    mirar_hora(c);
    return N0_OK;
}

static n0_err_t cambiar_datos(n0_ctx_t *c, uint32_t dataset) {
    (void)dataset;
    cargar(c);
    return N0_OK;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) cargar(c);
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    mirar_hora(c);
    if (!e->hoy || !e->hay) return N0_OK;
    int32_t dia = e->dia;
    const int32_t lunes = lunes_de(e->hoy);
    switch (ev->accion) {
        // Del último día se vuelve al primero, y con las semanas igual.
        case N0_ACT_DERECHA:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR:
            dia = lunes + n0_mover_sel((int16_t)(dia - lunes), (int16_t)(e->ultimo - lunes + 1), 7, ev->accion,
                                       (int16_t)(ev->repeat > 1 ? ev->repeat : 1));
            break;
        case N0_ACT_ELEGIR: e->semana = !e->semana; break;
        case N0_ACT_ATRAS:
            // Desde la semana se vuelve a hoy, que es por donde se entró.
            e->semana = false;
            dia = e->hoy;
            break;
        default: return N0_OK;
    }
    if (dia != e->dia) {
        e->dia = dia;
        cargar(c);
    }
    return N0_OK;
}

static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    return a == N0_ACT_ATRAS && est(c)->semana;
}

// «35 MIN», «2 H» o «1 H 20», redondeado hacia arriba a cinco minutos.
static void duracion(char *out, size_t cap, const char *antes, int32_t min) {
    min = (min + 4) / 5 * 5;
    if (min < 60) snprintf(out, cap, "%s%d min", antes, (int)min);
    else if (min % 60 == 0) snprintf(out, cap, "%s%d h", antes, (int)(min / 60));
    else snprintf(out, cap, "%s%d h %02d", antes, (int)(min / 60), (int)(min % 60));
}

// «09:05»: cinco letras y el cero.
static void hora(char *out, int min) {
    const int h = min / 60, m = min % 60;
    const char t[6] = {(char)('0' + h / 10), (char)('0' + h % 10), ':',
                       (char)('0' + m / 10), (char)('0' + m % 10), 0};
    memcpy(out, t, sizeof(t));
}

// Los textos de un día y, colgados de `padre`, sus bloques.
static void bloques(estado_t *e, n0_vista_t *v, int16_t padre, int i) {
    const n0_horario_dia_t *d = &e->dias[i];
    const int32_t dia = lunes_de(e->dia) + i;
    for (int k = 0; k < d->n; k++) {
        const n0_bloque_t *b = &d->b[k];
        char *t = e->horas[i][k];
        hora(t, b->ini);
        t[5] = '-';
        hora(t + 6, b->fin);
        const n0_bloque_cuando_t cuando =
            dia < e->hoy || (dia == e->hoy && b->fin <= e->minuto) ? N0_BLOQUE_PASADO
            : dia == e->hoy && b->ini <= e->minuto                 ? N0_BLOQUE_AHORA
                                                                   : N0_BLOQUE_LUEGO;
        n0_bloque(v, padre, b->titulo, t, b->lugar, (int16_t)b->ini, (int16_t)b->fin, cuando);
    }
}

static void rotular(estado_t *e, int i) {
    const int32_t dia = lunes_de(e->dia) + i;
    int dd, mm;
    n0_dia_civil(dia, &dd, &mm);
    const char *nombre = N0_DIAS_SEMANA[n0_dia_semana(dia)];
    const char *cual = dia == e->hoy ? "Hoy · " : dia == e->hoy + 1 ? "Mañana · " : "";
    snprintf(e->largo[i], sizeof(e->largo[i]), "%s%s %d %s", cual, nombre, dd, N0_MESES_CORTOS[mm - 1]);
    // Tres letras, que en «Miércoles» y «Sábado» son cuatro bytes.
    int bytes = 0;
    for (int l = 0; l < 3; l++) {
        uint32_t cp;
        bytes += n0_utf8(nombre + bytes, &cp);
    }
    char tres[8];
    snprintf(tres, sizeof(tres), "%.*s", bytes, nombre);
    char may[8];
    n0_mayusculas(may, sizeof(may), dia == e->hoy ? "Hoy" : tres);
    snprintf(e->corto[i], sizeof(e->corto[i]), "%s %d", may, dd);
    const int n = e->dias[i].n;
    if (n == 0) snprintf(e->cuanto[i], sizeof(e->cuanto[i]), "LIBRE");
    else snprintf(e->cuanto[i], sizeof(e->cuanto[i]), "%d %s", n, n == 1 ? "ACTIVIDAD" : "ACTIVIDADES");
}

static void ahora(estado_t *e, n0_vista_t *v, int16_t h, const n0_horario_dia_t *d) {
    const int32_t m5 = e->minuto - e->minuto % 5;
    const int a = n0_horario_ahora(d, (int)e->minuto), s = n0_horario_luego(d, (int)e->minuto);
    const char *que = "Libre", *luego = NULL;
    int16_t va = -1;
    e->queda[0] = 0;
    if (a >= 0) {
        const n0_bloque_t *b = &d->b[a];
        que = b->titulo;
        char x[6], y[6];
        hora(x, b->ini);
        hora(y, b->fin);
        snprintf(e->detalle, sizeof(e->detalle), "%s-%s%s%s", x, y, b->lugar[0] ? " · " : "", b->lugar);
        const int32_t queda = b->fin - m5;
        duracion(e->queda, sizeof(e->queda), queda > 55 && queda < 116 ? "Queda " : "Quedan ", queda);
        const int32_t lleva = m5 > b->ini ? m5 - b->ini : 0;
        va = (int16_t)(lleva * 1000 / (b->fin - b->ini));
    } else if (s >= 0) {
        char x[6];
        hora(x, d->b[s].ini);
        snprintf(e->detalle, sizeof(e->detalle), "Hasta las %s", x);
        duracion(e->queda, sizeof(e->queda), "", d->b[s].ini - m5);
    } else {
        que = "Sin más actividades";
        snprintf(e->detalle, sizeof(e->detalle), "%s", e->manana.n ? "" : "Mañana libre");
    }
    if (s >= 0) {
        char x[6];
        hora(x, d->b[s].ini);
        snprintf(e->luego, sizeof(e->luego), "Después %s", x);
        luego = d->b[s].titulo;
    } else if (a < 0 && e->manana.n) {
        char x[6];
        hora(x, e->manana.b[0].ini);
        snprintf(e->luego, sizeof(e->luego), "Mañana %s", x);
        luego = e->manana.b[0].titulo;
        snprintf(e->detalle, sizeof(e->detalle), "Mañana a las %s", x);
    }
    char t[24];
    snprintf(t, sizeof(t), "%s", e->queda);
    n0_mayusculas(e->queda, sizeof(e->queda), t);
    snprintf(t, sizeof(t), "%s", e->luego);
    n0_mayusculas(e->luego, sizeof(e->luego), t);
    n0_horario_ahora_vista(v, h, que, e->detalle, e->queda, va, e->luego, luego);
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    mirar_hora(c);
    int16_t p = n0_pantalla(v, "Horario");
    const char *falta = !e->hoy ? "Sin fecha" : "Sin horario";
    if (!e->hoy || !e->hay) {
        n0_vacio(v, p, falta, !e->hoy ? "Sincroniza para ajustar la hora."
                                      : "Añádelo en el panel web y sincroniza el dispositivo.");
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    const int32_t lunes = lunes_de(e->dia);
    const int16_t sem = (int16_t)((lunes - lunes_de(e->hoy)) / 7);
    const int16_t sems = (int16_t)((e->ultimo - lunes_de(e->hoy)) / 7 + 1);
    const int i = (int)(e->dia - lunes);
    if (e->semana) {
        int d1, m1, d2, m2;
        n0_dia_civil(lunes, &d1, &m1);
        n0_dia_civil(lunes + 6, &d2, &m2);
        if (m1 == m2) snprintf(e->titulo, sizeof(e->titulo), "Del %d al %d %s", d1, d2, N0_MESES_CORTOS[m2 - 1]);
        else snprintf(e->titulo, sizeof(e->titulo), "Del %d %s al %d %s", d1, N0_MESES_CORTOS[m1 - 1], d2,
                      N0_MESES_CORTOS[m2 - 1]);
        int16_t s = n0_semana(v, p, e->titulo, (int16_t)i, sem, sems);
        for (int k = 0; k < 7; k++) {
            rotular(e, k);
            bloques(e, v, n0_semana_dia(v, s, e->corto[k], e->largo[k], e->cuanto[k], lunes + k == e->hoy), k);
        }
    } else {
        const bool es_hoy = e->dia == e->hoy;
        rotular(e, i);
        const n0_horario_dia_t *d = &e->dias[i];
        int16_t h = n0_horario(v, p, e->largo[i], e->cuanto[i],
                               (int16_t)(es_hoy ? e->minuto - e->minuto % 5 : -1), sem, sems);
        if (es_hoy && d->n) ahora(e, v, h, d);
        bloques(e, v, h, i);
        if (d->n == 0) n0_vacio(v, p, "Día libre",
                                "Sin actividades.");
    }

    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Día anterior");
    n0_accion(v, b, N0_ACT_DERECHA, "Día siguiente");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, e->semana ? "Día" : "Semana");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_ESTUDIO,
    .subtitulo = "Agenda diaria y semanal",
    .texto = "Revisa de un vistazo tu horario, cuánto queda y lo que viene después. También se ve la semana entera.",
    .novedades = "Vista semanal y días con horario propio.",
    .version = "0.9.4",
    .datos = "Panel web",
};

const n0_app_t n0_app_horario = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "horario",
    .nombre = "Horario",
    .capacidades = N0_CAP_STORE | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiar_datos,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};
