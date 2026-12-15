// red — el wifi y el transporte HTTP, encendidos SOLO cuando alguien los pide.
//
// La radio es, con diferencia, lo que más gasta de este aparato. Por eso aquí
// no hay un «conectar al arrancar»: se enciende para un ciclo de
// sincronización y se apaga al acabarlo, siempre con un cerrojo con nombre del
// árbitro por encima. Un wifi conectado a la espera de que haga falta es la
// forma más rápida de quedarse sin batería con el aparato quieto.
//
// El transporte es la costura que `sinc` ya tenía prevista: en el simulador
// son sockets, en el navegador es fetch, y aquí es esp_http_client. Ni el
// formato del sobre ni el HMAC saben cuál es, y por eso siguen estando solo en
// C y probados cruzados contra el servidor.
#ifndef NITR0S_RED_H
#define NITR0S_RED_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/sinc.h"

// Cuánto se espera a tener IP antes de rendirse. Más que esto y el aparato
// está despierto gastando para nada; el árbitro ya contará el fallo y espaciará
// el reintento siguiente.
#define RED_ESPERA_MS 12000

// Tope de la respuesta del servidor en un ciclo. Es también el tope de lo que
// se puede bajar de una vez: si el servidor tuviera más, lo manda en el ciclo
// siguiente, que para eso hay marcas de agua.
#define RED_MAX_RESPUESTA (16 * 1024)

bool red_init(void);

// Enciende la radio y espera IP. Devuelve false si no la hubo.
bool red_encender(void);

// Apaga la radio del todo. Se llama SIEMPRE que se terminó, también cuando
// falló: dejarla encendida tras un fallo es el caso que más batería se come.
void red_apagar(void);

bool red_conectada(void);

// El transporte para n0_sinc_ciclo(). La URL base sale de los ajustes (NVS).
const n0_transporte_t *red_transporte(void);

#endif
