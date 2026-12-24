// agenda — ver agenda.h.
#include "agenda.h"

#include <stdio.h>

#define DIA_S 86400

// En minutos.
static const uint16_t CASA[] = {15, 30, 60, 120, 180}, FUERA[] = {30, 60, 180, 360, 720, 1440};
#define CUANTOS(t) (sizeof(t) / sizeof((t)[0]))
#define MANANA_MIN 5
#define MANANA_MAX 11

bool n0_sinc_vale(n0_sinc_campo_t cual, uint8_t v) {
    switch (cual) {
        case N0_SINC_SOLA: return v <= 1;
        case N0_SINC_CASA: return v < CUANTOS(CASA);
        case N0_SINC_FUERA: return v < CUANTOS(FUERA);
        case N0_SINC_MANANA: return v == 0 || (v >= MANANA_MIN && v <= MANANA_MAX);
        default: return false;
    }
}

uint8_t n0_sinc_valor(uint32_t plan, n0_sinc_campo_t cual) {
    const uint8_t v = (uint8_t)(plan >> (8 * cual));
    return n0_sinc_vale(cual, v) ? v : (uint8_t)(N0_SINC_DE_FABRICA >> (8 * cual));
}

uint32_t n0_sinc_con(uint32_t plan, n0_sinc_campo_t cual, uint8_t v) {
    return (plan & ~(0xFFu << (8 * cual))) | (uint32_t)v << (8 * cual);
}

uint8_t n0_sinc_otro(n0_sinc_campo_t cual, uint8_t v) {
    do v++;
    while (!n0_sinc_vale(cual, v));  // da la vuelta por el octeto, y el 0 vale siempre
    return v;
}

void n0_sinc_dice(char *out, size_t cap, n0_sinc_campo_t cual, uint8_t v) {
    if (cual == N0_SINC_SOLA) {
        snprintf(out, cap, "%s", v ? "Activada" : "Desactivada");
    } else if (cual == N0_SINC_MANANA) {
        if (v) snprintf(out, cap, "A las %d:00", v);
        else snprintf(out, cap, "No");
    } else {
        const int m = cual == N0_SINC_CASA ? CASA[v] : FUERA[v];
        if (m < 60) snprintf(out, cap, "Cada %d min", m);
        else if (m == 60) snprintf(out, cap, "Cada hora");
        else if (m == 1440) snprintf(out, cap, "Una vez al día");
        else snprintf(out, cap, "Cada %d horas", m / 60);
    }
}

// Esa hora del día de ese instante, en hora universal.
static int64_t a_las(int32_t hora_s, int64_t s, int32_t desfase) {
    return (s + desfase) / DIA_S * DIA_S + hora_s - desfase;
}

static int32_t manana(uint32_t plan) { return n0_sinc_valor(plan, N0_SINC_MANANA) * 3600; }

void n0_agenda_carga(n0_agenda_t *a, bool cargando) {
    if (cargando && !a->cargaba) a->por_carga = true;
    if (!cargando) a->por_carga = false;
    a->cargaba = cargando;
}

static int32_t espera(const n0_agenda_t *a, const n0_agenda_ahora_t *h, bool en_uso) {
    switch (a->intento) {
        case N0_INTENTO_SIN_RED: return en_uso ? N0_ESPERA_EN_USO_S : N0_ESPERA_SIN_RED_S;
        case N0_INTENTO_FALLO: return N0_ESPERA_FALLO_S;
        case N0_INTENTO_CORTADO: return N0_ESPERA_CORTADA_S;
        default: break;
    }
    if (h->por_subir) return N0_ESPERA_POR_SUBIR_S;
    return 60 * (a->en_casa ? CASA[n0_sinc_valor(h->plan, N0_SINC_CASA)] : FUERA[n0_sinc_valor(h->plan, N0_SINC_FUERA)]);
}

static int64_t la_proxima(const n0_agenda_t *a, const n0_agenda_ahora_t *h, bool en_uso) {
    // Un último intento «en el futuro» es un reloj que se ha corregido: no cuenta.
    if (a->ultimo_s <= 0 || a->ultimo_s > h->ahora_s) return h->ahora_s;
    int64_t t = a->ultimo_s + espera(a, h, en_uso);
    // La de la mañana no espera a nada: es para tener el día puesto al levantarse.
    const int32_t hora = manana(h->plan);
    const int64_t pronto = a_las(hora, h->ahora_s, h->desfase_s);
    if (hora && h->ultima_s < pronto && a->ultimo_s < pronto && t > pronto) t = pronto;
    return t;
}

bool n0_agenda_toca(const n0_agenda_t *a, const n0_agenda_ahora_t *h) {
    if (!n0_sinc_valor(h->plan, N0_SINC_SOLA)) return false;
    if (a->por_carga) {
        const int64_t hace = h->ahora_s - a->ultimo_s;
        if (h->ahora_s <= 0 || a->ultimo_s <= 0 || hace < 0 || hace >= N0_CARGA_HUECO_S) return true;
    }
    return h->ahora_s > 0 && h->ahora_s >= la_proxima(a, h, true);
}

void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, n0_intento_t como, bool en_casa) {
    a->por_carga = false;
    a->intento = (uint8_t)como;
    if (como == N0_INTENTO_BIEN) a->en_casa = en_casa;
    if (ahora_s > 0) a->ultimo_s = ahora_s;
}

int64_t n0_agenda_faltan_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h) {
    if (h->ahora_s <= 0 || !n0_sinc_valor(h->plan, N0_SINC_SOLA)) return -1;
    int64_t t = la_proxima(a, h, false);
    if (t < h->ahora_s) t = h->ahora_s;
    // De madrugada no, y si se ha pedido antes de las siete, desde esa hora.
    const int32_t hora = manana(h->plan);
    const int64_t dia = a_las(hora && hora < N0_DESPIERTA_S ? hora : N0_DESPIERTA_S, t, h->desfase_s);
    if (t < dia) t = dia;
    // La de la mañana puede ser mañana, y caer antes de lo que tocaría.
    const int64_t pronto = a_las(hora, t, h->desfase_s);
    if (hora && pronto > h->ahora_s && pronto < t && h->ultima_s < pronto) t = pronto;
    return t - h->ahora_s;
}

int64_t n0_agenda_apagado_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h) {
    const int32_t hora = manana(h->plan);
    if (h->ahora_s <= 0 || !hora || !n0_sinc_valor(h->plan, N0_SINC_SOLA)) return -1;
    const int64_t hoy = a_las(hora, h->ahora_s, h->desfase_s);
    if (h->ahora_s < hoy) return hoy - h->ahora_s;
    if (h->ultima_s < hoy && a->ultimo_s >= hoy && h->ahora_s < hoy + N0_APAGADO_INSISTE_S) return N0_ESPERA_SIN_RED_S;
    return hoy + DIA_S - h->ahora_s;
}

int64_t n0_agenda_pronto_s(const n0_agenda_ahora_t *h) {
    const int64_t falta = a_las(manana(h->plan), h->ahora_s, h->desfase_s) - h->ahora_s;
    return h->ahora_s > 0 && falta > 0 ? falta : 0;
}
