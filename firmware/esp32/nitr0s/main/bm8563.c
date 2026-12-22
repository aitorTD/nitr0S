// bm8563 — fecha y hora en BCD, y una firma para saber de quién es la hora.
#include "bm8563.h"

#include <string.h>

// LA FIRMA VA EN LOS REGISTROS DE ALARMA, con las cuatro alarmas apagadas (el
// bit 7 a uno). Hace falta porque el firmware de fábrica también usa este chip y
// no se sabe si guarda la hora local o UTC: creerse su hora podría dejar el
// aparato una o dos horas corrido sin que nada pareciera roto. Los registros
// viven lo mismo que la hora: si el chip se queda sin corriente, se van juntos.
static const uint8_t FIRMA[4] = {0x80 | 0x2E, 0x80 | 0x15, 0x80 | 0x2A, 0x80 | 0x05};
// Los bits que el chip guarda de verdad en cada registro de alarma.
static const uint8_t FIRMA_BITS[4] = {0xFF, 0xBF, 0xBF, 0x87};

static uint8_t a_bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static int de_bcd(uint8_t b) {
    if ((b & 0x0F) > 9 || (b >> 4) > 9) return -1;
    return (b >> 4) * 10 + (b & 0x0F);
}

// Días desde 1970 de una fecha civil, y al revés. El algoritmo es el de Howard
// Hinnant; se escribe aquí porque timegm() no existe en C estándar y este
// fichero se compila en los dos sitios.
static int64_t dias_de(int a, int m, int d) {
    a -= m <= 2;
    int era = a / 400;
    int ea = a - era * 400;
    int da = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int de = ea * 365 + ea / 4 - ea / 100 + da;
    return (int64_t)era * 146097 + de - 719468;
}

static void fecha_de(int64_t dias, int *a, int *m, int *d) {
    dias += 719468;
    int64_t era = dias / 146097;
    int de = (int)(dias - era * 146097);
    int ea = (de - de / 1460 + de / 36524 - de / 146096) / 365;
    int da = de - (365 * ea + ea / 4 - ea / 100);
    int mp = (5 * da + 2) / 153;
    *d = da - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *a = (int)(ea + era * 400) + (*m <= 2);
}

bool bm8563_codificar(int64_t unix_s, uint8_t r[BM8563_N]) {
    if (unix_s < 946684800 || unix_s >= 4102444800) return false;
    int64_t dias = unix_s / 86400;
    int seg = (int)(unix_s % 86400);
    int a, m, d;
    fecha_de(dias, &a, &m, &d);
    r[0] = a_bcd(seg % 60);  // con el bit 7 (VL) a cero: «la hora es buena»
    r[1] = a_bcd(seg / 60 % 60);
    r[2] = a_bcd(seg / 3600);
    r[3] = a_bcd(d);
    r[4] = (uint8_t)((dias + 4) % 7);  // el 1-1-1970 fue jueves
    r[5] = a_bcd(m);
    r[6] = a_bcd(a - 2000);
    memcpy(&r[7], FIRMA, sizeof(FIRMA));
    return true;
}

bm8563_estado_t bm8563_descifrar(const uint8_t r[BM8563_N], int64_t *unix_s) {
    *unix_s = 0;
    if (r[0] & 0x80) return BM8563_SIN_CORRIENTE;
    int s = de_bcd(r[0] & 0x7F), mi = de_bcd(r[1] & 0x7F), h = de_bcd(r[2] & 0x3F);
    int d = de_bcd(r[3] & 0x3F), m = de_bcd(r[5] & 0x1F), a = de_bcd(r[6]);
    if (s < 0 || s > 59 || mi < 0 || mi > 59 || h < 0 || h > 23 || d < 1 || d > 31 ||
        m < 1 || m > 12 || a < 0)
        return BM8563_ILEGIBLE;
    *unix_s = dias_de(2000 + a, m, d) * 86400 + h * 3600 + mi * 60 + s;
    for (int i = 0; i < 4; i++)
        if (((r[7 + i] ^ FIRMA[i]) & FIRMA_BITS[i]) != 0) return BM8563_SIN_FIRMA;
    return BM8563_BIEN;
}
