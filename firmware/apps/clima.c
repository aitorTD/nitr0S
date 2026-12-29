// clima — el tiempo de la semana.
//
// Todo en una pantalla: arriba el día elegido, en medio sus horas y abajo los siete
// días. Moverse por los días cambia lo de arriba; no hay nada que abrir ni que cerrar.
//
// De HOY se enseña la temperatura de ahora y las veinticuatro horas que vienen, que
// cruzan la medianoche: a las nueve de la noche las horas de hoy ya no le sirven a
// nadie. De mañana, el día entero. AEMET no da más horas: de los dos días que siguen, el
// cielo de la mañana y el de la tarde.
//
// Los días que ya han pasado no salen. Un aparato que lleva tres días sin red enseña los
// que le quedan, y dice de cuándo son los datos.

#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"
#include "comun.h"
#include "registro.h"

#define DIAS 7
#define TRAMOS 8

typedef struct {
    bool hay;  // hay medida
    n0_tiempo_dato_t t;
    n0_prevision_t p;
    int16_t sel, n;     // sobre los días que quedan
    int16_t hoy;        // cuál de los de la previsión es hoy; -1 si no se sabe
    int16_t primero;    // el primero que se enseña
    int32_t minuto;     // de hoy, hora local

    // Los textos. El árbol solo guarda punteros.
    char pantalla[40], titulo[48], temp[16], medido[32];
    char max[16], min[16], prob[8], litros[16], viento[16], humedad[8], sale[16], pone[16];
    char hora[TRAMOS][16], grados[TRAMOS][16];
    char dia[DIAS][20], dmax[DIAS][16], dmin[DIAS][16];
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    memset(&e->p, 0, sizeof(e->p));
    e->hay = c->sv->clima && c->sv->clima(c, &e->t, &e->p) == N0_OK;
    if (!e->hay) e->p.n_dias = 0;

    // Sin hora de fiar, «hoy» es el día en que se midió: es lo último que se sabe.
    const int64_t sabe = n0_hora(c)->ahora_s, ahora = sabe > 0 ? sabe : e->t.medido_s;
    const int64_t local = ahora + e->p.desfase_s;
    e->minuto = (int32_t)(local % 86400 / 60);
    int64_t hoy = local / 86400 - e->p.primer;
    // Un reloj atrasado respecto a la previsión no sabe qué día es: se enseña entera.
    e->hoy = (int16_t)(hoy < 0 || e->p.n_dias == 0 ? -1 : hoy > 99 ? 99 : hoy);
    e->primero = e->hoy < 0 ? 0 : e->hoy;
    e->n = (int16_t)(e->p.n_dias - e->primero);
    if (e->n < 0) e->n = 0;
    if (e->n > DIAS) e->n = DIAS;
    if (e->sel >= e->n) e->sel = 0;
}

static void grados(char *out, size_t cap, int g) { snprintf(out, cap, "%d°", g); }

static void pct(char *out, size_t cap, uint8_t v) {
    if (v == N0_CLIMA_SIN_DATO) snprintf(out, cap, "—");
    else snprintf(out, cap, "%d%%", v);
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    releer(c);
    return N0_OK;
}

static n0_err_t cambiar_datos(n0_ctx_t *c, uint32_t dataset) {
    (void)dataset;
    releer(c);
    return N0_OK;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    // También con una tecla: la app puede llevar abierta desde ayer.
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS || ev->tipo == N0_EV_ACCION) releer(c);
    if (ev->tipo == N0_EV_FILA && (int16_t)ev->arg < e->n) e->sel = (int16_t)ev->arg;
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR: e->sel = n0_mover_sel(e->sel, e->n, 1, ev->accion, (int16_t)(ev->repeat > 0 ? ev->repeat : 1)); break;
        case N0_ACT_ELEGIR: e->sel = 0; break;
        default: break;
    }
    return N0_OK;
}

static void vacia(n0_ctx_t *c, n0_vista_t *v, int16_t p) {
    estado_t *e = est(c);
    if (!e->hay)
        n0_vacio(v, p, "Sin datos", "Sincroniza para descargar la previsión.");
    else if (e->p.n_dias == 0)
        n0_vacio(v, p, "Sin previsión", "Actualiza el servidor y sincroniza.");
    else
        n0_vacio(v, p, "Previsión desactualizada", "Sincroniza para actualizarla.");
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    if (e->p.ciudad[0]) snprintf(e->pantalla, sizeof(e->pantalla), "Tiempo · %s", e->p.ciudad);
    else snprintf(e->pantalla, sizeof(e->pantalla), "Tiempo");
    int16_t p = n0_pantalla(v, e->pantalla);
    if (e->n == 0) {
        vacia(c, v, p);
        return N0_OK;
    }

    const int16_t i = (int16_t)(e->primero + e->sel);
    const n0_clima_dia_t *d = &e->p.dias[i];
    const bool es_hoy = i == e->hoy;
    int32_t num = e->p.primer + i;
    int dd, mm;
    n0_dia_civil(num, &dd, &mm);
    const char *cual = es_hoy ? "Hoy" : i == e->hoy + 1 && e->hoy >= 0 ? "Mañana" : NULL;
    snprintf(e->titulo, sizeof(e->titulo), "%s%s%s %d %s", cual ? cual : "", cual ? " · " : "",
             N0_DIAS_SEMANA[n0_dia_semana(num)], dd, N0_MESES_CORTOS[mm - 1]);

    // La de ahora solo si es de ahora: con más de seis horas, el máximo del día es más
    // verdad que una medida vieja. Es el mismo corte que usa la portada.
    const int64_t medido = e->t.medido_s + e->p.desfase_s;
    const int64_t hace = ((int64_t)e->p.primer + e->hoy) * 86400 + e->minuto * 60 - medido;
    const bool actual = es_hoy && e->t.medido_s > 0 && hace < 6 * 3600;
    uint8_t cielo = actual && e->t.fino < N0_FINO__N ? e->t.fino : d->cielo;
    grados(e->temp, sizeof(e->temp), actual ? e->t.grados : d->max);
    int16_t n = n0_clima(v, p, e->sel, e->titulo, e->temp, n0_cielo_nombre(cielo),
                         n0_cielo_icono(cielo, actual && n0_clima_noche(d, (int)e->minuto)));

    // De quién y de cuándo son los datos. Los de antes de AEMET no dicen cuándo se elaboraron.
    const bool aemet = e->p.elaborada_s > 0;
    const int64_t datos = aemet ? e->p.elaborada_s + e->p.desfase_s : medido;
    int md, mmes;
    n0_dia_civil((int32_t)(datos / 86400), &md, &mmes);
    if (e->hoy >= 0 && datos / 86400 == e->p.primer + e->hoy)
        snprintf(e->medido, sizeof(e->medido), "%02d:%02d", (int)(datos % 86400 / 3600),
                 (int)(datos % 3600 / 60));
    else
        snprintf(e->medido, sizeof(e->medido), "%d %s", md, N0_MESES_CORTOS[mmes - 1]);
    if (e->t.medido_s > 0) n0_clima_dato(v, n, aemet ? "AEMET" : "DATOS", e->medido, "");

    // Los dos primeros van sin dibujo, al lado del número grande.
    grados(e->max, sizeof(e->max), d->max);
    grados(e->min, sizeof(e->min), d->min);
    n0_clima_dato(v, n, "MÁX", e->max, NULL);
    n0_clima_dato(v, n, "MÍN", e->min, NULL);
    pct(e->prob, sizeof(e->prob), d->prob);
    if (i >= e->p.n_litros) snprintf(e->litros, sizeof(e->litros), "—");
    else snprintf(e->litros, sizeof(e->litros), "%d,%d mm", d->litros / 10, d->litros % 10);
    if (d->viento == N0_CLIMA_SIN_DATO) snprintf(e->viento, sizeof(e->viento), "—");
    else snprintf(e->viento, sizeof(e->viento), "%d km/h", d->viento);
    pct(e->humedad, sizeof(e->humedad),
        actual && e->t.humedad >= 0 ? (uint8_t)e->t.humedad : d->humedad);
    snprintf(e->sale, sizeof(e->sale), "%d:%02d", d->amanece / 60 % 24, d->amanece % 60);
    snprintf(e->pone, sizeof(e->pone), "%d:%02d", d->anochece / 60 % 24, d->anochece % 60);
    n0_clima_dato(v, n, "Lluvia", e->prob, "dato-paraguas");
    n0_clima_dato(v, n, "Cantidad", e->litros, "dato-gota");
    n0_clima_dato(v, n, "Viento", e->viento, "dato-viento");
    n0_clima_dato(v, n, "Humedad", e->humedad, "dato-humedad");
    n0_clima_dato(v, n, "Amanece", e->sale, "dato-amanece");
    n0_clima_dato(v, n, "Anochece", e->pone, "dato-anochece");

    // Las horas. El día que no las tiene enteras valen más su mañana y su tarde; hoy, en cuanto
    // quedan unas pocas.
    const int desde = i * 8 + (es_hoy ? (int)(e->minuto / 180) : 0), quedan = e->p.n_tramos - desde;
    const bool pocas = quedan < (es_hoy ? 3 : TRAMOS) && i < e->p.n_mitades;
    bool medios = false;
    for (int k = es_hoy && e->minuto >= 720; pocas && k < 2; k++) {
        const n0_clima_mitad_t *m = &e->p.mitades[i][k];
        if (m->cielo >= N0_FINO__N) continue;
        medios = true;
        n0_medio_dia(v, n, k ? "Tarde" : "Mañana", n0_cielo_nombre(m->cielo), n0_cielo_icono(m->cielo, false),
                     m->prob == N0_CLIMA_SIN_DATO ? -1 : m->prob);
    }
    for (int k = 0; !medios && k < TRAMOS && k < quedan; k++) {
        const n0_clima_tramo_t *t = &e->p.tramos[desde + k];
        const int di = (desde + k) / 8, h = (desde + k) % 8 * 3;
        if (es_hoy && k == 0) snprintf(e->hora[k], sizeof(e->hora[k]), "YA");
        else snprintf(e->hora[k], sizeof(e->hora[k]), "%02d H", h);
        grados(e->grados[k], sizeof(e->grados[k]), t->grados);
        n0_tramo(v, n, e->hora[k], e->grados[k],
                 n0_cielo_icono(t->cielo, n0_clima_noche(&e->p.dias[di], h * 60 + 90)),
                 t->prob == N0_CLIMA_SIN_DATO ? -1 : t->prob);
    }
    for (int k = 0; k < e->n; k++) {
        const n0_clima_dia_t *x = &e->p.dias[e->primero + k];
        num = e->p.primer + e->primero + k;
        n0_dia_civil(num, &dd, &mm);
        // Tres letras, que en «Miércoles» y «Sábado» son cuatro bytes.
        const char *nombre = N0_DIAS_SEMANA[n0_dia_semana(num)];
        int bytes = 0;
        for (int l = 0; l < 3; l++) {
            uint32_t cp;
            bytes += n0_utf8(nombre + bytes, &cp);
        }
        snprintf(e->dia[k], sizeof(e->dia[k]), "%.*s %d", bytes, nombre, dd);
        grados(e->dmax[k], sizeof(e->dmax[k]), x->max);
        grados(e->dmin[k], sizeof(e->dmin[k]), x->min);
        n0_dia(v, n, e->dia[k], e->dmax[k], e->dmin[k], n0_cielo_icono(x->cielo, false),
               x->prob == N0_CLIMA_SIN_DATO ? -1 : x->prob);
    }

    int16_t b = n0_barra(v, p);
    n0_accion_mover(v, b, "Día anterior", "Día siguiente", true);
    if (e->sel > 0) n0_accion(v, b, N0_ACT_ELEGIR, e->hoy >= 0 ? "Hoy" : "Primero");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "Previsión semanal",
    .texto = "Temperatura, lluvia, viento y humedad para los próximos siete días, con la previsión de AEMET.",
    .novedades = "Previsión de AEMET, con un icono para cada estado del cielo.",
    .version = "0.9.36",
    .datos = "AEMET",
};

const n0_app_t n0_app_clima = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "clima",
    .nombre = "Tiempo",
    .capacidades = N0_CAP_STORE | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiar_datos,
    .pintar = pintar,
};
