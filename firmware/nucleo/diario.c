#include "diario.h"

#include <string.h>

#include "almacen.h"
#include "calendario.h"

#define VERSION 1
#define VALOR 2048       // lo más que ocupa un mes: los días, 652; los títulos, unos sesenta

static n0_diario_t g_diario;
n0_diario_t *n0_diario(void) { return &g_diario; }

static int32_t mes_de(int32_t dia) { return n0_mes_de(dia, NULL); }

// --- Lo que ya está en el registro ------------------------------------------------
//
// Los días de un mes son un octeto con cuántas cuentas lleva cada uno y, por día, su número y
// las cuentas de dos octetos. Los terminados, uno detrás de otro: el día, el largo y el título.

static bool leer_dia(const uint8_t *v, uint16_t n, int i, int *dia, uint16_t c[N0_DIARIO__N]) {
    if (!v || n < 1) return false;
    const int hay = v[0], paso = 1 + 2 * hay;
    const uint8_t *p = v + 1 + i * paso;
    if (1 + (i + 1) * paso > n || p[0] < 1 || p[0] > 31) return false;
    *dia = p[0];
    for (int k = 0; k < N0_DIARIO__N; k++) c[k] = k < hay ? (uint16_t)(p[1 + 2 * k] << 8 | p[2 + 2 * k]) : 0;
    return true;
}

static bool leer_libro(const uint8_t *v, uint16_t n, uint16_t *va, int32_t mes, n0_terminado_t *t) {
    if (!v || *va + 2 > n || *va + 2 + v[*va + 1] > n || v[*va] < 1 || v[*va] > 31) return false;
    size_t k = v[*va + 1];
    t->dia = (uint16_t)n0_mes_dia(mes, v[*va]);
    if (k >= sizeof(t->titulo)) k = sizeof(t->titulo) - 1;
    memcpy(t->titulo, v + *va + 2, k);
    t->titulo[k] = 0;
    *va = (uint16_t)(*va + 2 + v[*va + 1]);
    return true;
}

static bool del_mes(int32_t dia, int32_t uno, int32_t sig) { return dia >= uno && dia < sig; }

// El primer mes con algo.
static int32_t primero(void) {
    int32_t m = n0_almacen_diario_primero();
    for (int i = 0; i < N0_DIARIO_DIAS; i++)
        if (g_diario.d.filas[i].dia && (m < 0 || g_diario.d.filas[i].dia < n0_mes_dia(m, 1))) m = mes_de(g_diario.d.filas[i].dia);
    for (int i = 0; i < g_diario.d.n_libros; i++)
        if (m < 0 || g_diario.d.libros[i].dia < n0_mes_dia(m, 1)) m = mes_de(g_diario.d.libros[i].dia);
    return m;
}

// Un mes de una sola cuenta. Lo de aquí manda sobre lo del registro.
static void un_mes(n0_diario_que_t que, int32_t mes, uint32_t out[31]) {
    const int32_t uno = n0_mes_dia(mes, 1), sig = n0_mes_dia(mes + 1, 1);
    memset(out, 0, 31 * sizeof(out[0]));
    uint16_t n = 0;
    if (que == N0_DIARIO_LIBROS) {
        const uint8_t *v = n0_almacen_diario(mes, N0_DIARIO_CAMPO_LIBROS, &n);
        n0_terminado_t t;
        for (uint16_t va = 0; leer_libro(v, n, &va, mes, &t);)
            if (del_mes(t.dia, uno, sig)) out[t.dia - uno]++;
        for (int i = 0; i < g_diario.d.n_libros; i++)
            if (del_mes(g_diario.d.libros[i].dia, uno, sig)) out[g_diario.d.libros[i].dia - uno]++;
        return;
    }
    const uint8_t *v = n0_almacen_diario(mes, N0_DIARIO_CAMPO_DIAS, &n);
    uint16_t c[N0_DIARIO__N];
    int d = 1;
    for (int i = 0; leer_dia(v, n, i, &d, c); i++) out[d - 1] = c[que];
    for (int i = 0; i < N0_DIARIO_DIAS; i++) {
        const n0_diario_fila_t *f = &g_diario.d.filas[i];
        if (del_mes(f->dia, uno, sig)) out[f->dia - uno] = f->v[que];
    }
}

// --- Apuntar ----------------------------------------------------------------------

int32_t n0_diario_hoy(void) {
    const int32_t d = n0_almacen_hoy();
    return d > 0 && d <= 0xFFFF ? d : 0;
}

static n0_diario_fila_t *fila(int32_t dia) {
    n0_diario_datos_t *d = &g_diario.d;
    int cual = 0;
    for (int i = 0; i < N0_DIARIO_DIAS; i++) {
        if (d->filas[i].dia == dia) return &d->filas[i];
        if (d->filas[i].dia < d->filas[cual].dia) cual = i;  // el hueco, o el más viejo
    }
    if (d->falta >> cual & 1) n0_diario_publicar();
    n0_diario_fila_t *f = &d->filas[cual];
    memset(f, 0, sizeof(*f));
    d->falta &= ~(1u << cual);
    // Puede que el registro ya sepa de este día y esto se haya perdido: se sigue desde ahí.
    uint16_t n = 0, c[N0_DIARIO__N];
    int este = 1, es = 0;
    const uint8_t *v = n0_almacen_diario(n0_mes_de(dia, &este), N0_DIARIO_CAMPO_DIAS, &n);
    for (int i = 0; leer_dia(v, n, i, &es, c); i++)
        if (es == este) memcpy(f->v, c, sizeof(c));
    f->dia = (uint16_t)dia;
    return f;
}

void n0_diario_sumar_en(int32_t dia, n0_diario_que_t que, int32_t n) {
    if (dia <= 0 || dia > 0xFFFF || (int)que < 0 || que >= N0_DIARIO__N || n == 0) return;
    n0_diario_fila_t *f = fila(dia);
    const int32_t v = f->v[que] + n;
    f->v[que] = (uint16_t)(v < 0 ? 0 : v > 0xFFFF ? 0xFFFF : v);
    g_diario.d.falta |= 1u << (f - g_diario.d.filas);
    g_diario.sucio = true;
}

void n0_diario_sumar(n0_diario_que_t que, int32_t n) { n0_diario_sumar_en(n0_diario_hoy(), que, n); }

static bool ya_esta(int32_t mes, const char *titulo) {
    uint16_t n = 0;
    const uint8_t *v = n0_almacen_diario(mes, N0_DIARIO_CAMPO_LIBROS, &n);
    n0_terminado_t t;
    for (uint16_t va = 0; leer_libro(v, n, &va, mes, &t);)
        if (strcmp(t.titulo, titulo) == 0) return true;
    return false;
}

void n0_diario_terminado(const char *titulo) {
    n0_diario_datos_t *d = &g_diario.d;
    const int32_t hoy = n0_diario_hoy();
    if (!hoy || !titulo || !titulo[0]) return;
    n0_terminado_t t = {.dia = (uint16_t)hoy};
    size_t k = strlen(titulo);
    if (k >= sizeof(t.titulo)) k = sizeof(t.titulo) - 1;
    memcpy(t.titulo, titulo, k);
    // Este mes y el pasado: leerlo otra vez dentro de un año sí es leerlo otra vez.
    if (ya_esta(mes_de(hoy), t.titulo) || ya_esta(mes_de(hoy) - 1, t.titulo)) return;
    for (int i = 0; i < d->n_libros; i++)
        if (strcmp(d->libros[i].titulo, t.titulo) == 0) return;
    if (d->n_libros == N0_DIARIO_LIBROS_MAX) n0_diario_publicar();
    if (d->n_libros == N0_DIARIO_LIBROS_MAX) return;
    d->libros[d->n_libros++] = t;
    g_diario.sucio = true;
}

// --- Al registro --------------------------------------------------------------------

static uint8_t g_valor[VALOR];

static bool publicar_dias(int32_t mes) {
    n0_diario_datos_t *d = &g_diario.d;
    uint16_t n = 1, va = 0;
    const uint8_t *v = n0_almacen_diario(mes, N0_DIARIO_CAMPO_DIAS, &va);
    g_valor[0] = N0_DIARIO__N;
    for (int dia = 1; dia <= 31; dia++) {
        uint16_t c[N0_DIARIO__N] = {0}, algo = 0;
        int es = 0;
        for (int i = 0; leer_dia(v, va, i, &es, c) && es != dia; i++) es = 0;
        if (es != dia) memset(c, 0, sizeof(c));
        for (int i = 0; i < N0_DIARIO_DIAS; i++) {
            int suyo = 0;
            if (d->filas[i].dia && n0_mes_de(d->filas[i].dia, &suyo) == mes && suyo == dia)
                memcpy(c, d->filas[i].v, sizeof(c));
        }
        for (int k = 0; k < N0_DIARIO__N; k++) algo |= c[k];
        if (!algo) continue;
        g_valor[n++] = (uint8_t)dia;
        for (int k = 0; k < N0_DIARIO__N; k++) {
            g_valor[n++] = (uint8_t)(c[k] >> 8);
            g_valor[n++] = (uint8_t)c[k];
        }
    }
    return n0_almacen_diario_fijar(mes, N0_DIARIO_CAMPO_DIAS, g_valor, n) == N0_OK;
}

static bool publicar_libro(const n0_terminado_t *t) {
    int dia = 1;
    const int32_t mes = n0_mes_de(t->dia, &dia);
    uint16_t n = 0;
    const size_t k = strlen(t->titulo);
    const uint8_t *v = n0_almacen_diario(mes, N0_DIARIO_CAMPO_LIBROS, &n);
    if (n + 2 + k > sizeof(g_valor)) return true;  // no cabe ni va a caber
    if (v) memcpy(g_valor, v, n);
    g_valor[n] = (uint8_t)dia;
    g_valor[n + 1] = (uint8_t)k;
    memcpy(g_valor + n + 2, t->titulo, k);
    return n0_almacen_diario_fijar(mes, N0_DIARIO_CAMPO_LIBROS, g_valor, (uint16_t)(n + 2 + k)) == N0_OK;
}

bool n0_diario_publicar(void) {
    n0_diario_datos_t *d = &g_diario.d;
    bool algo = false;
    for (int i = 0; i < N0_DIARIO_DIAS; i++) {
        if (!(d->falta >> i & 1)) continue;
        const int32_t mes = mes_de(d->filas[i].dia);
        if (!publicar_dias(mes)) break;
        for (int k = 0; k < N0_DIARIO_DIAS; k++)
            if (d->filas[k].dia && mes_de(d->filas[k].dia) == mes) d->falta &= ~(1u << k);
        algo = true;
    }
    while (d->n_libros && publicar_libro(&d->libros[0])) {
        memmove(d->libros, d->libros + 1, sizeof(d->libros[0]) * (size_t)--d->n_libros);
        algo = true;
    }
    if (algo) g_diario.sucio = true;
    return algo;
}

bool n0_diario_cargar(const void *b, size_t n, const n0_pomo_t *pomo) {
    n0_diario_datos_t *d = &g_diario.d;
    memset(&g_diario, 0, sizeof(g_diario));
    if (b && n == sizeof(*d)) {
        memcpy(d, b, n);
        bool vale = d->version == VERSION && d->n_libros <= N0_DIARIO_LIBROS_MAX;
        for (int i = 0; vale && i < d->n_libros; i++) vale = memchr(d->libros[i].titulo, 0, sizeof(d->libros[i].titulo));
        if (vale) return true;
        memset(d, 0, sizeof(*d));
    }
    d->version = VERSION;
    for (int i = 0; pomo && i < N0_POMO_DIAS; i++) {
        const n0_pomo_suma_t *s = &pomo->d.dias[i];
        const int32_t hoy = n0_diario_hoy();
        if (!s->dia || !hoy || s->dia > hoy || s->dia <= hoy - N0_DIARIO_DIAS) continue;
        n0_diario_fila_t *f = fila(s->dia);
        if (f->v[N0_DIARIO_ENFOQUE_S] || f->v[N0_DIARIO_SESIONES]) continue;  // el registro ya lo sabía
        n0_diario_sumar_en(s->dia, N0_DIARIO_ENFOQUE_S, s->conc_s > 0xFFFF ? 0xFFFF : (int32_t)s->conc_s);
        n0_diario_sumar_en(s->dia, N0_DIARIO_SESIONES, s->bloques);
    }
    return false;
}

// --- Mirar atrás ----------------------------------------------------------------------

void n0_diario_serie(n0_diario_que_t que, int32_t desde, int n, uint32_t *out) {
    uint32_t m[31];
    int32_t puesto = -1;
    for (int i = 0; i < n; i++) {
        int d = 1;
        const int32_t mes = n0_mes_de(desde + i, &d);
        if (mes != puesto) un_mes(que, mes, m);
        puesto = mes;
        out[i] = m[d - 1];
    }
}

uint32_t n0_diario_mes(n0_diario_que_t que, int32_t mes) {
    uint32_t m[31], s = 0;
    un_mes(que, mes, m);
    for (int i = 0; i < 31; i++) s += m[i];
    return s;
}

uint32_t n0_diario_total(n0_diario_que_t que) {
    const int32_t este = mes_de(n0_diario_hoy());
    uint32_t s = 0;
    const int32_t desde = primero();
    for (int32_t m = este; desde >= 0 && m >= desde; m--) s += n0_diario_mes(que, m);
    return s;
}

int n0_diario_racha(n0_diario_que_t que) {
    const int32_t hoy = n0_diario_hoy();
    int n = 0;
    uint32_t v = 0;
    if (!hoy) return 0;
    for (int32_t d = hoy; d > 0; d -= 31) {
        uint32_t s[31];
        n0_diario_serie(que, d - 30, 31, s);
        for (int i = 30; i >= 0; i--) {
            v = s[i];
            if (v) n++;
            else if (d - 30 + i != hoy) return n;
        }
    }
    return n;
}

int n0_diario_terminados(int desde, n0_terminado_t *out, int max) {
    const int32_t este = mes_de(n0_diario_hoy());
    const int32_t hasta = primero();
    int van = 0, n = 0;
    for (int i = g_diario.d.n_libros - 1; i >= 0 && n < max; i--)
        if (van++ >= desde) out[n++] = g_diario.d.libros[i];
    for (int32_t m = este; hasta >= 0 && m >= hasta && n < max; m--) {
        uint16_t largo = 0, va = 0;
        const uint8_t *v = n0_almacen_diario(m, N0_DIARIO_CAMPO_LIBROS, &largo);
        // En el registro el último va al final: se cuentan y se sacan del revés.
        n0_terminado_t t;
        int hay = 0;
        while (leer_libro(v, largo, &va, m, &t)) hay++;
        for (int k = hay - 1; k >= 0 && n < max; k--) {
            if (van++ < desde) continue;
            va = 0;
            for (int j = 0; j <= k; j++) leer_libro(v, largo, &va, m, &t);
            out[n++] = t;
        }
    }
    return n;
}
