// App Pomodoro: el temporizador, sus cuentas y sus ajustes.
//
// La app NO CUENTA. Quien cuenta es nucleo/pomodoro.c, que sigue haciéndolo con la app
// cerrada y con el aparato dormido; esto lo enseña y le pasa los botones. Por eso aquí no
// hay nada que guardar al salir.
//
// El número va en minutos y no en segundos: un refresco de este panel son seis décimas,
// y sesenta por minuto serían veinticinco minutos de parpadeo.
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "registro.h"

typedef enum { P_RELOJ = 0, P_DATOS, P_AJUSTES } pantalla_t;

#define BARRAS 31
#define FILA_CICLO N0_POMO_AJ__N  // la última: empezar el ciclo de cero

typedef struct {
    n0_pomo_t *p;
    int64_t ahora;
    int32_t desfase;
    uint8_t pantalla;
    int16_t pestana;
    int16_t fila;

    // Los textos: el árbol solo guarda punteros.
    char minutos[8], linea[48], pie[48];
    char total[24], escala[32], cifra[3][24], barra[BARRAS][4];
    char fecha[32];
    char valor[N0_POMO_AJ__N][24];
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void mirar_la_hora(n0_ctx_t *c) {
    estado_t *e = est(c);
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    if (!c->sv->tablero_hora || c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
    e->ahora = h.ahora_s;
    e->desfase = h.desfase_s;
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    estado_t *e = n0_reservar(c, sizeof(estado_t));
    if (!e) return N0_ERR_CUOTA;
    c->estado = e;
    if (!c->sv->pomodoro || c->sv->pomodoro(c, &e->p) != N0_OK) return N0_ERR_ESTADO;
    mirar_la_hora(c);
    n0_pomo_al_dia(e->p, e->ahora, e->desfase);
    return N0_OK;
}

static bool terminado(const estado_t *e) {
    n0_pomo_foto_t f;
    n0_pomo_foto(e->p, e->ahora, &f);
    return f.terminado;
}

// Atrás es de la app cuando hay adónde volver dentro de ella; y con el tiempo cumplido,
// «cualquier botón» incluye este.
static bool retiene(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    if (!e) return false;
    if (e->pantalla != P_RELOJ) return true;
    mirar_la_hora(c);
    if (e->ahora <= 0) return false;
    return terminado(e) || (a == N0_ACT_ATRAS_LARGO && e->p->d.estado != N0_POMO_LISTO);
}

static void en_el_reloj(estado_t *e, uint8_t a) {
    if (terminado(e)) {
        n0_pomo_terminar(e->p, e->ahora, e->desfase);
        return;
    }
    switch (a) {
        case N0_ACT_ELEGIR: n0_pomo_pulsar(e->p, e->ahora, e->desfase); break;
        case N0_ACT_ELEGIR_LARGO: n0_pomo_terminar(e->p, e->ahora, e->desfase); break;
        case N0_ACT_ATRAS_LARGO: n0_pomo_reiniciar(e->p, e->ahora, e->desfase); break;
        case N0_ACT_ANTERIOR: e->pantalla = P_DATOS; break;
        case N0_ACT_SIGUIENTE:
            e->pantalla = P_AJUSTES;
            e->fila = 0;
            break;
        default: break;
    }
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (!e || ev->tipo != N0_EV_ACCION) return N0_OK;
    mirar_la_hora(c);
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    const uint8_t a = ev->accion;
    if (a == N0_ACT_ATRAS || a == N0_ACT_ATRAS_LARGO) {
        if (e->pantalla != P_RELOJ) {
            e->pantalla = P_RELOJ;
            return N0_OK;
        }
    }
    if (e->pantalla == P_RELOJ) {
        if (e->ahora > 0) en_el_reloj(e, a);
        return N0_OK;
    }
    const bool mas = a == N0_ACT_DERECHA || a == N0_ACT_SIGUIENTE;
    const bool menos = a == N0_ACT_IZQUIERDA || a == N0_ACT_ANTERIOR;
    if (e->pantalla == P_DATOS) {
        if (mas) e->pestana = (int16_t)(e->pestana + 1 < N0_POMO_PESTANAS ? e->pestana + 1 : e->pestana);
        if (menos) e->pestana = (int16_t)(e->pestana > 0 ? e->pestana - 1 : 0);
        return N0_OK;
    }
    // AJUSTES. Los del canto recorren y los del pulgar cambian el valor: así no hace falta
    // entrar a editar cada fila y salir de ella.
    if (a == N0_ACT_DERECHA) e->fila = (int16_t)(e->fila + paso > FILA_CICLO ? FILA_CICLO : e->fila + paso);
    else if (a == N0_ACT_IZQUIERDA) e->fila = (int16_t)(e->fila - paso < 0 ? 0 : e->fila - paso);
    else if (e->fila < FILA_CICLO && (mas || menos))
        n0_pomo_ajustar(e->p, (n0_pomo_ajuste_t)e->fila, mas ? paso : -paso);
    else if (e->fila == FILA_CICLO && a == N0_ACT_ELEGIR) {
        n0_pomo_ciclo_nuevo(e->p, e->ahora, e->desfase);
        e->pantalla = P_RELOJ;
    }
    return N0_OK;
}

// --- Las tres pantallas ---------------------------------------------------------

static void pintar_reloj(estado_t *e, n0_vista_t *v, int16_t p) {
    n0_pomo_foto_t f;
    n0_pomo_foto(e->p, e->ahora, &f);
    const bool conc = f.fase == N0_POMO_CONCENTRACION;
    const char *de = conc ? "enfoque" : "descanso";
    const int plan = f.estado == N0_POMO_LISTO ? e->p->d.aj[f.fase] : (int)(e->p->d.plan_s / 60);
    n0_pomo_vista_t est_v = N0_POMO_V_LISTO;
    snprintf(e->minutos, sizeof(e->minutos), f.terminado ? "+%d" : "%d", (int)f.minutos);
    if (f.terminado) {
        est_v = N0_POMO_V_FIN;
        snprintf(e->linea, sizeof(e->linea), "%d min de %s", plan + f.minutos, de);
    } else if (f.estado == N0_POMO_CORRIENDO) {
        est_v = N0_POMO_V_CORRE;
        int32_t m = (int32_t)((e->ahora + f.queda_s + e->desfase) % 86400 / 60);
        snprintf(e->linea, sizeof(e->linea), "hasta las %02d:%02d", (int)(m / 60), (int)(m % 60));
    } else if (f.estado == N0_POMO_PAUSA) {
        est_v = N0_POMO_V_PAUSA;
        snprintf(e->linea, sizeof(e->linea), "en pausa");
    } else {
        snprintf(e->linea, sizeof(e->linea), "min de %s", de);
    }
    const int16_t hechos = f.bloque > f.bloques ? f.bloques : f.bloque;
    snprintf(e->pie, sizeof(e->pie), "%d de %d hasta el descanso largo", hechos, f.bloques);
    int16_t n = n0_pomodoro(v, p, est_v, f.fase, e->minutos, e->linea, f.queda_mil, (int16_t)plan);
    n0_pomo_ciclo(v, n, f.fase == N0_POMO_LARGO ? "Ciclo completo" : e->pie, hechos, f.bloques, conc);

    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Salir");
    n0_accion(v, b, N0_ACT_ELEGIR, f.estado == N0_POMO_LISTO ? "Iniciar"
                                   : f.estado == N0_POMO_CORRIENDO && !f.terminado ? "Pausar" : "Seguir");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Historial");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Ajustes");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Saltar");
    if (f.estado != N0_POMO_LISTO) n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Reiniciar");
}

static void duracion(char *out, size_t cap, uint32_t s) {
    unsigned m = (unsigned)(s / 60);
    if (m < 60) snprintf(out, cap, "%u min", m);
    else if (m < 6000) snprintf(out, cap, "%u h %02u", m / 60, m % 60);
    else snprintf(out, cap, "%u h", m / 60);
}

static void pintar_datos(estado_t *e, n0_vista_t *v, int16_t p) {
    static const char *const GRAFICA[N0_POMO_PESTANAS] = {"Esta semana", "Día a día", "Día a día", "Mes a mes"};
    const n0_pomo_t *q = e->p;
    const int32_t hoy = n0_pomo_dia_de(e->ahora, e->desfase);
    const int objetivo = e->pestana == 0 ? q->d.aj[N0_POMO_AJ_OBJETIVO] : 0;
    uint32_t alto[BARRAS] = {0};
    int n, ahora, activos = 0;
    n0_pomo_suma_t s;
    memset(e->barra, 0, sizeof(e->barra));
    e->fecha[0] = 0;
    int dd = 1, mm = 1;
    n0_dia_civil(hoy, &dd, &mm);

    if (e->pestana == 3) {
        s = q->d.total;
        n = N0_POMO_MESES;
        ahora = n - 1;
        int32_t mes = n0_pomo_mes_de(hoy);
        for (int i = n - 1; i >= 0; i--) {
            alto[i] = n0_pomo_un_mes(q, mes).conc_s;
            int d = 1, m = 1;
            n0_dia_civil(mes, &d, &m);
            snprintf(e->barra[i], sizeof(e->barra[i]), "%c", "EFMAMJJASOND"[m - 1]);
            mes = n0_pomo_mes_de(mes - 1);
        }
    } else {
        // De lunes a domingo, o del uno al último: el periodo de AHORA, con sus días por
        // venir en blanco, y no «los últimos siete».
        int32_t desde = hoy - (n0_dia_semana(hoy) + 6) % 7;
        n = 7;
        if (e->pestana == 2) {
            desde = n0_pomo_mes_de(hoy);
            n = (int)(n0_pomo_mes_de(desde + 31) - desde);
            snprintf(e->fecha, sizeof(e->fecha), "%s", N0_MESES_CORTOS[mm - 1]);
        }
        for (int i = 0; i < n; i++) {
            alto[i] = n0_pomo_un_dia(q, desde + i).conc_s;
            if (alto[i]) activos++;
            if (e->pestana != 2) snprintf(e->barra[i], sizeof(e->barra[i]), "%c", "LMXJVSD"[i]);
            else if (i % 7 == 0) snprintf(e->barra[i], sizeof(e->barra[i]), "%d", (i + 1) % 100);
        }
        s = e->pestana == 0 ? n0_pomo_un_dia(q, hoy) : n0_pomo_entre(q, desde, desde + n - 1);
        ahora = (int)(hoy - desde);
        if (e->pestana == 0)
            snprintf(e->fecha, sizeof(e->fecha), "%s, %d %s", N0_DIAS_SEMANA[n0_dia_semana(hoy)], dd, N0_MESES_CORTOS[mm - 1]);
    }
    uint32_t max = 0;
    for (int i = 0; i < n; i++)
        if (alto[i] > max) max = alto[i];

    char enfoque[24];
    duracion(enfoque, sizeof(enfoque), s.conc_s);
    if (objetivo) snprintf(e->total, sizeof(e->total), "%d de %d sesiones", s.bloques, objetivo);
    else snprintf(e->total, sizeof(e->total), "%s", enfoque);
    int16_t d = n0_pomo_datos(v, p, e->pestana, e->total, e->fecha[0] ? e->fecha : NULL, (int16_t)s.bloques,
                              (int16_t)objetivo);
    if (objetivo) {
        snprintf(e->cifra[0], sizeof(e->cifra[0]), "%s", enfoque);
        n0_kv(v, d, "Enfoque", e->cifra[0]);
    } else {
        snprintf(e->cifra[0], sizeof(e->cifra[0]), "%d", s.bloques);
        n0_kv(v, d, "Sesiones", e->cifra[0]);
    }
    duracion(e->cifra[1], sizeof(e->cifra[1]), s.desc_s);
    n0_kv(v, d, "Descanso", e->cifra[1]);
    if (e->pestana == 1 || e->pestana == 2) {
        duracion(e->cifra[2], sizeof(e->cifra[2]), activos ? s.conc_s / (uint32_t)activos : 0);
        n0_kv(v, d, "Media/día", e->cifra[2]);  // de los días en que hubo algo
    } else {
        int r = n0_pomo_racha(q, hoy);
        snprintf(e->cifra[2], sizeof(e->cifra[2]), r == 1 ? "%d día" : "%d días", r);
        n0_kv(v, d, "Racha", e->cifra[2]);
    }
    e->escala[0] = 0;
    if (max) {
        char t[24];
        duracion(t, sizeof(t), max);
        snprintf(e->escala, sizeof(e->escala), "máx. %s", t);
    }
    n0_pomo_grafica(v, d, GRAFICA[e->pestana], e->escala[0] ? e->escala : NULL);
    for (int i = 0; i < n; i++)
        n0_pomo_barra(v, d, e->barra[i], max ? (int16_t)((uint64_t)alto[i] * 100 / max) : 0, i == ahora);

    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Volver");
    if (e->pestana > 0) n0_accion(v, b, N0_ACT_ANTERIOR, "Anterior");
    if (e->pestana + 1 < N0_POMO_PESTANAS) n0_accion(v, b, N0_ACT_SIGUIENTE, "Siguiente");
}

static void pintar_ajustes(estado_t *e, n0_vista_t *v, int16_t p) {
    static const char *const NOMBRE[N0_POMO_AJ__N] = {"Enfoque", "Descanso", "Descanso largo",
                                                    "Sesiones por ciclo", "Objetivo diario", "Aviso al acabar"};
    static const char *const AVISO[] = {"Corto", "Normal", "Largo"};
    int16_t l = n0_lista(v, p, e->fila, 0, 1, N0_LISTA_NOCHE);
    n0_lista_rotulo(v, l, "Ajustes");
    for (int i = 0; i < N0_POMO_AJ__N; i++) {
        const int x = e->p->d.aj[i];
        if (i <= N0_POMO_AJ_LARGO) snprintf(e->valor[i], sizeof(e->valor[i]), "%d min", x);
        else if (i == N0_POMO_AJ_AVISO) snprintf(e->valor[i], sizeof(e->valor[i]), "%s", AVISO[x]);
        else if (i == N0_POMO_AJ_OBJETIVO && x == 0) snprintf(e->valor[i], sizeof(e->valor[i]), "Ninguno");
        else snprintf(e->valor[i], sizeof(e->valor[i]), "%d sesiones", x);
        n0_fila(v, l, NOMBRE[i], e->valor[i], N0_MARCA_NINGUNA);
    }
    n0_fila(v, l, "Reiniciar ciclo", NULL, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Volver");
    if (e->fila == FILA_CICLO) {
        n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    } else {
        n0_accion(v, b, N0_ACT_ANTERIOR, "Menos");
        n0_accion(v, b, N0_ACT_SIGUIENTE, "Más");
    }
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    if (!e) return N0_ERR_ESTADO;
    mirar_la_hora(c);
    int16_t p = n0_pantalla(v, "Pomodoro");
    if (e->ahora <= 0 && e->pantalla != P_AJUSTES) {
        n0_vacio(v, p, "Sin hora",
                 "Sincroniza para poner el reloj en hora.");
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->pantalla == P_DATOS) pintar_datos(e, v, p);
    else if (e->pantalla == P_AJUSTES) pintar_ajustes(e, v, p);
    else pintar_reloj(e, v, p);
    return N0_OK;
}

// Con el tiempo cumplido lo que se enseña es eso, estuviera lo que estuviera puesto.
void n0_pomodoro_al_reloj(n0_ctx_t *c) {
    if (est(c)) est(c)->pantalla = P_RELOJ;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_ESTUDIO,
    .subtitulo = "Concentración por tramos",
    .texto = "Un temporizador de estudio y descanso, con tus objetivos del día y las cuentas de la "
             "semana y del mes. Sigue contando con la app cerrada.",
    .novedades = "Cambia de aspecto con el tema que elijas.",
    .version = "0.9.12",
    .datos = "Este aparato",
};

const n0_app_t n0_app_pomodoro = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "pomodoro",
    .nombre = "Pomodoro",
    .capacidades = N0_CAP_STORE | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .pintar = pintar,
    .retiene_atras = retiene,
};
