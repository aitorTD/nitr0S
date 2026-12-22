// faro — la señal que recogen los iPhone que pasan cerca, para saber dónde está el aparato.
//
// EXPERIMENTO. Es el formato de los accesorios de la red de Apple tal como lo documentó el
// proyecto OpenHaystack: no es oficial y puede dejar de funcionar. Lo que se emite es una
// clave PÚBLICA; quien la oye cifra con ella dónde está, y solo la privada, que vive en la
// Pi, lo abre. El aparato no sabe ni su propia posición.
//
// Se emite al volver de un sueño profundo, antes de encender nada más, y se vuelve a
// dormir: ver sueno_faro_toca().
#ifndef NITR0S_FARO_H
#define NITR0S_FARO_H

#include <stdbool.h>
#include <stdint.h>

#define FARO_CLAVE 28       // la coordenada x de un punto de P-224
#define FARO_CADA_S 300
#define FARO_EMITE_MS 2000

// Emite durante `ms`, o hasta que `parar` diga que sí. Falso si la radio no arrancó.
bool faro_emitir(const uint8_t clave[FARO_CLAVE], uint32_t ms, bool (*parar)(void));

// En un arranque normal no se usa: su memoria, para los demás.
void faro_soltar_memoria(void);

#endif
