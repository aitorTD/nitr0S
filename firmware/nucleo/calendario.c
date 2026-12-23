// calendario — ver calendario.h.
#include "calendario.h"

#include <string.h>

// El campo: versión, desde qué día (2) y hasta qué día (2) se sabe todo; y de cada evento
// su día (2), cuántos más dura, inicio (2), fin (2), los dos largos y los dos textos.
#define CABECERA 5
#define FIJO 9

static uint16_t u16(const uint8_t *b) { return (uint16_t)(b[0] << 8 | b[1]); }

static bool va_antes(const n0_cita_t *a, const n0_cita_t *b) {
    const int32_t ha = a->ini == N0_CAL_SIN_HORA ? -1 : a->ini, hb = b->ini == N0_CAL_SIN_HORA ? -1 : b->ini;
    return ha != hb ? ha < hb : a->dia < b->dia;
}

// Con `out` a NULL solo comprueba.
static bool recorrer(const uint8_t *b, size_t n, int32_t primero, int32_t dia, n0_calendario_t *out) {
    size_t i = CABECERA;
    while (i < n) {
        if (i + FIJO > n) return false;
        const int32_t d = u16(b + i), hasta = d + b[i + 2];
        const uint16_t ini = u16(b + i + 3), fin = u16(b + i + 5);
        const size_t nt = b[i + 7], nl = b[i + 8];
        i += FIJO;
        if (i + nt + nl > n || nt == 0 || nt >= sizeof(out->citas[0].titulo) ||
            nl >= sizeof(out->citas[0].lugar) || (ini != N0_CAL_SIN_HORA && ini >= 1440) ||
            (fin != N0_CAL_SIN_HORA && (fin > 1440 || ini == N0_CAL_SIN_HORA)))
            return false;
        if (out) {
            for (int32_t x = d > primero ? d : primero; x <= hasta && x < primero + 31; x++)
                if (out->cuantas[x - primero] < 255) out->cuantas[x - primero]++;
            if (d > dia && (!out->siguiente || d < out->siguiente)) out->siguiente = d;
            if (d <= dia && dia <= hasta) {
                n0_cita_t c = {.dia = d, .hasta = hasta, .ini = ini, .fin = fin};
                memcpy(c.titulo, b + i, nt);
                memcpy(c.lugar, b + i + nt, nl);
                // Lo que empezó otro día no tiene hora en este: va con lo de todo el día.
                if (d < dia && ini != N0_CAL_SIN_HORA) c.ini = 0;
                int k = out->n < N0_CAL_CITAS ? out->n++ : N0_CAL_CITAS;
                while (k > 0 && va_antes(&c, &out->citas[k - 1])) {
                    if (k < N0_CAL_CITAS) out->citas[k] = out->citas[k - 1];
                    k--;
                }
                if (k < N0_CAL_CITAS) out->citas[k] = c;
                out->total++;
            }
        }
        i += nt + nl;
    }
    return true;
}

bool n0_calendario_leer(const uint8_t *b, size_t n, int32_t primero, int32_t dia, n0_calendario_t *out) {
    if (!b || n < CABECERA || b[0] != 1 || !recorrer(b, n, primero, dia, NULL)) return false;
    recorrer(b, n, primero, dia, out);
    out->desde = u16(b + 1);
    out->ultimo = u16(b + 3);
    return true;
}

// --- Los meses -------------------------------------------------------------------

const char *const N0_MESES[12] = {"Enero",   "Febrero",    "Marzo",   "Abril",     "Mayo",      "Junio",
                                  "Julio",   "Agosto",     "Septiembre", "Octubre", "Noviembre", "Diciembre"};

// El algoritmo de Howard Hinnant, el inverso del de n0_dia_civil. A partir del año 1.
int32_t n0_mes_dia(int32_t mes, int d) {
    int32_t a = mes / 12;
    const int32_t m = mes % 12 + 1;
    if (m <= 2) a--;
    const int32_t era = a / 400, yoe = a % 400;
    const int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

int32_t n0_mes_de(int32_t dia, int *del_mes) {
    // Se tantea por lo bajo y se afina: un mes no tiene más de 31 días.
    int32_t m = 1970 * 12 + dia / 31;
    while (n0_mes_dia(m, 1) > dia) m--;
    while (n0_mes_dia(m + 1, 1) <= dia) m++;
    if (del_mes) *del_mes = (int)(dia - n0_mes_dia(m, 1)) + 1;
    return m;
}

int n0_mes_largo(int32_t mes) { return (int)(n0_mes_dia(mes + 1, 1) - n0_mes_dia(mes, 1)); }
