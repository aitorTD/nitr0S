// autonomia — cuánto dura la batería, medido con el uso de verdad.
//
// Dos cosas: decidir cuándo merece la pena apuntar una muestra, que se guarda y se sube con
// las respuestas de los tests (repasos.h), y calcular aquí mismo cuánto queda, sin la Pi.
//
// LO QUE GASTA APAGADO SE CUENTA, PERO APARTE. Iba todo junto, y tras unos días apagado en casa
// la autonomía salía de 34,6 días (28-12-2026): era verdad, y no servía para saber cuánto dura
// usándolo. Son dos cuentas, y la autonomía sale solo de la de encendido.
#ifndef NITR0S_AUTONOMIA_H
#define NITR0S_AUTONOMIA_H

#include <stdbool.h>
#include <stdint.h>

// Los contadores son desde que hubo corriente: quien los lee, resta.
typedef struct {
    int64_t hora_s;
    uint8_t pct;
    uint8_t parte;   // y las 256.as partes de un 1 % que van detrás
    uint16_t mv;
    bool cargando;
    bool cable;      // con cable, cargue o no
    bool apagado;    // lo está, o se está apagando: de aquí a la siguiente gasta apagado
    bool estimado;   // el % sale de la tensión y no del medidor
    uint32_t ms_despierto;
    uint32_t ms_radio;
    uint32_t pintados;
    uint32_t despertares;
    uint32_t forzados;
} n0_nivel_t;

typedef enum { N0_ENCENDIDO = 0, N0_APAGADO, N0_MODOS } n0_modo_t;

// Tanto rato sin una sola lectura es que estaba apagado, o como si lo estuviera: encendido se
// despierta a buscar red varias veces al día. Así se reconoce también lo que se apuntó antes
// de que las muestras lo dijeran. Lo mismo hace servidor/internal/bateria.
#define N0_SIN_TOCAR_S (12 * 3600)

typedef struct {
    int32_t s;
    int32_t gasto;  // en 256.as partes de un 1 %, como los niveles de abajo
} n0_gasto_t;

// Tiene que sobrevivir al sueño. A cero está bien.
typedef struct {
    bool midiendo;
    bool antes_apagado;
    uint16_t desde, minimo;       // el nivel de partida y el más bajo visto desde entonces
    uint16_t antes;               // el de la lectura anterior
    int64_t antes_s;
    n0_gasto_t va[N0_MODOS];      // lo que va de carga, lectura a lectura
    n0_gasto_t bajada[N0_MODOS];  // lo mismo, hasta la última vez que bajó: de aquí se saca
    n0_gasto_t otra[N0_MODOS];    // lo de la última carga que dio para saberlo
    int64_t apuntada_s;           // la última muestra guardada
    uint8_t apuntada_pct;
    bool apuntada_cable, apuntada_apagado;
} n0_autonomia_t;

// Una lectura. Cierto si hay que guardarla.
bool n0_autonomia_mira(n0_autonomia_t *a, const n0_nivel_t *m);

// El gasto en décimas de % al día, o -1 si aún no se sabe. Encendido hace falta un 5 % y seis
// horas; apagado, un 1 % y un día. Mientras esta carga no dé para tanto, el de la anterior.
int n0_autonomia_gasto_dia(const n0_autonomia_t *a, n0_modo_t modo);

// Las horas que quedan con el gasto de encendido, o -1 si aún no se sabe o hay cable.
int n0_autonomia_horas(const n0_autonomia_t *a);

// EL NIVEL DE LOS ÚLTIMOS CATORCE DÍAS, un punto cada dos horas, para la gráfica de Ajustes.
// Es un resumen y cabe en la memoria que sobrevive al sueño; lo de verdad está en la
// tarjeta. Cada punto: 0, no se sabe; si no, el % más uno y si había cable o estaba apagado.
#define N0_NIVELES 168
#define N0_NIVELES_S 7200
#define N0_NIVEL_PCT 0x7F
#define N0_NIVEL_CABLE 0x80
#define N0_NIVEL_APAGADO 0x100  // de aquí al punto siguiente
typedef struct {
    uint16_t v[N0_NIVELES];  // en rueda: el de `ultimo` está en ultimo % N0_NIVELES
    int32_t ultimo;          // hora Unix / N0_NIVELES_S; 0, vacío
} n0_niveles_t;

void n0_niveles_apunta(n0_niveles_t *h, const n0_nivel_t *m);

// Del más viejo al más nuevo.
void n0_niveles_en_orden(const n0_niveles_t *h, uint16_t out[N0_NIVELES]);

#endif
