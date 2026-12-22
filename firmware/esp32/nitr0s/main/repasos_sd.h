// repasos_sd — el registro de respuestas (nucleo/repasos.h), en la tarjeta.
//
// En /sd/nitr0s/datos/repasos.log. En la tarjeta y no en la flash porque no se borra nunca y
// las dos regiones de flash están ocupadas; y no se pierde nada por ello, porque sin tarjeta
// tampoco hay bancos que contestar.
#ifndef NITR0S_REPASOS_SD_H
#define NITR0S_REPASOS_SD_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/repasos.h"
#include "../../../nucleo/sinc.h"

void repasos_init(uint64_t aparato);

// Deja la respuesta en cola: no toca la tarjeta, que esto se llama con una tecla recién
// pulsada. Falso si no hay dónde guardarla.
bool repasos_anotar(const n0_respuesta_t *r);

// Y una muestra de batería, al mismo sitio y por la misma cola.
bool repasos_anotar_muestra(const n0_nivel_t *m);

// Rehace el resumen de la gráfica con las muestras guardadas.
void repasos_niveles(n0_niveles_t *h);

// La cola, a la tarjeta. Sin nada pendiente no hace nada.
void repasos_vaciar(void);

// Sube lo que el servidor no tenga. Con la radio ya encendida.
void repasos_subir(n0_sinc_t *s, const n0_transporte_t *t, bool (*prisa)(void));

#endif
