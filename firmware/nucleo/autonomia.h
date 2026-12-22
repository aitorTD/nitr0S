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

// El gasto en décimas de % al día, o -1 si aún no se sabe.
int n0_autonomia_gasto_dia(const n0_autonomia_t *a);

// EL NIVEL DE LOS ÚLTIMOS CATORCE DÍAS, un byte cada dos horas, para la gráfica de Ajustes.
// Es un resumen y cabe en la memoria que sobrevive al sueño; lo de verdad está en la
// tarjeta. Cada byte: 0, no se sabe; si no, el % más uno, con el bit alto si había cable.
#define N0_NIVELES 168
#define N0_NIVELES_S 7200
#define N0_NIVEL_CABLE 0x80
typedef struct {
    uint8_t v[N0_NIVELES];  // en rueda: el de `ultimo` está en ultimo % N0_NIVELES
    int32_t ultimo;         // hora Unix / N0_NIVELES_S; 0, vacío
} n0_niveles_t;

void n0_niveles_apunta(n0_niveles_t *h, int64_t hora_s, int pct, bool cable);

// Del más viejo al más nuevo.
void n0_niveles_en_orden(const n0_niveles_t *h, uint8_t out[N0_NIVELES]);

#endif
