#include "trozos.h"

#include <stdio.h>
#include <string.h>

#include "almacen.h"
#include "vista.h"

const char *n0_trozo_nombre(n0_trozo_que_t que) {
    static const char *const N[N0_TROZO__N] = {"Nada", "Recordatorios", "Horario", "Compra", "Calendario", "Clima"};
    return que < N0_TROZO__N ? N[que] : N[0];
}

int n0_trozos_leer(uint32_t v, uint8_t out[N0_TROZOS_APAGADO]) {
    int n = 0;
    for (int k = 0; k < N0_TROZOS_APAGADO; k++, v >>= 4) {
        const uint8_t q = (uint8_t)(v & 15u);
        if (q == N0_TROZO_NADA || q >= N0_TROZO__N) continue;
        bool ya = false;
        for (int j = 0; j < n; j++) ya = ya || out[j] == q;
        if (!ya) out[n++] = q;
    }
    return n;
}

uint32_t n0_trozos_cambiar(uint32_t v, n0_trozo_que_t que, int max) {
    uint8_t q[N0_TROZOS_APAGADO];
    int n = n0_trozos_leer(v, q), k = 0;
    while (k < n && q[k] != que) k++;
    if (k < n) {
        for (n--; k < n; k++) q[k] = q[k + 1];
    } else {
        if (n >= max) n = max - 1;
        q[n++] = (uint8_t)que;
    }
    v = 0;
    while (n-- > 0) v = v << 4 | q[n];
    return v;
}

static void hora(char out[6], int min) { snprintf(out, 6, "%02u:%02u", (unsigned)min / 60 % 24, (unsigned)min % 60); }

static void recordatorios(n0_trozo_t *t, int64_t ahora_s, int max) {
    int pendientes = 0;
    enum { TANDA = 24 };
    static n0_proximo_t prox[TANDA];
    t->n = n0_almacen_proximos(ahora_s, prox, max < TANDA ? max : TANDA, &pendientes);
    for (int k = 0; k < t->n; k++) {
        memcpy(t->f[k].texto, prox[k].texto, sizeof(prox[k].texto));
        memcpy(t->f[k].dato, prox[k].cuando, sizeof(prox[k].cuando));
        t->f[k].marca = prox[k].vencido ? N0_MARCA_VENCIDO : N0_MARCA_NINGUNA;
    }
    t->total = pendientes;
    t->casillas = true;
    t->vacio = pendientes > 0 ? "Nada esta semana" : "Nada pendiente";
}

static void compra(n0_trozo_t *t, int max) {
    t->casillas = true;
    t->n = n0_almacen_compra(t->f, max, &t->total);
    t->vacio = "Nada por comprar";
}

// Lo que queda de hoy. Cuando ya no queda nada, lo de mañana: quien mira el horario de noche,
// o apaga el aparato al acostarse, pregunta por eso. Si está `solo`, lo de mañana va detrás.
static void horario(n0_trozo_t *t, int32_t hoy, int minuto, int max, bool solo) {
    static n0_horario_dia_t d;
    int32_t hasta = 0;
    t->vacio = "Sin horario";
    for (int m = 0; m < 2; m++) {
        memset(&d, 0, sizeof(d));
        const bool detras = m && t->total;
        if (!n0_almacen_horario(hoy + m, &d, &hasta)) return;
        t->vacio = "Nada hoy ni mañana";
        for (int k = 0; k < d.n; k++) {
            const n0_bloque_t *b = &d.b[k];
            if (!m && b->fin <= minuto) continue;
            if (t->n < max) {
                n0_trozo_fila_t *f = &t->f[t->n++];
                char x[6], y[6];
                hora(x, b->ini);
                hora(y, b->fin);
                snprintf(f->texto, sizeof(f->texto), "%s", b->titulo);
                if (detras) snprintf(f->dato, sizeof(f->dato), "mañana %s", x);
                else snprintf(f->dato, sizeof(f->dato), "%s-%s", x, y);
                f->marca = !m && b->ini <= minuto ? N0_MARCA_VENCIDO : N0_MARCA_NINGUNA;
            }
            if (!detras) t->total++;  // la cuenta es la de hoy
        }
        if (t->total && !(solo && !m)) {
            if (m && !detras) t->titulo = "HORARIO DE MAÑANA";
            return;
        }
    }
}

// Los que vienen, cada uno una vez aunque dure varios días.
static void calendario(n0_trozo_t *t, int32_t hoy, int minuto, int max) {
    static n0_calendario_t c;
    t->vacio = "Sin eventos";
    int32_t dia = hoy;
    for (int vueltas = 0; vueltas <= max && t->n < max; vueltas++) {
        if (!n0_almacen_calendario(n0_mes_dia(n0_mes_de(dia, NULL), 1), dia, &c)) return;
        for (int k = 0; k < c.n && t->n < max; k++) {
            const n0_cita_t *q = &c.citas[k];
            const bool entero = q->ini == N0_CAL_SIN_HORA;
            if (q->dia < dia && dia != hoy) continue;  // ya salió el día que empezaba
            if (dia == hoy && !entero && q->hasta == hoy) {
                const int fin = q->fin != N0_CAL_SIN_HORA ? q->fin : q->dia == hoy ? q->ini + 60 : 0;
                if (fin <= minuto) continue;
            }
            n0_trozo_fila_t *f = &t->f[t->n++];
            snprintf(f->texto, sizeof(f->texto), "%s", q->titulo);
            char cuando[20];
            int dd, mm;
            n0_dia_civil(dia, &dd, &mm);
            if (dia <= hoy + 1) snprintf(cuando, sizeof(cuando), "%s", dia == hoy ? "hoy" : "mañana");
            else snprintf(cuando, sizeof(cuando), "%d %s", dd, N0_MESES_CORTOS[mm - 1]);
            char x[6] = "";
            if (!entero && q->dia == dia) hora(x, q->ini);
            snprintf(f->dato, sizeof(f->dato), "%s%s%s", cuando, x[0] ? " " : "", x);
            f->marca = N0_MARCA_NINGUNA;
        }
        if (c.siguiente <= dia) return;
        dia = c.siguiente;
    }
}

static void clima(n0_trozo_t *t, int32_t hoy, int max) {
    static n0_prevision_t p;
    t->vacio = "Sin previsión";
    if (!n0_almacen_prevision(&p)) return;
    for (int k = 0; k < p.n_dias && t->n < max; k++) {
        const int32_t dia = p.primer + k;
        if (dia < hoy) continue;
        const n0_clima_dia_t *d = &p.dias[k];
        n0_trozo_fila_t *f = &t->f[t->n++];
        const char *cual = dia == hoy ? "Hoy" : dia == hoy + 1 ? "Mañana" : N0_DIAS_SEMANA[n0_dia_semana(dia)];
        if (d->prob != N0_CLIMA_SIN_DATO && d->prob >= 30)
            snprintf(f->texto, sizeof(f->texto), "%s · %u%%", cual, (unsigned)d->prob);
        else snprintf(f->texto, sizeof(f->texto), "%s", cual);
        snprintf(f->dato, sizeof(f->dato), "%d° / %d°", d->max, d->min);
        f->icono = n0_cielo_icono(d->cielo, false);
        f->marca = N0_MARCA_NINGUNA;
    }
    t->total = t->n;
}

void n0_trozo(n0_trozo_t *t, n0_trozo_que_t que, int64_t ahora_s, int32_t desfase_s, n0_trozo_fila_t *f, int max,
              bool solo) {
    static const char *const TITULO[N0_TROZO__N] = {"", "RECORDATORIOS", "HORARIO DE HOY", "COMPRA", "CALENDARIO", "CLIMA"};
    if (que >= N0_TROZO__N) que = N0_TROZO_NADA;
    memset(t, 0, sizeof(*t));
    memset(f, 0, sizeof(*f) * (size_t)max);
    t->f = f;
    t->titulo = TITULO[que];
    const int64_t local = ahora_s + desfase_s;
    const int32_t hoy = (int32_t)(local / 86400);
    const int minuto = (int)(local % 86400 / 60);
    // Lo que va por días, sin saber qué día es, no se puede decir.
    if (ahora_s <= 0 && (que == N0_TROZO_HORARIO || que == N0_TROZO_CALENDARIO || que == N0_TROZO_CLIMA)) {
        t->vacio = "Falta poner el reloj en hora";
        return;
    }
    switch (que) {
        case N0_TROZO_RECORDATORIOS: recordatorios(t, ahora_s, max); break;
        case N0_TROZO_HORARIO: horario(t, hoy, minuto, max, solo); break;
        case N0_TROZO_COMPRA: compra(t, max); break;
        case N0_TROZO_CALENDARIO: calendario(t, hoy, minuto, max); break;
        case N0_TROZO_CLIMA: clima(t, hoy, max); break;
        default: return;
    }
    if (t->total > 0 && que != N0_TROZO_CLIMA && que != N0_TROZO_CALENDARIO)
        snprintf(t->cuenta, sizeof(t->cuenta), "%s: %d", que == N0_TROZO_HORARIO && t->titulo == TITULO[que] ? "QUEDAN" : "PENDIENTES", t->total);
    if (que == N0_TROZO_HORARIO && t->titulo != TITULO[que]) t->cuenta[0] = 0;
}
