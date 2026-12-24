// calendario — los eventos, en un mes.
//
// Con el estilo del calendario del iPhone, que es lo que pidió el autor: el mes arriba, un
// punto bajo los días que tienen algo y, debajo, lo del día elegido con su hora. Los eventos
// se escriben en el panel web o los pone el agente; aquí se miran. Los recordatorios salen
// también en su día, con un aro en vez de un punto y una campana en su fila.
//
// Los botones del canto pasan de día y los del pulgar bajan y suben una semana, que en la
// rejilla es una fila: igual que en el inicio. OK salta al siguiente día que tenga algo, y
// mantenerlo vuelve a hoy.

#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/repetir.h"
#include "../nucleo/vista.h"
#include "registro.h"

typedef struct {
    int32_t hoy;  // días desde 1970, en hora de aquí; 0 si no hay hora de fiar
    int32_t dia;  // el que se mira
    n0_calendario_t c;

    // Los textos. El árbol solo guarda punteros.
    char anyo[12], titulo[40], puntos[32];
    char cuando[N0_CAL_CITAS][16], hasta[N0_CAL_CITAS][32];
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void cargar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (!e->hoy) return;
    memset(&e->c, 0, sizeof(e->c));
    if (c->sv->calendario) c->sv->calendario(c, n0_mes_dia(n0_mes_de(e->dia, NULL), 1), e->dia, &e->c);
}

// Pone la hora al día. Al cambiar de fecha, quien miraba hoy sigue mirando hoy.
static void mirar_hora(n0_ctx_t *c) {
    estado_t *e = est(c);
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    if (c->sv->tablero_hora && c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
    const int32_t hoy = h.ahora_s > 0 ? (int32_t)((h.ahora_s + h.desfase_s) / 86400) : 0;
    if (hoy == e->hoy) return;
    if (e->dia == e->hoy || !hoy) e->dia = hoy;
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

// Un año a cada lado, y nunca donde la Pi no haya contado: un día sin punto se leería como
// libre. Sin nada de la Pi es un calendario de pared, y vale igual.
static void limites(const estado_t *e, int32_t *desde, int32_t *ultimo) {
    *desde = e->hoy - 366;
    *ultimo = e->hoy + 366;
    if (e->c.ultimo <= e->hoy) return;
    *desde = e->c.desde < e->hoy ? e->c.desde : e->hoy;
    *ultimo = e->c.ultimo;
}

// El siguiente día con algo. Tras el último, hoy: así dar a OK recorre lo que viene y vuelve a
// empezar.
static int32_t proximo(const estado_t *e) {
    int32_t desde, ultimo;
    limites(e, &desde, &ultimo);
    return e->c.siguiente && e->c.siguiente <= ultimo ? e->c.siguiente : e->hoy;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) cargar(c);
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    mirar_hora(c);
    if (!e->hoy) return N0_OK;
    int32_t dia = e->dia;
    const int32_t paso = ev->repeat > 1 ? ev->repeat : 1;
    switch (ev->accion) {
        case N0_ACT_DERECHA: dia += paso; break;
        case N0_ACT_IZQUIERDA: dia -= paso; break;
        case N0_ACT_SIGUIENTE: dia += 7 * paso; break;
        case N0_ACT_ANTERIOR: dia -= 7 * paso; break;
        case N0_ACT_ELEGIR: dia = proximo(e); break;
        case N0_ACT_ELEGIR_LARGO: dia = e->hoy; break;
        default: return N0_OK;
    }
    int32_t desde, ultimo;
    limites(e, &desde, &ultimo);
    if (dia < desde) dia = desde;
    if (dia > ultimo) dia = ultimo;
    if (dia != e->dia) {
        e->dia = dia;
        cargar(c);
    }
    return N0_OK;
}

// «09:05», y las doce de la noche del final son las 00:00.
static void hora(char *out, size_t cap, const char *antes, int min) {
    snprintf(out, cap, "%s%02d:%02d", antes, min / 60 % 24, min % 60);
}

static void colgar(estado_t *e, n0_vista_t *v, int16_t mes, int i) {
    const n0_cita_t *q = &e->c.citas[i];
    char *cuando = e->cuando[i], *hasta = e->hasta[i];
    if (q->aviso) {
        const char *cada = n0_repite_nombre(q->repite);
        hora(cuando, sizeof(e->cuando[i]), "", q->ini);
        snprintf(hasta, sizeof(e->hasta[i]), "Recordatorio%s%s", cada ? " · " : "", cada ? cada : "");
        n0_cita_aviso(v, mes, q->titulo, cuando, hasta);
        return;
    }
    const bool entero = q->ini == N0_CAL_SIN_HORA, empieza = q->dia == e->dia, acaba = q->hasta == e->dia;
    hasta[0] = 0;
    if (!entero && acaba && !empieza && q->fin != N0_CAL_SIN_HORA) {
        hora(cuando, sizeof(e->cuando[i]), "HASTA ", q->fin);
    } else {
        if (entero || !empieza) snprintf(cuando, sizeof(e->cuando[i]), "TODO EL DÍA");
        else hora(cuando, sizeof(e->cuando[i]), "", q->ini);
        if (!acaba) {
            int d, m;
            char t[24];
            n0_dia_civil(q->hasta, &d, &m);
            snprintf(t, sizeof(t), "Hasta %d %s", d, N0_MESES_CORTOS[m - 1]);
            n0_mayusculas(hasta, (int)sizeof(e->hasta[i]), t);
        } else if (!entero && q->fin != N0_CAL_SIN_HORA) {
            hora(hasta, sizeof(e->hasta[i]), "", q->fin);
        }
    }
    n0_cita(v, mes, q->titulo, cuando, q->lugar, hasta);
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    mirar_hora(c);
    int16_t p = n0_pantalla(v, "Calendario");
    if (!e->hoy) {
        n0_vacio(v, p, "Sin fecha", "Sincroniza para poner el reloj en hora.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    int d = 0;
    const int32_t mes = n0_mes_de(e->dia, &d), uno = n0_mes_dia(mes, 1);
    const int largo = n0_mes_largo(mes);
    for (int i = 0; i < largo; i++)
        e->puntos[i] = (char)('0' + (e->c.cuantas[i] > 3 ? 3 : e->c.cuantas[i]) + (e->c.avisos[i] ? 4 : 0));
    e->puntos[largo] = 0;
    snprintf(e->anyo, sizeof(e->anyo), "%d", (int)(mes / 12));
    const char *cual = e->dia == e->hoy ? "Hoy · " : e->dia == e->hoy + 1 ? "Mañana · " : "";
    snprintf(e->titulo, sizeof(e->titulo), "%s%s %d %s", cual, N0_DIAS_SEMANA[n0_dia_semana(e->dia)], d,
             N0_MESES_CORTOS[mes % 12]);
    const int32_t de_hoy = e->hoy - uno + 1;
    int16_t n = n0_mes(v, p, N0_MESES[mes % 12], e->anyo, e->titulo, e->puntos,
                       (int16_t)((n0_dia_semana(uno) + 6) % 7), (int16_t)d,
                       (int16_t)(de_hoy >= 1 && de_hoy <= largo ? de_hoy : 0), (int16_t)(e->c.total - e->c.n));
    for (int i = 0; i < e->c.n; i++) colgar(e, v, n, i);

    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Día anterior");
    n0_accion(v, b, N0_ACT_DERECHA, "Día siguiente");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Sem -");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Sem +");
    n0_accion(v, b, N0_ACT_ELEGIR, proximo(e) != e->hoy ? "Próximo" : "Hoy");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Hoy");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "Eventos y recordatorios",
    .texto = "Un mes entero con los días que tienen algo, y debajo lo del día que elijas.",
    .novedades = "Los recordatorios salen en su día, con un aro y una campana. Los diarios no.",
    .version = "0.9.28",
    .datos = "Panel web",
};

const n0_app_t n0_app_calendario = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "calendario",
    .nombre = "Calendario",
    .capacidades = N0_CAP_STORE | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiar_datos,
    .pintar = pintar,
};
