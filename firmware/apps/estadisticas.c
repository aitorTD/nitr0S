// estadisticas — lo que haces con el aparato, por día, semana, mes y desde siempre.
//
// Las cuentas las lleva nucleo/diario.c y cada app apunta lo suyo. Aquí se miran: la lista con
// lo de esta semana, la gráfica de cada cosa —con el dibujo del historial del Pomodoro— y los
// libros terminados. En la gráfica los laterales y OK pasan a otra cosa y los del pulgar cambian de
// periodo.

#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/calendario.h"
#include "../nucleo/clima.h"
#include "../nucleo/diario.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"
#include "registro.h"

typedef enum { P_LISTA = 0, P_GRAFICA, P_LIBROS } pantalla_t;

// En el orden de la lista. `con` es lo que sale de primera cifra en la gráfica.
static const struct {
    const char *icono, *nombre, *con;
    uint8_t que;
    int8_t de;  // la cuenta de `con`, o -1
    bool tiempo;
} COSAS[] = {
    {"libros", "Lectura", "Páginas", N0_DIARIO_LECTURA_S, N0_DIARIO_PAGINAS, true},
    {"leido", "Libros leídos", NULL, N0_DIARIO_LIBROS, -1, false},
    {"pomodoro", "Enfoque", "Sesiones", N0_DIARIO_ENFOQUE_S, N0_DIARIO_SESIONES, true},
    {"tests", "Preguntas de test", "Aciertos", N0_DIARIO_PREGUNTAS, N0_DIARIO_ACIERTOS, false},
    {"tarjetas", "Tarjetas", NULL, N0_DIARIO_TARJETAS, -1, false},
    {"tareas", "Recordatorios", NULL, N0_DIARIO_RECORDATORIOS, -1, false},
    {"noticias", "Noticias leídas", NULL, N0_DIARIO_NOTICIAS, -1, false},
    {"listas", "Compra", NULL, N0_DIARIO_COMPRA, -1, false},
};
#define N_COSAS ((int16_t)(sizeof(COSAS) / sizeof(COSAS[0])))
#define COSA_LIBROS 1
#define BARRAS 31
#define MESES 12
#define POR_PAGINA 9

typedef struct {
    pantalla_t pantalla;
    int16_t cosa, pestana, sel, fpp;
    int32_t hoy;

    char semana[N_COSAS][16];
    // Los de la página que se ve.
    n0_terminado_t libros[POR_PAGINA];
    int16_t n_libros;  // todos
    char cuando[POR_PAGINA][16], contador[16];
    // Lo de la gráfica, que se calcula al cambiar y no al pintar.
    uint32_t alto[BARRAS];
    int16_t n, ahora;
    char barra[BARRAS][4], total[24], periodo[24], cifra[3][16], escala[24];
} estado_t;
_Static_assert(sizeof(estado_t) <= 2048 - 64, "no cabe en su arena");

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void tiempo(char *out, size_t cap, uint32_t s) {
    const unsigned m = (unsigned)((s + 30) / 60);
    if (m < 60) snprintf(out, cap, "%u min", m);
    else if (m < 6000) snprintf(out, cap, "%u h %02u", m / 60, m % 60);
    else snprintf(out, cap, "%u h", m / 60);
}

static void cifra(char *out, size_t cap, int cosa, uint32_t v) {
    if (COSAS[cosa].tiempo) tiempo(out, cap, v);
    else snprintf(out, cap, "%u", (unsigned)v);
}

static int32_t lunes(int32_t dia) { return dia - (n0_dia_semana(dia) + 6) % 7; }

static uint32_t suma(n0_diario_que_t que, int32_t desde, int n) {
    uint32_t v[BARRAS], s = 0;
    n0_diario_serie(que, desde, n, v);
    for (int i = 0; i < n; i++) s += v[i];
    return s;
}

static void hacer_lista(estado_t *e) {
    for (int i = 0; i < N_COSAS && e->hoy; i++) {
        if (i == COSA_LIBROS)
            snprintf(e->semana[i], sizeof(e->semana[i]), "%u en total", (unsigned)n0_diario_total(N0_DIARIO_LIBROS));
        else cifra(e->semana[i], sizeof(e->semana[i]), i, suma((n0_diario_que_t)COSAS[i].que, lunes(e->hoy), 7));
    }
}

static void hacer_grafica(estado_t *e) {
    const n0_diario_que_t que = (n0_diario_que_t)COSAS[e->cosa].que;
    const bool con = COSAS[e->cosa].de >= 0;
    uint32_t v = 0, segunda = 0, max = 0;
    int activos = 0, dd = 1, mm = 1;
    memset(e->barra, 0, sizeof(e->barra));
    n0_dia_civil(e->hoy, &dd, &mm);
    if (e->pestana == 3) {
        const int32_t mes = n0_mes_de(e->hoy, NULL);
        e->n = MESES;
        e->ahora = MESES - 1;
        for (int i = 0; i < MESES; i++) {
            const int32_t m = mes - (MESES - 1 - i);
            int d = 1, cual = 1;
            e->alto[i] = n0_diario_mes(que, m);
            n0_dia_civil(n0_mes_dia(m, 1), &d, &cual);
            snprintf(e->barra[i], sizeof(e->barra[i]), "%c", "EFMAMJJASOND"[cual - 1]);
        }
        v = n0_diario_total(que);
        if (con) segunda = n0_diario_total((n0_diario_que_t)COSAS[e->cosa].de);
        snprintf(e->periodo, sizeof(e->periodo), "Desde siempre");
    } else {
        // Hoy se enseña dentro de su semana.
        const bool mes = e->pestana == 2;
        const int32_t desde = mes ? e->hoy - dd + 1 : lunes(e->hoy);
        e->n = mes ? (int16_t)(n0_mes_dia(n0_mes_de(e->hoy, NULL) + 1, 1) - desde) : 7;
        e->ahora = (int16_t)(e->hoy - desde);
        n0_diario_serie(que, desde, e->n, e->alto);
        for (int i = 0; i < e->n; i++) {
            v += e->alto[i];
            if (e->alto[i]) activos++;
            if (!mes) snprintf(e->barra[i], sizeof(e->barra[i]), "%c", "LMXJVSD"[i]);
            else if (i % 7 == 0) snprintf(e->barra[i], sizeof(e->barra[i]), "%d", i + 1);
        }
        if (e->pestana == 0) v = e->alto[e->ahora];
        if (con) segunda = e->pestana == 0 ? suma((n0_diario_que_t)COSAS[e->cosa].de, e->hoy, 1)
                                           : suma((n0_diario_que_t)COSAS[e->cosa].de, desde, e->n);
        if (e->pestana == 0) snprintf(e->periodo, sizeof(e->periodo), "%d %s", dd, N0_MESES_CORTOS[mm - 1]);
        else snprintf(e->periodo, sizeof(e->periodo), mes ? "Este mes" : "Esta semana");
    }
    for (int i = 0; i < e->n; i++)
        if (e->alto[i] > max) max = e->alto[i];
    cifra(e->total, sizeof(e->total), e->cosa, v);

    // De los test lo que importa es cuántas se aciertan.
    if (que == N0_DIARIO_PREGUNTAS) snprintf(e->cifra[0], sizeof(e->cifra[0]), v ? "%u%%" : "-", (unsigned)(v ? segunda * 100 / v : 0));
    else snprintf(e->cifra[0], sizeof(e->cifra[0]), "%u", (unsigned)segunda);
    if (e->pestana == 1 || e->pestana == 2) cifra(e->cifra[1], sizeof(e->cifra[1]), e->cosa, activos ? v / (uint32_t)activos : 0);
    else cifra(e->cifra[1], sizeof(e->cifra[1]), e->cosa, max);
    const int r = n0_diario_racha(que);
    snprintf(e->cifra[2], sizeof(e->cifra[2]), r == 1 ? "%d día" : "%d días", r);

    e->escala[0] = 0;
    if (max) {
        char t[16];
        cifra(t, sizeof(t), e->cosa, max);
        snprintf(e->escala, sizeof(e->escala), "máx. %s", t);
    }
    for (int i = 0; i < e->n; i++) e->alto[i] = max ? (uint32_t)((uint64_t)e->alto[i] * 100 / max) : 0;
}

static void hacer_libros(estado_t *e) {
    e->n_libros = (int16_t)n0_diario_total(N0_DIARIO_LIBROS);
    if (e->sel >= e->n_libros) e->sel = e->n_libros ? (int16_t)(e->n_libros - 1) : 0;
    memset(e->libros, 0, sizeof(e->libros));
    n0_diario_terminados(e->sel / e->fpp * e->fpp, e->libros, e->fpp);
    for (int i = 0; i < e->fpp; i++) {
        int d = 1, m = 1;
        n0_dia_civil(e->libros[i].dia, &d, &m);
        // De hace casi un año o más, el año también.
        if (e->hoy - e->libros[i].dia < 330) snprintf(e->cuando[i], sizeof(e->cuando[i]), "%d %s", d, N0_MESES_CORTOS[m - 1]);
        else snprintf(e->cuando[i], sizeof(e->cuando[i]), "%s %d", N0_MESES_CORTOS[m - 1], (int)(n0_mes_de(e->libros[i].dia, NULL) / 12));
    }
    snprintf(e->contador, sizeof(e->contador), "TOTAL: %d", e->n_libros);
}

static void hacer(estado_t *e) {
    e->hoy = n0_diario_hoy();
    if (!e->hoy) return;
    if (e->pantalla == P_LISTA) hacer_lista(e);
    else if (e->pantalla == P_GRAFICA) hacer_grafica(e);
    else hacer_libros(e);
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    memset(c->estado, 0, sizeof(estado_t));
    est(c)->fpp = POR_PAGINA;
    hacer(est(c));
    return N0_OK;
}

void n0_estadisticas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    estado_t *e = est(c);
    if (!e || fpp < 1) return;
    e->fpp = fpp > POR_PAGINA ? POR_PAGINA : fpp;
}

static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    return a == N0_ACT_ATRAS && est(c) && est(c)->pantalla != P_LISTA;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_FILA) {
        const int16_t i = (int16_t)ev->arg;
        if (e->pantalla == P_LISTA && i < N_COSAS) e->cosa = i;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    const uint8_t a = ev->accion;
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    if (e->pantalla == P_LISTA) {
        if (a == N0_ACT_ELEGIR) {
            e->pantalla = e->cosa == COSA_LIBROS ? P_LIBROS : P_GRAFICA;
            e->sel = 0;
            if (!e->pestana) e->pestana = 1;
        } else e->cosa = n0_mover_sel(e->cosa, N_COSAS, e->fpp, a, paso);
    } else if (a == N0_ACT_ATRAS) e->pantalla = P_LISTA;
    else if (e->pantalla == P_LIBROS) e->sel = n0_mover_sel(e->sel, e->n_libros, e->fpp, a, paso);
    else if (a == N0_ACT_SIGUIENTE || a == N0_ACT_ANTERIOR) e->pestana = n0_mover_sel(e->pestana, N0_POMO_PESTANAS, 1, a, paso);
    else if (a == N0_ACT_DERECHA || a == N0_ACT_IZQUIERDA || a == N0_ACT_ELEGIR) {
        // La de los libros es una lista, no una gráfica: se salta.
        do e->cosa = n0_mover_sel(e->cosa, N_COSAS, 1, a == N0_ACT_IZQUIERDA ? a : N0_ACT_DERECHA, 1);
        while (e->cosa == COSA_LIBROS);
    }
    hacer(e);
    return N0_OK;
}

static n0_err_t cambiar_datos(n0_ctx_t *c, uint32_t ds) {
    (void)ds;
    hacer(est(c));
    return N0_OK;
}

static void pintar_grafica(estado_t *e, n0_vista_t *v, int16_t p) {
    const int16_t d = n0_pomo_datos(v, p, e->pestana, e->total, e->periodo, 0, 0);
    n0_pomo_datos_titulo(v, d, "Estadísticas", COSAS[e->cosa].nombre);
    if (COSAS[e->cosa].con) n0_kv(v, d, COSAS[e->cosa].con, e->cifra[0]);
    static const char *const SEGUNDA[N0_POMO_PESTANAS] = {"Mejor día", "Media/día", "Media/día", "Mejor mes"};
    n0_kv(v, d, SEGUNDA[e->pestana], e->cifra[1]);  // la media, de los días en que hubo algo
    n0_kv(v, d, "Racha", e->cifra[2]);
    static const char *const GRAFICA[N0_POMO_PESTANAS] = {"Esta semana", "Día a día", "Día a día", "Mes a mes"};
    n0_pomo_grafica(v, d, GRAFICA[e->pestana], e->escala[0] ? e->escala : NULL);
    for (int i = 0; i < e->n; i++) n0_pomo_barra(v, d, e->barra[i], (int16_t)e->alto[i], i == e->ahora);
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Volver");
    n0_accion(v, b, N0_ACT_ELEGIR, "Otra");
    n0_accion(v, b, N0_ACT_IZQUIERDA, "La de antes");
    n0_accion(v, b, N0_ACT_DERECHA, "Otra");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Anterior");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Siguiente");
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    const int16_t p = n0_pantalla(v, e->pantalla == P_LIBROS ? "Libros leídos" : "Estadísticas");
    if (!e->hoy) {
        n0_vacio(v, p, "Sin hora", "Sincroniza para ponerlo en hora.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->pantalla == P_GRAFICA) {
        pintar_grafica(e, v, p);
        return N0_OK;
    }
    const bool libros = e->pantalla == P_LIBROS;
    if (libros && !e->n_libros) {
        n0_vacio(v, p, "Ninguno todavía", "Al llegar a la última página se apunta aquí.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    const int16_t n = libros ? e->n_libros : N_COSAS, sel = libros ? e->sel : e->cosa;
    const int16_t pag = (int16_t)(sel / e->fpp), pags = (int16_t)((n + e->fpp - 1) / e->fpp);
    const int16_t primero = (int16_t)(pag * e->fpp);
    const int16_t l = n0_lista(v, p, (int16_t)(sel - primero), 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, libros ? "Terminados" : "Esta semana");
    if (libros) n0_lista_contador(v, l, e->contador);
    for (int i = primero; i < n && i < primero + e->fpp; i++) {
        if (libros) n0_fila(v, l, e->libros[i - primero].titulo, e->cuando[i - primero], N0_MARCA_NINGUNA);
        else n0_fila_icono(v, l, COSAS[i].icono, COSAS[i].nombre, e->semana[i]);
    }
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    if (pags > 1) {
        n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    }
    if (!libros) n0_accion(v, b, N0_ACT_ELEGIR, "Abrir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "Lo que lees y lo que haces",
    .texto = "Cuánto lees al día, qué libros has terminado, y lo mismo con el Pomodoro, los test y lo demás.",
    .novedades = "Es nueva. Cuenta desde que la instalas; del Pomodoro, el último mes.",
    .version = "0.9.28",
    .datos = "Este aparato",
};

const n0_app_t n0_app_estadisticas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "estadisticas",
    .nombre = "Estadísticas",
    .capacidades = N0_CAP_STORE | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiar_datos,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};
