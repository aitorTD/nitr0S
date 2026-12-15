// sueno — la única puerta entre el árbitro y esp_sleep.
//
// El árbitro DECIDE y este fichero OBEDECE. No hay ninguna otra llamada a
// esp_deep_sleep_start() ni a esp_light_sleep_start() en todo el firmware, y
// eso es lo que hace cierto el invariante del proyecto: siempre se vuelve a
// dormir, con los raíles apagados y los reintentos acotados.
//
// La contabilidad vive en MEMORIA RTC, que sobrevive al sueño profundo. Es lo
// que permite exigir que el 100% de los reinicios tenga causa: al despertar se
// lee de dónde se venía en vez de empezar la cuenta de cero.
#ifndef NITR0S_SUENO_H
#define NITR0S_SUENO_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/arbitro.h"

// La contabilidad que sobrevive al sueño. Se le pasa a n0_arbitro_init().
n0_contabilidad_t *sueno_contabilidad(void);

// ¿Es un arranque de verdad —corriente, o botón de reinicio— o volvemos de
// dormir? El árbitro lo necesita para no contar un despertar como un arranque.
n0_causa_t sueno_causa(void);

// ¿Venimos de un reinicio que NO fue ni corriente ni sueño? Un cuelgue, un
// pánico o un perro guardián. El brief lo quiere registrado, no escondido.
bool sueno_fue_fallo(void);

// Ejecuta la decisión del árbitro. En sueño profundo NO VUELVE: el aparato
// reinicia al despertar, y lo que había en RAM se perdió a propósito.
void sueno_ejecutar(n0_arbitro_t *a, n0_decision_t d);

#endif
