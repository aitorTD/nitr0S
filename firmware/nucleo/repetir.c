// repetir — ver repetir.h.
#include "repetir.h"

#include <stddef.h>

#include "calendario.h"

#define DIA_S 86400

const char *n0_repite_nombre(uint8_t modo) {
    static const char *const NOMBRES[N0_REPITE__N] = {NULL, "cada día", "cada semana", "cada mes"};
    return modo < N0_REPITE__N ? NOMBRES[modo] : NULL;
}

int64_t n0_repite_siguiente(uint8_t modo, uint8_t dia_mes, int64_t cuando, int64_t ahora,
                            int32_t (*desfase)(int64_t)) {
    if (modo == N0_REPITE_NO || modo >= N0_REPITE__N) return cuando;
    const int32_t aqui = desfase ? desfase(cuando) : 0;
    const int64_t local = cuando + aqui > 0 ? cuando + aqui : 0;
    const int32_t dia = (int32_t)(local / DIA_S);
    const int64_t hora = local % DIA_S;
    int del_mes = 0;
    const int32_t mes = n0_mes_de(dia, &del_mes);
    if (dia_mes >= 1 && dia_mes <= 31) del_mes = dia_mes;

    const int paso = modo == N0_REPITE_SEMANA ? 7 : 1;
    // De golpe hasta cerca de ahora, que puede llevar meses olvidado.
    int32_t k = 1;
    if (ahora > cuando) {
        const int32_t dias = (int32_t)((ahora - cuando) / DIA_S);
        k = modo == N0_REPITE_MES ? dias / 31 : dias / paso;
        if (k < 1) k = 1;
    }
    for (;; k++) {
        int32_t d = dia + k * paso;
        if (modo == N0_REPITE_MES) {
            const int largo = n0_mes_largo(mes + k);
            d = n0_mes_dia(mes + k, del_mes < largo ? del_mes : largo);
        }
        const int64_t pared = (int64_t)d * DIA_S + hora;
        const int64_t t = pared - (desfase ? desfase(pared - aqui) : 0);
        if (t > cuando && t > ahora) return t;
    }
}
