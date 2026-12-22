// bm8563 — los bytes del chip de reloj, sin el bus.
//
// Aparte del bus a propósito, igual que panel_transponer.c: así se prueba en el
// ordenador (pruebas/test_bm8563.c) y lo único que queda por ver en el aparato
// es si el chip contesta.
//
// El chip guarda la hora en UTC. No sabe de husos ni de horario de verano, y no
// hace falta que sepa: el huso lo pone quien la pinta.
#ifndef NITR0S_BM8563_H
#define NITR0S_BM8563_H

#include <stdbool.h>
#include <stdint.h>

// Del registro 0x02 al 0x0C: siete de fecha y hora, cuatro de alarma.
#define BM8563_REG 0x02
#define BM8563_N 11

typedef enum {
    BM8563_BIEN,
    BM8563_SIN_CORRIENTE,  // el propio chip dice que se quedó sin tensión
    BM8563_SIN_FIRMA,      // la hora no la pusimos nosotros
    BM8563_ILEGIBLE,       // hay campos que no son una fecha
} bm8563_estado_t;

// Segundos Unix a los once registros, con la firma puesta. Años 2000 a 2099.
bool bm8563_codificar(int64_t unix_s, uint8_t r[BM8563_N]);

// Al revés. `*unix_s` se rellena también en SIN_FIRMA, para poder decir qué
// hora traía; en los demás fallos queda a 0.
bm8563_estado_t bm8563_descifrar(const uint8_t r[BM8563_N], int64_t *unix_s);

#endif
