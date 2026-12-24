#include "pomodoro.h"

#include <string.h>

#include "clima.h"  // el calendario: n0_dia_civil
#include "diario.h"

#define VERSION 1

static const struct { uint8_t defecto, min, max; } AJUSTES[N0_POMO_AJ__N] = {
    [N0_POMO_AJ_CONCENTRACION] = {25, 1, 120},
    [N0_POMO_AJ_CORTO] = {5, 1, 30},
    [N0_POMO_AJ_LARGO] = {15, 1, 60},
    [N0_POMO_AJ_BLOQUES] = {4, 2, 8},
    [N0_POMO_AJ_OBJETIVO] = {8, 0, 16},
    [N0_POMO_AJ_AVISO] = {1, 0, 2},
};

static n0_pomo_t g_pomo;
static bool g_listo;

n0_pomo_t *n0_pomo(void) {
    if (!g_listo) {
        n0_pomo_init(&g_pomo);
        g_listo = true;
    }
    return &g_pomo;
}

void n0_pomo_init(n0_pomo_t *p) {
    memset(p, 0, sizeof(*p));
    p->d.version = VERSION;
    for (int i = 0; i < N0_POMO_AJ__N; i++) p->d.aj[i] = AJUSTES[i].defecto;
}

// --- El tiempo ---------------------------------------------------------------

static uint32_t plan_de(const n0_pomo_t *p) {
    if (p->d.estado != N0_POMO_LISTO) return p->d.plan_s;
    return (uint32_t)p->d.aj[p->d.fase] * 60;  // las tres fases son los tres primeros ajustes
}

static int32_t llevado(const n0_pomo_t *p, int64_t ahora) {
    if (p->d.estado == N0_POMO_LISTO) return 0;
    int64_t s = p->d.hecho_s;
    // Un reloj corregido hacia atrás no descuenta tiempo hecho.
    if (p->d.estado == N0_POMO_CORRIENDO && ahora > p->d.desde_s) s += ahora - p->d.desde_s;
    int64_t tope = (int64_t)p->d.plan_s + N0_POMO_DE_MAS_S;
    return (int32_t)(s > tope ? tope : s);
}

void n0_pomo_foto(const n0_pomo_t *p, int64_t ahora, n0_pomo_foto_t *f) {
    memset(f, 0, sizeof(*f));
    f->fase = (n0_pomo_fase_t)p->d.fase;
    f->estado = (n0_pomo_estado_t)p->d.estado;
    f->bloque = p->d.bloque;
    f->bloques = p->d.aj[N0_POMO_AJ_BLOQUES];
    const int32_t plan = (int32_t)plan_de(p), va = llevado(p, ahora);
    f->queda_s = plan - va;
    f->cambia_en_s = -1;
    if (f->queda_s > 0) {
        // Hacia arriba: al empezar pone 25 y no 24, y el último minuto pone 1.
        f->minutos = (int16_t)((f->queda_s + 59) / 60);
        // El dibujo va con el número: los dos cambian una vez por minuto.
        f->queda_mil = (int16_t)((int64_t)f->minutos * 60 * 1000 / plan);
        if (f->queda_mil > 1000) f->queda_mil = 1000;
        if (p->d.estado == N0_POMO_CORRIENDO)
            f->cambia_en_s = f->queda_s % 60 ? f->queda_s % 60 : 60;
        return;
    }
    const int32_t de_mas = -f->queda_s;
    f->terminado = p->d.estado != N0_POMO_LISTO;
    f->minutos = (int16_t)(de_mas / 60);
    if (p->d.estado == N0_POMO_CORRIENDO && de_mas < N0_POMO_DE_MAS_S)
        f->cambia_en_s = 60 - de_mas % 60;
}

bool n0_pomo_contando(const n0_pomo_t *p, int64_t ahora) {
    return p->d.estado == N0_POMO_CORRIENDO && ahora > 0 &&
           llevado(p, ahora) < (int32_t)p->d.plan_s + N0_POMO_DE_MAS_S;
}

// --- Las cuentas ---------------------------------------------------------------

int32_t n0_pomo_dia_de(int64_t s, int32_t desfase) { return (int32_t)((s + desfase) / 86400); }

int32_t n0_pomo_mes_de(int32_t dia) {
    int d = 1, m = 1;
    n0_dia_civil(dia, &d, &m);
    return dia - d + 1;
}

static void sumar(n0_pomo_suma_t *a, const n0_pomo_suma_t *b) {
    a->conc_s += b->conc_s;
    a->desc_s += b->desc_s;
    a->bloques = (uint16_t)(a->bloques + b->bloques);
}

// El hueco de ese día, o el del más antiguo.
static n0_pomo_suma_t *hueco(n0_pomo_suma_t *t, int n, uint16_t dia) {
    n0_pomo_suma_t *viejo = &t[0];
    for (int i = 0; i < n; i++) {
        if (t[i].dia == dia) return &t[i];
        if (t[i].dia < viejo->dia) viejo = &t[i];
    }
    memset(viejo, 0, sizeof(*viejo));
    viejo->dia = dia;
    return viejo;
}

static void apuntar(n0_pomo_t *p, int32_t segundos, bool entero, int32_t desfase) {
    if (segundos <= 0) return;
    n0_pomo_suma_t s = {0};
    if (p->d.fase == N0_POMO_CONCENTRACION) {
        s.conc_s = (uint32_t)segundos;
        s.bloques = entero ? 1 : 0;
    } else {
        s.desc_s = (uint32_t)segundos;
    }
    int32_t dia = n0_pomo_dia_de(p->d.empezo_s, desfase);
    if (dia <= 0 || dia > 0xFFFF) return;
    sumar(hueco(p->d.dias, N0_POMO_DIAS, (uint16_t)dia), &s);
    sumar(hueco(p->d.meses, N0_POMO_MESES, (uint16_t)n0_pomo_mes_de(dia)), &s);
    sumar(&p->d.total, &s);
    if (p != n0_pomo()) return;  // los de las pruebas no son de nadie
    n0_diario_sumar_en(dia, N0_DIARIO_ENFOQUE_S, s.conc_s > 0xFFFF ? 0xFFFF : (int32_t)s.conc_s);
    n0_diario_sumar_en(dia, N0_DIARIO_SESIONES, s.bloques);
}

n0_pomo_suma_t n0_pomo_entre(const n0_pomo_t *p, int32_t desde, int32_t hasta) {
    n0_pomo_suma_t s = {0};
    for (int i = 0; i < N0_POMO_DIAS; i++)
        if (p->d.dias[i].dia && p->d.dias[i].dia >= desde && p->d.dias[i].dia <= hasta)
            sumar(&s, &p->d.dias[i]);
    return s;
}

n0_pomo_suma_t n0_pomo_un_dia(const n0_pomo_t *p, int32_t dia) { return n0_pomo_entre(p, dia, dia); }

int n0_pomo_racha(const n0_pomo_t *p, int32_t hoy) {
    int n = 0;
    if (!n0_pomo_un_dia(p, hoy).bloques) hoy--;
    while (n < N0_POMO_DIAS && n0_pomo_un_dia(p, hoy - n).bloques) n++;
    return n;
}

n0_pomo_suma_t n0_pomo_un_mes(const n0_pomo_t *p, int32_t primero) {
    n0_pomo_suma_t s = {0};
    for (int i = 0; i < N0_POMO_MESES; i++)
        if (p->d.meses[i].dia && p->d.meses[i].dia == primero) s = p->d.meses[i];
    return s;
}

// --- Lo que se puede hacer -------------------------------------------------------

static void parar(n0_pomo_t *p) {
    p->d.estado = N0_POMO_LISTO;
    p->d.hecho_s = 0;
    p->d.plan_s = 0;
    p->avisado = false;
    p->sucio = true;
}

static void cerrar(n0_pomo_t *p, int32_t segundos, bool entero, int32_t desfase) {
    apuntar(p, segundos, entero, desfase);
    if (p->d.fase == N0_POMO_CONCENTRACION) {
        if (p->d.bloque < 255) p->d.bloque++;
        p->d.fase = p->d.bloque >= p->d.aj[N0_POMO_AJ_BLOQUES] ? N0_POMO_LARGO : N0_POMO_CORTO;
    } else {
        if (p->d.fase == N0_POMO_LARGO) p->d.bloque = 0;
        p->d.fase = N0_POMO_CONCENTRACION;
    }
    parar(p);
}

void n0_pomo_terminar(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    if (p->d.estado == N0_POMO_LISTO) p->d.empezo_s = ahora;  // saltárselo también es de hoy
    int32_t va = llevado(p, ahora);
    cerrar(p, va, p->d.estado != N0_POMO_LISTO && va >= (int32_t)p->d.plan_s, desfase);
}

void n0_pomo_reiniciar(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    if (p->d.estado == N0_POMO_LISTO) return;
    int32_t va = llevado(p, ahora);
    apuntar(p, va, va >= (int32_t)p->d.plan_s, desfase);
    parar(p);
}

void n0_pomo_ciclo_nuevo(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    n0_pomo_reiniciar(p, ahora, desfase);
    p->d.fase = N0_POMO_CONCENTRACION;
    p->d.bloque = 0;
    p->sucio = true;
}

void n0_pomo_al_dia(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    if (p->d.estado != N0_POMO_LISTO || ahora <= 0) return;
    if (p->d.fase == N0_POMO_CONCENTRACION && p->d.bloque == 0) return;
    if (n0_pomo_dia_de(p->d.empezo_s, desfase) != n0_pomo_dia_de(ahora, desfase))
        n0_pomo_ciclo_nuevo(p, ahora, desfase);
}

void n0_pomo_pulsar(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    if (ahora <= 0) return;
    n0_pomo_foto_t f;
    n0_pomo_foto(p, ahora, &f);
    if (f.terminado) {
        n0_pomo_terminar(p, ahora, desfase);
        return;
    }
    switch (p->d.estado) {
        case N0_POMO_LISTO:
            p->d.plan_s = plan_de(p);
            p->d.hecho_s = 0;
            p->d.empezo_s = ahora;
            p->d.desde_s = ahora;
            p->d.estado = N0_POMO_CORRIENDO;
            p->avisado = false;
            break;
        case N0_POMO_CORRIENDO:
            p->d.hecho_s = (uint32_t)llevado(p, ahora);
            p->d.estado = N0_POMO_PAUSA;
            break;
        default:
            p->d.desde_s = ahora;
            p->d.estado = N0_POMO_CORRIENDO;
            break;
    }
    p->sucio = true;
}

void n0_pomo_al_apagar(n0_pomo_t *p, int64_t ahora, int32_t desfase) {
    if (p->d.estado != N0_POMO_CORRIENDO) return;
    n0_pomo_pulsar(p, ahora, desfase);  // en marcha pausa; cumplido, cierra
}

void n0_pomo_ajustar(n0_pomo_t *p, n0_pomo_ajuste_t a, int delta) {
    if ((int)a < 0 || a >= N0_POMO_AJ__N) return;
    int v = p->d.aj[a] + delta;
    if (v < AJUSTES[a].min) v = AJUSTES[a].min;
    if (v > AJUSTES[a].max) v = AJUSTES[a].max;
    if (v == p->d.aj[a]) return;
    p->d.aj[a] = (uint8_t)v;
    p->sucio = true;
}

int n0_pomo_repeticiones(const n0_pomo_t *p) { return 1 << p->d.aj[N0_POMO_AJ_AVISO]; }

bool n0_pomo_cargar(n0_pomo_t *p, const void *b, size_t n, int64_t ahora, int32_t desfase) {
    n0_pomo_init(p);
    if (!b || n != sizeof(p->d)) return false;
    n0_pomo_datos_t d;
    memcpy(&d, b, sizeof(d));
    if (d.version != VERSION || d.fase > N0_POMO_LARGO || d.estado > N0_POMO_PAUSA) return false;
    for (int i = 0; i < N0_POMO_AJ__N; i++)
        if (d.aj[i] < AJUSTES[i].min || d.aj[i] > AJUSTES[i].max) return false;
    if (d.estado != N0_POMO_LISTO && (d.plan_s == 0 || d.plan_s > 7200)) return false;
    p->d = d;
    if (d.estado == N0_POMO_CORRIENDO && ahora > 0 && llevado(p, ahora) >= (int32_t)d.plan_s)
        cerrar(p, (int32_t)d.plan_s, true, desfase);
    return true;
}
