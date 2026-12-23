// repetir — cuándo vuelve a tocar un recordatorio que se repite.
//
// Al completarlo no se queda hecho: su hora pasa a la siguiente vez. La cuenta es de
// calendario y en hora de pared —las nueve son las nueve aunque cambie la hora—, y es la
// misma que hace la Pi (servidor/internal/repetir): si lo completan los dos, dejan lo mismo.
#ifndef NITR0S_REPETIR_H
#define NITR0S_REPETIR_H

#include <stdint.h>

typedef enum { N0_REPITE_NO = 0, N0_REPITE_DIA, N0_REPITE_SEMANA, N0_REPITE_MES, N0_REPITE__N } n0_repite_t;

// «cada día», «cada semana», «cada mes». NULL si no se repite.
const char *n0_repite_nombre(uint8_t modo);

// La primera vez después de `cuando` que además esté por venir. `dia_mes` es el día del mes
// que se pidió, porque el 31 de febrero cae en 28 y en marzo tiene que volver al 31; 0 es
// el que lleve `cuando`. `desfase` da la hora local menos UTC en un instante; sin él, UTC.
int64_t n0_repite_siguiente(uint8_t modo, uint8_t dia_mes, int64_t cuando, int64_t ahora,
                            int32_t (*desfase)(int64_t));

#endif
