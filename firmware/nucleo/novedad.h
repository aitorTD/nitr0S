// novedad — qué hacer con una versión nueva de nitr0S: si se baja, si se ofrece y, recién
// puesta, si se queda. Solo decide; lo de tocar la flash es de la plataforma
// (esp32/nitr0s/main/relevo.c y actualiza.c).
//
// LA PRUEBA. Una versión recién puesta tiene que ganarse el sitio: mientras no haya
// aguantado un rato funcionando, cada arranque se cuenta, y al cuarto se vuelve a la
// anterior. Así un nitr0S que se cuelga al arrancar se quita solo, sin cable.
#ifndef NITR0S_NOVEDAD_H
#define NITR0S_NOVEDAD_H

#include <stdbool.h>
#include <stdint.h>

#include "almacen.h"
#include "app.h"

#define N0_NOV_ARRANQUES 3   // los que se le dejan
#define N0_NOV_BLOQUE 65536u  // lo bajado se apunta de bloque en bloque, que es como se borra

// Se guarda tal cual.
typedef struct {
    char hash[65];    // la que está, o se está poniendo, en el hueco de espera
    char mala[65];    // la que se puso y no arrancó: no se vuelve a ofrecer
    uint32_t bajado;  // bytes, múltiplo de N0_NOV_BLOQUE
    bool entera;      // bajada y comprobada
    uint8_t arranques;
    uint32_t prueba;  // la fecha de la que está a prueba, o 0
} n0_novedad_t;

// Al arrancar. true: hay que volver a la anterior ya. Si cambia algo, `*guardar`.
bool n0_nov_arranca(n0_novedad_t *n, uint32_t fecha_de_esta, bool *guardar);
// Lleva un rato bien. true si hay que guardar.
bool n0_nov_sana(n0_novedad_t *n);
// Justo antes de ponerla.
void n0_nov_a_prueba(n0_novedad_t *n, uint32_t fecha);
// ¿Hay que bajar algo? Si es otra que la que se estaba bajando, empieza de cero.
bool n0_nov_toca_bajar(n0_novedad_t *n, const n0_firmware_t *f, uint32_t fecha_de_esta);
// Lo que se le dice a quien mira. `f` nulo si no se ha anunciado ninguna.
n0_fw_estado_t n0_nov_estado(const n0_novedad_t *n, const n0_firmware_t *f, uint32_t fecha_de_esta);

#endif
