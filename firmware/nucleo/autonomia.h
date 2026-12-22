// autonomia — cuánto dura la batería, medido con el uso de verdad.
//
// Dos cosas: decidir cuándo merece la pena apuntar una muestra, que se guarda y se sube con
// las respuestas de los tests (repasos.h), y calcular aquí mismo cuánto queda, sin la Pi.
#ifndef NITR0S_AUTONOMIA_H
#define NITR0S_AUTONOMIA_H

#include <stdbool.h>
#include <stdint.h>

// Los contadores son desde que hubo corriente: quien los lee, resta.
typedef struct {
    int64_t hora_s;
    uint8_t pct;
    uint16_t mv;
    bool cargando;
    bool cable;      // con cable, cargue o no
    bool estimado;   // el % sale de la tensión y no del medidor
    uint32_t ms_despierto;
    uint32_t ms_radio;
    uint32_t pintados;
    uint32_t despertares;
    uint32_t forzados;
} n0_nivel_t;

// Tiene que sobrevivir al sueño. A cero está bien.
typedef struct {
    int64_t desde_s;    // la última vez que se vio `desde_pct`: el borde del que se mide
    int64_t bajada_s;   // cuándo bajó por última vez
    uint8_t desde_pct;
    uint8_t pct;
    bool midiendo;
    int64_t apuntada_s;  // la última muestra guardada
    uint8_t apuntada_pct;
    bool apuntada_cable;
} n0_autonomia_t;

// Una lectura. Cierto si hay que guardarla.
bool n0_autonomia_mira(n0_autonomia_t *a, const n0_nivel_t *m);

// Las horas que quedan a este ritmo, o -1 si aún no se sabe: hace falta haber gastado un
// 5 % sin cable.
int n0_autonomia_horas(const n0_autonomia_t *a);

#endif
