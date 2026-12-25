#include "clima.h"

#include <string.h>

static uint16_t u16(const uint8_t *b) { return (uint16_t)(b[0] << 8 | b[1]); }

bool n0_prevision_leer(const uint8_t *b, size_t n, n0_prevision_t *out) {
    memset(out, 0, sizeof(*out));
    if (!b || n < 7 || b[0] != 1) return false;
    const int nd = b[4], nt = b[5], nc = b[6];
    if (nd < 1 || nd > N0_CLIMA_DIAS || nt > N0_CLIMA_TRAMOS || nc >= (int)sizeof(out->ciudad) ||
        n != (size_t)(7 + nc + nd * 12 + nt * 3))
        return false;
    out->desfase_s = (int8_t)b[1] * 900;
    out->primer = u16(b + 2);
    memcpy(out->ciudad, b + 7, (size_t)nc);
    b += 7 + nc;
    for (int i = 0; i < nd; i++, b += 12)
        out->dias[i] = (n0_clima_dia_t){b[0], (int8_t)b[1], (int8_t)b[2], b[3], u16(b + 4),
                                        b[6], b[7], u16(b + 8), u16(b + 10)};
    for (int i = 0; i < nt; i++, b += 3)
        out->tramos[i] = (n0_clima_tramo_t){b[0], (int8_t)b[1], b[2]};
    out->n_dias = out->n_litros = (int16_t)nd;
    out->n_tramos = (int16_t)nt;
    return true;
}

bool n0_detalle_leer(const uint8_t *b, size_t n, n0_prevision_t *p) {
    if (!b || n < 9 || b[0] != 1 || u16(b + 1) != p->primer || b[7] > p->n_dias || b[8] > p->n_dias ||
        n != 9u + b[8] * 4u)
        return false;
    p->elaborada_s = (int64_t)u16(b + 3) << 16 | u16(b + 5);
    p->n_litros = b[7];
    p->n_mitades = b[8];
    memcpy(p->mitades, b + 9, n - 9);
    return true;
}

const char *n0_cielo_icono(uint8_t fino, bool noche) {
    switch (fino) {
        case N0_FINO_DESPEJADO: return noche ? "cielo-luna" : "tiempo-sol";
        case N0_FINO_INTERVALOS: return noche ? "cielo-luna-nube" : "cielo-sol-nube";
        case N0_FINO_NIEBLA: return "cielo-niebla";
        case N0_FINO_LLOVIZNA: return "cielo-llovizna";
        case N0_FINO_LLUVIA: return "tiempo-lluvia";
        case N0_FINO_CHUBASCOS: return noche ? "cielo-luna-chubascos" : "cielo-chubascos";
        case N0_FINO_NIEVE: return "cielo-nieve";
        case N0_FINO_TORMENTA: return "cielo-tormenta";
        case N0_FINO_CALIMA: return noche ? "cielo-luna-calima" : "cielo-calima";
        default: return "tiempo-nube";
    }
}

const char *n0_cielo_nombre(uint8_t fino) {
    static const char *const N[N0_FINO__N] = {"Despejado", "Nubes y claros", "Nublado",
                                              "Niebla",    "Llovizna",       "Lluvia",
                                              "Chubascos", "Nieve",          "Tormenta",
                                              "Calima"};
    return fino < N0_FINO__N ? N[fino] : "Nublado";
}

bool n0_clima_noche(const n0_clima_dia_t *d, int minuto) {
    // Sin horas de sol no se sabe, y entonces es de día.
    if (!d || d->anochece <= d->amanece) return false;
    return minuto < d->amanece || minuto >= d->anochece;
}

const char *const N0_DIAS_SEMANA[7] = {"Domingo", "Lunes",   "Martes", "Miércoles",
                                       "Jueves",  "Viernes", "Sábado"};
const char *const N0_MESES_CORTOS[12] = {"ene", "feb", "mar", "abr", "may", "jun",
                                         "jul", "ago", "sep", "oct", "nov", "dic"};

// El 1 de enero de 1970 fue jueves.
int n0_dia_semana(int32_t dia) { return (int)(((dia + 4) % 7 + 7) % 7); }

// El algoritmo de Howard Hinnant, el mismo de bm8563.c.
void n0_dia_civil(int32_t dia, int *d, int *mes) {
    int32_t z = dia + 719468;
    int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    int32_t doe = z - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int32_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *mes = (int)(mp < 10 ? mp + 3 : mp - 9);
}
